// WL_STATE.C

#include "wl_def.h"
#include "g_session.h"
#include "id_ca.h"
#include "id_sd.h"
#include "id_us.h"
#include "g_mapinfo.h"
#include "m_random.h"
#include "actor.h"
#include "thingdef/thingdef.h"
#include "wl_agent.h"
#include "wl_game.h"
#include "wl_iwad.h"
#include "wl_net.h"
#include "wl_play.h"
#include "wl_state.h"
#include "templates.h"

/*
=============================================================================

							LOCAL CONSTANTS

=============================================================================
*/


/*
=============================================================================

							GLOBAL VARIABLES

=============================================================================
*/


static const dirtype opposite[9] =
	{west,southwest,south,southeast,east,northeast,north,northwest,nodir};

static const dirtype diagonal[9][9] =
{
	/* east */  {nodir,nodir,northeast,nodir,nodir,nodir,southeast,nodir,nodir},
				{nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir},
	/* north */ {northeast,nodir,nodir,nodir,northwest,nodir,nodir,nodir,nodir},
				{nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir},
	/* west */  {nodir,nodir,northwest,nodir,nodir,nodir,southwest,nodir,nodir},
				{nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir},
	/* south */ {southeast,nodir,nodir,nodir,southwest,nodir,nodir,nodir,nodir},
				{nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir},
				{nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir,nodir}
};

bool TryWalk (AActor *ob);
bool MoveObj (AActor *ob, int32_t move);

static void FirstSighting (AActor *ob, const Frame *state);
static void StartReactionDelay (AActor *ob);

/*
=============================================================================

								LOCAL VARIABLES

=============================================================================
*/


/*
=============================================================================

						ENEMY TILE WORLD MOVEMENT CODE

=============================================================================
*/


// Determines if the MapSpot is open to receive a monster
bool TrySpot(AActor *ob, MapSpot spot)
{
	unsigned int x = spot->GetX();
	unsigned int y = spot->GetY();

	for(AActor::Iterator iter = AActor::GetIterator();iter.Next();)
	{
		// We want to check where the actor is heading instead of the exact
		// tile it exists in since this is essentially how Wolf3D handled things
		// We must first determine if the monster has moved into the destination
		// tile or not.  (Half way to destination.)

		const dirtype offsetDir = iter->distance >= TILEGLOBAL/2 ? iter->dir : nodir;

		// Players need not be checked
		if(iter != ob && !iter->player && (iter->flags & FL_SOLID) &&
			static_cast<unsigned int>(iter->tilex+dirdeltax[offsetDir]) == x &&
			static_cast<unsigned int>(iter->tiley+dirdeltay[offsetDir]) == y)
			return false;
	}
	return true;
}

/*
==================================
=
= TryWalk
=
= Attempts to move ob in its current (ob->dir) direction.
=
= If blocked by either a wall or an actor returns FALSE
=
= If move is either clear or blocked only by a door, returns TRUE and sets
=
= ob->tilex         = new destination
= ob->tiley
= ob->distance      = TILEGLOBAl, or -doornumber if a door is blocking the way
=
= If a door is in the way, an OpenDoor call is made to start it opening.
= The actor code should wait until the door has been fully opened
=
==================================
*/

// Returns 1 - Wait for Door, 0 - Blocked, -1 - Continue checks
static inline short CheckSide(AActor *ob, unsigned int x, unsigned int y, MapTrigger::Side dir, bool canuse)
{
	MapSpot spot = map->GetSpot(x, y, 0);
	if(spot->tile && spot->sideSolid[dir])
	{
		if(canuse)
		{
			bool used = false;
			for(unsigned int i = 0;i < spot->triggers.Size();++i)
			{
				if(spot->triggers[i].monsterUse && spot->triggers[i].activate[dir])
				{
					if(map->ActivateTrigger(spot->triggers[i], dir, ob))
						used = true;
				}
			}
			if(used && spot->thinker)
			{
				// Wait for door
				ob->distance = -1;
				return 1;
			}
		}
		if(spot->slideAmount[dir] != 0xffff)
			return 0;
	}

	if(!TrySpot(ob, spot))
		return 0;
	return -1;
}
#define CHECKSIDE(x,y,dir) \
{ \
	short _cs; \
	if((_cs = CheckSide(ob, x, y, dir, !!(ob->flags & FL_CANUSEWALLS))) >= 0) \
		return _cs != 0; \
}
#define CHECKDIAG(x,y,dir) \
{ \
	short _cs; \
	if((_cs = CheckSide(ob, x, y, dir, false)) >= 0) \
		return _cs != 0; \
}



bool TryWalk (AActor *ob)
{
	word zonex = ob->tilex;
	word zoney = ob->tiley;

	switch (ob->dir)
	{
		case north:
			CHECKSIDE(ob->tilex,ob->tiley-1,MapTrigger::South);
			zoney--;
			break;

		case northeast:
			CHECKDIAG(ob->tilex+1,ob->tiley-1,MapTrigger::South);
			CHECKDIAG(ob->tilex+1,ob->tiley,MapTrigger::West);
			CHECKDIAG(ob->tilex,ob->tiley-1,MapTrigger::South);
			zonex++;
			zoney--;
			break;

		case east:
			CHECKSIDE(ob->tilex+1,ob->tiley,MapTrigger::West);
			zonex++;
			break;

		case southeast:
			CHECKDIAG(ob->tilex+1,ob->tiley+1,MapTrigger::North);
			CHECKDIAG(ob->tilex+1,ob->tiley,MapTrigger::West);
			CHECKDIAG(ob->tilex,ob->tiley+1,MapTrigger::North);
			zonex++;
			zoney++;
			break;

		case south:
			CHECKSIDE(ob->tilex,ob->tiley+1,MapTrigger::North);
			zoney++;
			break;

		case southwest:
			CHECKDIAG(ob->tilex-1,ob->tiley+1,MapTrigger::North);
			CHECKDIAG(ob->tilex-1,ob->tiley,MapTrigger::East);
			CHECKDIAG(ob->tilex,ob->tiley+1,MapTrigger::North);
			zonex--;
			zoney++;
			break;

		case west:
			CHECKSIDE(ob->tilex-1,ob->tiley,MapTrigger::East);
			zonex--;
			break;

		case northwest:
			CHECKDIAG(ob->tilex-1,ob->tiley-1,MapTrigger::South);
			CHECKDIAG(ob->tilex-1,ob->tiley,MapTrigger::East);
			CHECKDIAG(ob->tilex,ob->tiley-1,MapTrigger::South);
			zonex--;
			zoney--;
			break;

		case nodir:
			return false;

		default:
			Printf ("Walk: Bad dir");
			assert(ob->dir <= nodir);
	}

	ob->EnterZone(map->GetSpot(zonex, zoney, 0)->zone);

	ob->distance = TILEGLOBAL;
	return true;
}


/*
==================================
=
= SelectDodgeDir
=
= Attempts to choose and initiate a movement for ob that sends it toward
= the player while dodging
=
= If there is no possible move (ob is totally surrounded)
=
= ob->dir           =       nodir
=
= Otherwise
=
= ob->dir           = new direction to follow
= ob->distance      = TILEGLOBAL or -doornumber
= ob->tilex         = new destination
= ob->tiley
=
==================================
*/

static FRandom pr_newchasedir("NewChaseDir");
void SelectDodgeDir (AActor *ob)
{
	int         deltax,deltay,i;
	unsigned    absdx,absdy;
	dirtype     dirtry[5];
	dirtype     turnaround,tdir;

	if (ob->flags & FL_FIRSTATTACK)
	{
		//
		// turning around is only ok the very first time after noticing the
		// player
		//
		turnaround = nodir;
		ob->flags &= ~FL_FIRSTATTACK;
	}
	else
		turnaround=opposite[ob->dir];

	deltax = ob->target->tilex - ob->tilex;
	deltay = ob->target->tiley - ob->tiley;

	//
	// arange 5 direction choices in order of preference
	// the four cardinal directions plus the diagonal straight toward
	// the player
	//

	if (deltax>0)
	{
		dirtry[1]= east;
		dirtry[3]= west;
	}
	else
	{
		dirtry[1]= west;
		dirtry[3]= east;
	}

	if (deltay>0)
	{
		dirtry[2]= south;
		dirtry[4]= north;
	}
	else
	{
		dirtry[2]= north;
		dirtry[4]= south;
	}

	//
	// randomize a bit for dodging
	//
	absdx = abs(deltax);
	absdy = abs(deltay);

	if (absdx > absdy)
	{
		tdir = dirtry[1];
		dirtry[1] = dirtry[2];
		dirtry[2] = tdir;
		tdir = dirtry[3];
		dirtry[3] = dirtry[4];
		dirtry[4] = tdir;
	}

	if (pr_newchasedir() < 128)
	{
		tdir = dirtry[1];
		dirtry[1] = dirtry[2];
		dirtry[2] = tdir;
		tdir = dirtry[3];
		dirtry[3] = dirtry[4];
		dirtry[4] = tdir;
	}

	dirtry[0] = diagonal [ dirtry[1] ] [ dirtry[2] ];

	//
	// try the directions util one works
	//
	for (i=0;i<5;i++)
	{
		if ( dirtry[i] == nodir || dirtry[i] == turnaround)
			continue;

		ob->dir = dirtry[i];
		if (TryWalk(ob))
			return;
	}

	//
	// turn around only as a last resort
	//
	if (turnaround != nodir)
	{
		ob->dir = turnaround;

		if (TryWalk(ob))
			return;
	}

	ob->dir = nodir;
}


/*
============================
=
= SelectChaseDir
=
= As SelectDodgeDir, but doesn't try to dodge
=
============================
*/

void SelectChaseDir (AActor *ob)
{
	int     deltax,deltay;
	dirtype d[3];
	dirtype tdir, olddir, turnaround;


	olddir=ob->dir;
	turnaround=opposite[olddir];

	deltax=ob->target->tilex - ob->tilex;
	deltay=ob->target->tiley - ob->tiley;

	d[1]=nodir;
	d[2]=nodir;

	if (deltax>0)
		d[1]= east;
	else if (deltax<0)
		d[1]= west;
	if (deltay>0)
		d[2]=south;
	else if (deltay<0)
		d[2]=north;

	if (abs(deltay)>abs(deltax))
	{
		tdir=d[1];
		d[1]=d[2];
		d[2]=tdir;
	}

	if (d[1]==turnaround)
		d[1]=nodir;
	if (d[2]==turnaround)
		d[2]=nodir;


	if (d[1]!=nodir)
	{
		ob->dir=d[1];
		if (TryWalk(ob))
			return;     /*either moved forward or attacked*/
	}

	if (d[2]!=nodir)
	{
		ob->dir=d[2];
		if (TryWalk(ob))
			return;
	}

	/* there is no direct path to the player, so pick another direction */

	if (olddir!=nodir)
	{
		ob->dir=olddir;
		if (TryWalk(ob))
			return;
	}

	if (pr_newchasedir()>128)      /*randomly determine direction of search*/
	{
		for (tdir=north; tdir<=west; tdir=(dirtype)(tdir+1))
		{
			if (tdir!=turnaround)
			{
				ob->dir=tdir;
				if ( TryWalk(ob) )
					return;
			}
		}
	}
	else
	{
		for (tdir=west; tdir>=north; tdir=(dirtype)(tdir-1))
		{
			if (tdir!=turnaround)
			{
				ob->dir=tdir;
				if ( TryWalk(ob) )
					return;
			}
		}
	}

	if (turnaround !=  nodir)
	{
		ob->dir=turnaround;
		if (ob->dir != nodir)
		{
			if ( TryWalk(ob) )
				return;
		}
	}

	ob->dir = nodir;                // can't move
}


/*
============================
=
= SelectRunDir
=
= Run Away from player
=
============================
*/

void SelectRunDir (AActor *ob)
{
	int deltax,deltay;
	dirtype d[3];
	dirtype tdir;


	deltax=ob->target->tilex - ob->tilex;
	deltay=ob->target->tiley - ob->tiley;

	if (deltax<0)
		d[1]= east;
	else
		d[1]= west;
	if (deltay<0)
		d[2]=south;
	else
		d[2]=north;

	if (abs(deltay)>abs(deltax))
	{
		tdir=d[1];
		d[1]=d[2];
		d[2]=tdir;
	}

	ob->dir=d[1];
	if (TryWalk(ob))
		return;     /*either moved forward or attacked*/

	ob->dir=d[2];
	if (TryWalk(ob))
		return;

	/* there is no direct path to the player, so pick another direction */

	if (pr_newchasedir()>128)      /*randomly determine direction of search*/
	{
		for (tdir=north; tdir<=west; tdir=(dirtype)(tdir+1))
		{
			ob->dir=tdir;
			if ( TryWalk(ob) )
				return;
		}
	}
	else
	{
		for (tdir=west; tdir>=north; tdir=(dirtype)(tdir-1))
		{
			ob->dir=tdir;
			if ( TryWalk(ob) )
				return;
		}
	}

	ob->dir = nodir;                // can't move
}

/*
============================
=
= SelectWanderDir
=
= Pick a random direction.
=
============================
*/

void SelectWanderDir(AActor *ob)
{
	if(ob->dir == nodir)
		ob->dir = (dirtype)(pr_newchasedir()&7);

	// Randomly keep direction if possible.
	if(pr_newchasedir() < 150)
	{
		if(TryWalk(ob))
			return;
	}

	dirtype turnaround = opposite[ob->dir];
	const dirtype startdir = ob->dir;

	if (pr_newchasedir()>128)      /*randomly determine direction of search*/
	{
		for (dirtype tdir=(dirtype)((startdir+1)&7); tdir!=startdir; tdir=(dirtype)((tdir+1)&7))
		{
			if (tdir!=turnaround)
			{
				ob->dir=tdir;
				if ( TryWalk(ob) )
					return;
			}
		}
	}
	else
	{
		for (dirtype tdir=(dirtype)((startdir-1)&7); tdir!=startdir; tdir=(dirtype)((tdir-1)&7))
		{
			if (tdir!=turnaround)
			{
				ob->dir=tdir;
				if ( TryWalk(ob) )
					return;
			}
		}
	}

	if (turnaround != nodir)
	{
		ob->dir=turnaround;
		if (ob->dir != nodir)
		{
			if ( TryWalk(ob) )
				return;
		}
	}

	ob->dir = nodir;                // can't move

	
}

/*
=================
=
= MoveObj
=
= Moves ob be move global units in ob->dir direction
= Actors are not allowed to move inside the player
= Does NOT check to see if the move is tile map valid
=
= ob->x                 = adjusted for new position
= ob->y
=
=================
*/

bool MoveObj (AActor *ob, int32_t move)
{
	switch (ob->dir)
	{
		case north:
			ob->y -= move;
			break;
		case northeast:
			ob->x += move;
			ob->y -= move;
			break;
		case east:
			ob->x += move;
			break;
		case southeast:
			ob->x += move;
			ob->y += move;
			break;
		case south:
			ob->y += move;
			break;
		case southwest:
			ob->x -= move;
			ob->y += move;
			break;
		case west:
			ob->x -= move;
			break;
		case northwest:
			ob->x -= move;
			ob->y -= move;
			break;

		case nodir:
			return true;

		default:
			Printf ("MoveObj: bad dir!\n");
			assert(ob->dir <= nodir);
	}

	//
	// check to make sure it's not on top of player
	//
	for(unsigned int i = 0;i < Session::ActiveSlotCount();++i)
	{
		if (map->CheckLink(ob->GetZone(), players[i].mo->GetZone(), true))
		{
			fixed r = ob->radius + players[i].mo->radius;
			if (abs(ob->x - players[i].mo->x) > r || abs(ob->y - players[i].mo->y) > r)
				continue;

			if ((players[i].mo->flags & FL_SHOOTABLE) && ob->GetClass()->Meta.GetMetaInt(AMETA_Damage) >= 0)
				DamageActor (players[i].mo, ob, ob->GetDamage());

			//
			// back up
			//
			switch (ob->dir)
			{
				case north:
					ob->y += move;
					break;
				case northeast:
					ob->x -= move;
					ob->y += move;
					break;
				case east:
					ob->x -= move;
					break;
				case southeast:
					ob->x -= move;
					ob->y -= move;
					break;
				case south:
					ob->y -= move;
					break;
				case southwest:
					ob->x += move;
					ob->y -= move;
					break;
				case west:
					ob->x += move;
					break;
				case northwest:
					ob->x += move;
					ob->y += move;
					break;

				case nodir:
					return false;
			}
			return false;
		}
	}
	ob->distance -=move;

	// Check for touching objects
	for(AActor::Iterator iter = AActor::GetIterator().Next();iter;)
	{
		AActor *check = iter;
		iter.Next();

		if(check == ob || (check->flags & FL_SOLID))
			continue;

		fixed r = check->radius + ob->radius;
		if(abs(ob->x - check->x) <= r &&
			abs(ob->y - check->y) <= r)
			check->Touch(ob);
	}

	return true;
}

/*
=============================================================================

								STUFF

=============================================================================
*/


/*
===================
=
= DamageActor
=
= Called when the player succesfully hits an enemy.
=
= Does damage points to enemy ob, either putting it into a stun frame or
= killing it.
=
===================
*/

static FRandom pr_damagemobj("ActorTakeDamage");
void DamageActor (AActor *ob, AActor *attacker, unsigned damage)
{
	if (ob->player)
	{
		if(!Net::CanDamage(attacker, ob))
			return;

		ob->player->TakeDamage(damage, attacker);
		return;
	}

	// A burst can retain its target after an earlier hit has killed it. Do
	// not run death rewards, drops, or kill credit again for the later hits.
	// Revived monsters have positive health and can be damaged normally.
	if(ob->health <= 0)
		return;

	madenoise = true;

	//
	// do double damage if shooting a non attack mode actor
	//
	if ( !(ob->flags & FL_ATTACKMODE) )
		damage <<= 1;

	NetDPrintf("%s %d points\n", __FUNCTION__, FixedMul(damage, gamestate.difficulty->PlayerDamageFactor));
	ob->health -= FixedMul(damage, gamestate.difficulty->PlayerDamageFactor);
	// Ensure that we're targetting a player for now.
	if(attacker && attacker->player)
		ob->target = attacker;

	if (ob->health<=0)
	{
		if(attacker)
		{
			ob->killerx = attacker->x;
			ob->killery = attacker->y;
		}
		ob->Die();
	}
	else
	{
		if (! (ob->flags & FL_ATTACKMODE) )
			FirstSighting (ob, ob->SeeState);             // put into combat mode

		if(ob->PainState && pr_damagemobj() < ob->painchance)
			ob->SetState(ob->PainState);
	}
}

/*
=============================================================================

								CHECKSIGHT

=============================================================================
*/

bool CheckSlidePass(unsigned int style, unsigned int intercept, unsigned int amount)
{
	if(!amount)
		return false;

	switch(style)
	{
		default:
			return intercept < amount;
		case SLIDE_Split:
			return (unsigned int)abs((int)(FRACUNIT - intercept*2)) < amount;
		case SLIDE_Invert:
			return intercept>(FRACUNIT-amount);
	}
}

static inline bool TileBlocksSight(MapSpot spot)
{
	if(!spot || !spot->tile)
		return false;
	// Corridor 7 decides by the map marker, not by what is drawn. Its CheckLine
	// (CORR7CD.EXE 1ef0:1b83 in the Ghidra export), which serves the player's
	// guns and every alien's sight and shot alike, lets a line through a solid
	// cell only when plane 1 there holds 105 or 107, or 106 on the last frame
	// of a force field's opening (which the port marks 107). Marker 105 is the
	// see-through screen: the electric fences (walls 6 and 14), the girder
	// trusses (wall 24) and some glass. Marker 104 glass, closed force fields
	// and the health chamber's shutter all block. Before GitHub #31 every
	// marker-105 cell blocked too, which left floor 11's fenced-in aliens
	// unkillable.
	//
	// Not corridor7SightTransparent: that flag is also how the renderer traces
	// through keyed pixels, and a closed chamber shutter carries it.
	if(IWad::CheckGameFilter("Corridor7"))
		return spot->corridor7WallMarker != 105 && spot->corridor7WallMarker != 107;
	return !spot->tile->sightTransparent && !spot->corridor7SightTransparent;
}

// Helps prevent leakage cases in CheckLine
static inline bool CheckAdjacentTileBlockage(int x, int y, int lastx, int lasty) {
	int adjacentX, adjacentY;
	if (abs(lastx - x) != 1 || abs(lasty - y) != 1)
		return false;

	adjacentX = lastx > x ? x + 1 : x - 1;
	adjacentY = lasty > y ? y + 1 : y - 1;

	MapSpot adjacentSpot1 = map->GetSpot(adjacentX, y, 0);
	MapSpot adjacentSpot2 = map->GetSpot(x, adjacentY, 0);
	if (TileBlocksSight(adjacentSpot1) && TileBlocksSight(adjacentSpot2))
		return true;

	return false;
}

/*
=====================
=
= CheckLine
=
= Returns true if a straight line between the player and ob is unobstructed
=
=====================
*/
bool CheckLine (const AActor *ob, const AActor *ob2)
{
	int         x1,y1,xt1,yt1,x2,y2,xt2,yt2;
	int         x,y;
	int         xdist,ydist,xstep,ystep;
	int         partial,delta;
	int32_t     ltemp;
	int         xfrac,yfrac,deltafrac;
	unsigned    intercept;
	MapTile::Side	direction;
	int			lastx, lasty;

	if (!ob2)
		return false;

	x1 = ob->x >> UNSIGNEDSHIFT;            // 1/256 tile precision
	y1 = ob->y >> UNSIGNEDSHIFT;
	xt1 = x1 >> 8;
	yt1 = y1 >> 8;

	x2 = ob2->x >> UNSIGNEDSHIFT;
	y2 = ob2->y >> UNSIGNEDSHIFT;
	xt2 = ob2->tilex;
	yt2 = ob2->tiley;

	xdist = abs(xt2-xt1);

	if (xdist > 0)
	{
		if (xt2 > xt1)
		{
			partial = 256-(x1&0xff);
			xstep = 1;
			direction = MapTile::East;
		}
		else
		{
			partial = x1&0xff;
			xstep = -1;
			direction = MapTile::West;
		}

		deltafrac = abs(x2-x1);
		delta = y2-y1;
		// Multiplied: delta is the signed difference between two coordinates
		// and is negative for half the directions a sight line can take, which
		// makes the shift undefined. The scale is what was meant.
		ltemp = ((int32_t)delta*256)/deltafrac;
		if (ltemp > 0x7fffl)
			ystep = 0x7fff;
		else if (ltemp < -0x7fffl)
			ystep = -0x7fff;
		else
			ystep = ltemp;
		yfrac = y1 + (((int32_t)ystep*partial) >>8);

		lastx = xt1;
		lasty = yt1;

		x = xt1+xstep;
		xt2 += xstep;
		do
		{
			y = yfrac>>8;
			yfrac += ystep;

			MapSpot spot = map->GetSpot(x, y, 0);
			
			if (!spot->tile)
			{
				if (CheckAdjacentTileBlockage(x, y, lastx, lasty))
					return false;
			}
			else if (TileBlocksSight(spot))
			{
				if (spot->slideAmount[direction] == 0)
					return false;

				//
				// see if the door is open enough
				//
				intercept = yfrac - ystep / 2;

				if (!CheckSlidePass(spot->slideStyle, intercept, spot->slideAmount[direction]))
					return false;

			}
			lastx = x;
			lasty = y;

			x += xstep;
		} while (x != xt2);
	}

	ydist = abs(yt2-yt1);

	if (ydist > 0)
	{
		if (yt2 > yt1)
		{
			partial = 256-(y1&0xff);
			ystep = 1;
			direction = MapTile::South;
		}
		else
		{
			partial = y1&0xff;
			ystep = -1;
			direction = MapTile::North;
		}

		deltafrac = abs(y2-y1);
		delta = x2-x1;
		// Multiplied: delta is the signed difference between two coordinates
		// and is negative for half the directions a sight line can take, which
		// makes the shift undefined. The scale is what was meant.
		ltemp = ((int32_t)delta*256)/deltafrac;
		if (ltemp > 0x7fffl)
			xstep = 0x7fff;
		else if (ltemp < -0x7fffl)
			xstep = -0x7fff;
		else
			xstep = ltemp;
		xfrac = x1 + (((int32_t)xstep*partial) >>8);

		lasty = yt1;
		lastx = xt1;

		y = yt1 + ystep;
		yt2 += ystep;
		do
		{
			x = xfrac>>8;
			xfrac += xstep;

			MapSpot spot = map->GetSpot(x, y, 0);

			if (!spot->tile)
			{
				if (CheckAdjacentTileBlockage(x, y, lastx, lasty))
					return false;
			}
			else if (TileBlocksSight(spot))
			{
				if (spot->slideAmount[direction] == 0)
					return false;

				//
				// see if the door is open enough
				//
				intercept = xfrac - xstep / 2;

				if (intercept>spot->slideAmount[direction])
					return false;
			}
			lastx = x;
			lasty = y;

			y += ystep;
		} while (y != yt2);
	}

	return true;
}

/*
================
=
= CheckSight
=
= Checks a straight line between player and current object
=
= If the sight is ok, check alertness and angle to see if they notice
=
= returns true if the player has been spoted
=
================
*/

#define MINSIGHT (0x18000l*64)

// Whether ob can hear the noise made this frame by target's side: the noise
// reaches ob's zone through open doors -- or anywhere, for a map-wide intruder
// alert -- and ob's hearing reaches that far.
static bool HearsNoise (const AActor *ob, const AActor *target, double maxheardist)
{
	if (!madenoise)
		return false;
	if (!madenoiseEverywhere && !map->CheckLink(ob->GetZone(), target->GetZone(), true))
		return false;
	const uint32_t distance = MAX(abs(target->x - ob->x), abs(target->y - ob->y))*64;
	return maxheardist < 0.00001 || distance < maxheardist;
}

static bool CheckSightTo (AActor *ob, AActor *target, double minseedist, double maxseedist, double maxheardist, double fov, bool hearing=true)
{
	if (!(target->flags & FL_SHOOTABLE))
		return false;

	//
	// if the target is real close, sight is automatic
	//
	int32_t deltax = target->x - ob->x;
	int32_t deltay = target->y - ob->y;
	uint32_t distance = MAX(abs(deltax), abs(deltay))*64;

	if (hearing && !(ob->flags & FL_AMBUSH) && HearsNoise(ob, target, maxheardist))
		return true;

	// Corridor 7 lets no alien notice the player from a sound area that is not
	// joined to the player's -- not by sight, and not even at point-blank range:
	// SightPlayer (CORR7CD.EXE 1374b) and CheckSight (13072) both test the
	// area first. Upstream gated only hearing, so aliens across a closed door
	// or a sealed boundary saw the player through it -- on secret floor 2 (the
	// laser maze) that woke the whole Bandor room the moment the player
	// stepped out of the elevator (GitHub #68). Players and bots are left as
	// they were: this is the aliens' rule.
	// An actor that has never stood in a sound area (placed on a door, say) has
	// no area to compare and is left to the tests below.
	if (!ob->player && IWad::CheckGameFilter("Corridor7") &&
		ob->GetZone() && target->GetZone() &&
		!map->CheckLink(ob->GetZone(), target->GetZone(), true))
		return false;

	if (minseedist > 0.00001 &&
		distance < minseedist)
		return false;
	if (maxseedist > 0.00001 &&
		distance > maxseedist)
		return false;

	if (distance < MINSIGHT)
		return true;

	if(fov < 359.75)
	{
		//
		// see if they are looking in the right direction
		//
		fov /= 2;
		float angle = (float) atan2 ((float) deltay, (float) deltax);
		if (angle<0)
			angle = (float) (M_PI*2+angle);
		angle_t iangle = 0-(angle_t)(angle*ANGLE_180/M_PI);
		angle_t lowerAngle = MIN(iangle, ob->angle);
		angle_t upperAngle = MAX(iangle, ob->angle);
		if(MIN(upperAngle - lowerAngle, lowerAngle - upperAngle) > angle_t(fov*ANGLE_1))
			return false;
	}

	//
	// trace a line to check for blocking tiles (corners)
	//
	return CheckLine (ob, target);
}

static int CheckSight (AActor *ob, double minseedist, double maxseedist, double maxheardist, double fov, bool hearing=true)
{
	for(unsigned int i = 0;i < Session::ActiveSlotCount();++i)
	{
		if(CheckSightTo(ob, players[i].mo, minseedist, maxseedist, maxheardist, fov, hearing))
			return i;
	}
	return -1;
}


/*
===============
=
= FirstSighting
=
= Puts an actor into attack mode and possibly reverses the direction
= if the player is behind it
=
===============
*/

static void FirstSighting (AActor *ob, const Frame *state)
{
	PlaySoundLocActor(ob->seesound, ob);
	ob->speed = ob->runspeed;

	if (ob->distance < 0)
		ob->distance = 0;       // ignore the door opening command

	ob->flags &= ~(FL_PATHING|FL_C7NOISEWAKE);
	ob->flags |= FL_ATTACKMODE|FL_FIRSTATTACK;

	if(state)
		ob->SetState(state);
}

// The Intruder Alert wall panel (GitHub #24).
//
// CORR7CD.EXE 14bfd: the panel plays one of its two alarm sounds and sets
// DS:b3d7 -- the noise flag a gunshot sets -- and does nothing else. The main
// loop clears that flag before the next frame's actors think (bf8e), so the
// alarm is one frame of noise, judged by the same rules as gunfire in
// SightPlayer (136e1): an alien whose area is connected to the player's reacts
// after its usual reaction delay; an ambush alien usually does not, and
// sometimes wakes after a long one; an alien in a sealed-off area hears
// nothing. That is what madenoise already means here.
//
// It used to wake every live monster on the floor at once, bosses and ambushes
// included, with no regard for doors. The reporter liked the panic of that, so
// it survives as an option: the map-wide rule lets the noise through every door
// and wall, and changes nothing else -- an ambush alien, boss or not, gets the
// same chance as under the classic rule, and an alien's own hearing range
// still applies.
void P_Corridor7IntruderAlert(AActor *activator)
{
	madenoise = true;
	if(gamestate.c7IntruderAlert == 1)
		madenoiseEverywhere = true;
	if(activator)
		NetDPrintf("Intruder alert raised (%s rule)\n",
			gamestate.c7IntruderAlert == 1 ? "map-wide" : "classic");
}

void P_AlertCorridor7MonstersNear(AActor *source, AActor *target, fixed radius)
{
	if(!source || !target)
		return;

	// Ailoprobes, Eitaks, and a discovered Bandor alert the nearby group, not
	// the entire floor. Requiring a clear trace keeps sealed rooms dormant, and
	// so does requiring the two to share a sound area: the original lets
	// nothing notice the player from an area that is not joined to theirs, so
	// an alarm must not carry across one either (GitHub #68).
	//
	// An alerted alien is told where the player is, not made to fire: it starts
	// the same reaction delay as one that saw the player itself, and its
	// FirstSighting -- sound, then chase -- comes when that runs out. Going
	// straight to FirstSighting skipped the delay for a whole group at once
	// (GitHub #69).
	for(AActor::Iterator iterator = AActor::GetIterator();iterator.Next();)
	{
		AActor *actor = iterator.Item();
		if(actor == source || actor == target || actor->player || actor->health <= 0 ||
			!(actor->flags & FL_ISMONSTER) || !(actor->flags & FL_SHOOTABLE) ||
			!actor->SeeState || (actor->flags & FL_ATTACKMODE) ||
			MAX(abs(actor->x-source->x), abs(actor->y-source->y)) > radius ||
			!map->CheckLink(source->GetZone(), actor->GetZone(), true) ||
			!CheckLine(source, actor))
		{
			continue;
		}
		// Already counting down from its own sighting or an earlier alarm.
		if(actor->sighttime != actor->GetDefault()->sighttime ||
			(actor->flags & FL_C7NOISEWAKE))
			continue;
		actor->target = target;
		actor->flags &= ~FL_AMBUSH;
		StartReactionDelay(actor);
	}
}



/*
===============
=
= SightPlayer
=
= Called by actors that ARE NOT chasing the player.  If the player
= is detected (by sight, noise, or proximity), the actor is put into
= it's combat frame and true is returned.
=
= Incorporates a random reaction delay
=
===============
*/

static FRandom pr_sight("SightPlayer");

// Starts SightPlayer's reaction delay: the actor has noticed a player and will
// react (FirstSighting) once sightrandom and then sighttime have counted down.
static void StartReactionDelay (AActor *ob)
{
	ob->flags &= ~FL_C7NOISEWAKE;
	ob->sighttime = ob->GetDefault()->sighttime;
	--ob->sighttime; // We need to somehow mark we started.
	ob->sightrandom = 1; // Account for tic.
	if(ob->GetDefault()->sightrandom)
		ob->sightrandom += pr_sight()/ob->GetDefault()->sightrandom;
}
static FRandom pr_c7ambush("C7AmbushNoise");

// An ambush alien hearing noise, Corridor 7's way (CORR7CD.EXE 13760). Ambush
// does not make it deaf: on each frame of noise it hears, it draws a number,
// and above 230 -- 25 times in 256 -- it gives up its ambush and will come
// looking after (another draw + 1) * 32 tics, between half a second and two
// minutes. Seeing the player before then brings it at once. Otherwise it keeps
// waiting for the player to show themselves, as Wolfenstein's ambushers do.
static void C7AmbushHearsNoise (AActor *ob, double maxheardist)
{
	int heard = -1;
	for(unsigned int i = 0;i < Session::ActiveSlotCount() && heard < 0;++i)
	{
		if(players[i].mo && (players[i].mo->flags & FL_SHOOTABLE) &&
			HearsNoise(ob, players[i].mo, maxheardist))
			heard = i;
	}
	if(heard < 0 || pr_c7ambush() <= 230)
		return;

	// The flag, not the value, marks this countdown as begun: a delay this
	// long counts down through the actor's default sighttime on its way to
	// zero, and the default is what an idle actor holds.
	ob->target = players[heard].mo;
	ob->flags &= ~FL_AMBUSH;
	ob->flags |= FL_C7NOISEWAKE;
	ob->sighttime = (pr_c7ambush() + 1) << 5;
	ob->sightrandom = 0;
}

bool SightPlayer (AActor *ob, double minseedist, double maxseedist, double maxheardist, double fov, const Frame *state)
{
	if (notargetmode)
		return false;

	if (ob->flags & FL_ATTACKMODE)
	{
		ob->sighttime = ob->GetDefault()->sighttime;
		ob->flags &= ~(FL_ATTACKMODE|FL_C7NOISEWAKE);
	}

	if ((ob->flags & FL_C7NOISEWAKE) || ob->sighttime != ob->GetDefault()->sighttime)
	{
		if (ob->flags & FL_C7NOISEWAKE)
		{
			// An ambush alien's delayed wake: counted down, and cut short
			// the moment it sees a player -- seeing, not hearing (1371c).
			const int player = CheckSight (ob, minseedist, maxseedist, maxheardist, fov, false);
			if (player < 0 && ob->sighttime > 0)
			{
				--ob->sighttime;
				return false;
			}
			if (player >= 0)
				ob->target = players[player].mo;
		}
		else
		{
			//
			// count down reaction time
			//
			if (ob->sightrandom)
			{
				--ob->sightrandom;
				return false;
			}

			if (ob->sighttime > 0)
			{
				--ob->sighttime;
				return false;
			}
		}
	}
	else
	{
		// An ambusher only ever sees. Noise is its draw above, never a reason
		// to react now -- including in the frame the draw takes its ambush.
		const bool ambush = (ob->flags & FL_AMBUSH) != 0;
		if (ambush && madenoise && IWad::CheckGameFilter("Corridor7"))
			C7AmbushHearsNoise (ob, maxheardist);

		int player = CheckSight (ob, minseedist, maxseedist, maxheardist, fov, !ambush);
		if (player >= 0)
		{
			ob->target = players[player].mo;
			ob->flags &= ~(FL_AMBUSH|FL_C7NOISEWAKE);

			// Seen: the ordinary reaction delay, whatever the noise began.
			StartReactionDelay(ob);
		}
		return false;
	}

	FirstSighting (ob, state);

	return true;
}
