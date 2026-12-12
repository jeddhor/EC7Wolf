/*
** c_cvars.h
**
**---------------------------------------------------------------------------
** Copyright 2011 Braden Obrzut
** All rights reserved.
**
** Redistribution and use in source and binary forms, with or without
** modification, are permitted provided that the following conditions
** are met:
**
** 1. Redistributions of source code must retain the above copyright
**    notice, this list of conditions and the following disclaimer.
** 2. Redistributions in binary form must reproduce the above copyright
**    notice, this list of conditions and the following disclaimer in the
**    documentation and/or other materials provided with the distribution.
** 3. The name of the author may not be used to endorse or promote products
**    derived from this software without specific prior written permission.
**
** THIS SOFTWARE IS PROVIDED BY THE AUTHOR ``AS IS'' AND ANY EXPRESS OR
** IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES
** OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED.
** IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR ANY DIRECT, INDIRECT,
** INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT
** NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
** DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
** THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
** (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
** THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
**---------------------------------------------------------------------------
**
**
*/

// There's no console yet, but I'm putting user configurable stuff in here in
// case I get around to it in the future.

#ifndef __C_CVARS__
#define __C_CVARS__

#include "wl_def.h"
#include "zstring.h"

void FinalReadConfig();
void ReadConfig();
void WriteConfig();

extern enum Aspect
{
	ASPECT_NONE,
	ASPECT_16_9,
	ASPECT_16_10,
	ASPECT_17_10,
	ASPECT_4_3,
	ASPECT_5_4,
	ASPECT_64_27,	// marketed as 21:9
	ASPECT_32_9
} r_ratio;

extern bool		forcegrabmouse;
extern bool		r_depthfog;
extern bool		vid_fullscreen;
extern Aspect	vid_aspect;
extern bool		vid_vsync;
extern FString	vid_renderer;	// "software" | "opengl" | "vulkan" -- what is running
// What the player asked for, which is what gets written back to the config. The
// two differ when a machine cannot provide the requested renderer and startup
// demotes it for this run; saving the demotion would quietly discard the
// player's choice the first time they launched on a broken driver.
extern FString	vid_renderer_requested;
extern bool		vid_gldebug;	// install KHR_debug callback + GL error checks
// Per-frame GL timing breakdown, printed periodically. Off by default and free
// when off; the timers are only read inside the live render path.
extern bool		vid_glprofile;
// Use the ripped CD soundtrack when it is installed. The Audio menu exposes
// this as a Music device choice, so the disc can be switched off without
// deleting the files.
extern bool		snd_cdmusic;
// OpenGL texture filtering: 0 nearest (the original look), 1 bilinear,
// 2 supersampled. Palette indices cannot be averaged, so every tap is resolved
// to RGB before it is mixed; see the world fragment shader.
extern int		vid_glfilter;
// OpenGL multisample antialiasing: 0 off, or 2/4/8 samples. Smooths geometry
// edges, and with it sprite/masked silhouettes via alpha-to-coverage.
extern int		vid_glmsaa;
extern int		vid_maxfps;		// frame-rate cap; 0 = unlimited
// Use the Real-ESRGAN asset pack when one is installed beside the game data.
// Mutually exclusive with vid_xbrz, which would be filtering art that has
// already been enlarged; the menu turns each off as the other goes on.
extern bool		vid_upscaled_assets;
extern int		vid_xbrz;		// xBRZ image scaling: 0 = off, 1 = auto, 2-6 = factor
extern int		vid_renderscale;// 1 = render at the video mode, 2-4 = render that
								// many times smaller and scale up to the window
extern bool		r_interpolate;				// master motion interpolation switch
extern bool		r_interpolate_camera;		// interpolate the player camera
extern bool		r_interpolate_actors;		// interpolate non-camera actors
extern bool		r_interpolate_dynamicwalls;	// interpolate doors/pushwalls (Phase 7)
extern bool		quitonescape;
extern fixed	movebob;
extern bool c7_minihud, c7_numeric_hud, c7_minihud_score;
extern bool c7_confirm_quicksave;
extern bool c7_fullbright_sprites, c7_red_card_icon;
extern int c7_minihud_style, c7_shotgun_preset;
extern int c7_intruder_alert;
extern int c7_alien_capacity;
extern int c7_map_fixes;
extern int c7_lighting, c7_brightness, c7_filter_screens;

extern float	localDesiredFOV;
//
// control info
//
extern  bool		alwaysrun;
extern  bool		mouseenabled, mousemovesforward, joystickenabled;
// Which control scheme "restore defaults" puts back: see ControlScheme::Style.
// Written by the installer when the player picks one, so the answer survives
// into the game rather than being guessed at from the bindings themselves.
extern  int			controlstyle;

#endif /* __C_CVARS__ */
