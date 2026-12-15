#include "c_cvars.h"
#include "m_classes.h"
#include "c7_menu.h"
#include "id_ca.h"
#include "wl_def.h"
#include "net_watchdog.h"
#include "wl_menu.h"
#include "wl_play.h"
#ifdef MISTER_HYBRID
#include "mister/mister.h"
#endif
#include "id_sd.h"
#include "id_vl.h"
#include "id_vh.h"
#include "id_us.h"
#include "textures/textures.h"
#include "g_mapinfo.h"
#include "v_palette.h"
#include "colormatcher.h"
#include "wl_iwad.h"
#include "r_xbrz.h"

bool 			Menu::close = false;
FTexture		*Menu::cursor = NULL;
unsigned int	Menu::lastIndexDrawn = 0;

EColorRange MenuItem::getTextColor() const
{
	static const GameInfo::EFontColors colors[2][4] =
	{
		{GameInfo::MENU_DISABLED, GameInfo::MENU_LABEL, GameInfo::MENU_HIGHLIGHT, GameInfo::MENU_INVALID},
		{GameInfo::MENU_DISABLED, GameInfo::MENU_SELECTION, GameInfo::MENU_HIGHLIGHTSELECTION, GameInfo::MENU_INVALIDSELECTION}
	};
	return gameinfo.FontColors[colors[isSelected()][getActive()]];
}

MenuItem::MenuItem(const char string[80], MENU_LISTENER_PROTOTYPE(activateListener)) :
	activateListener(activateListener), enabled(true), highlight(false),
	picture(NULL), pictureX(-1), pictureY(-1), visible(true),
	textVisible(true), activateSoundEnabled(true),
	activateSound("menu/activate")
{
	setText(string);
}

void MenuItem::activate()
{
	if(activateListener != NULL)
		activateListener(menu->getCurrentPosition());
}

void MenuItem::draw()
{
	if(!textVisible)
		return;

	if(picture)
		VWB_DrawGraphic(picture, pictureX == -1 ? menu->getX() + 32 : pictureX, pictureY == -1 ? PrintY : pictureY, MENU_CENTER);

	US_Print(BigFont, getString(), getTextColor());
	PrintX = menu->getX() + menu->getIndent();
}

// --- value text for label/value skins ------------------------------------
// These return what the row currently reads as, so a skin can lay a menu out as
// two columns instead of letting each item paint itself. They deliberately
// duplicate no drawing logic: each one reports the same state its draw() shows.

FString BooleanMenuItem::getValueText() const
{
	return value ? "On" : "Off";
}

FString MenuSwitcherMenuItem::getValueText() const
{
	// A row that opens another screen shows an affordance, not a value.
	return ">";
}

FString MultipleChoiceMenuItem::getValueText() const
{
	if(curOption < 0 || (unsigned)curOption >= numOptions || options[curOption] == NULL)
		return FString();

	FString value = options[curOption];
	// Some option lists name themselves, because without a label column the
	// option text was the only thing on the row -- "Aspect: Auto". Once the row
	// has a real label that prefix is said twice, so drop it. Only when the item
	// carries an explicit label, so untouched menus keep reading as before.
	if(label.IsNotEmpty())
	{
		const long sep = value.IndexOf(": ");
		if(sep > 0)
			value = value.Mid(sep + 2);
	}
	return value;
}

FString SliderMenuItem::getValueText() const
{
	// Percent of full travel: the numeric scale differs per slider (volume runs
	// to MAX_VOLUME, view size to 21), and a percentage is comparable across them.
	if(max <= 0)
		return FString();
	FString out;
	out.Format("%d%%", (value * 100 + max / 2) / max);
	return out;
}

bool MenuItem::isSelected() const
{
	return !menu->isAnimating() && menu->getIndex(menu->getCurrentPosition()) == this;
}

void MenuItem::setPicture(const char* picture, int x, int y)
{
	this->picture = TexMan(picture);
	pictureX = x;
	pictureY = y;
}

void MenuItem::setText(const char string[80])
{
	height = 13;
	strcpy(this->string, string);
	for(unsigned int i = 0;i < 80;i++)
	{
		if(string[i] == '\n')
			height += 13;
		else if(string[i] == '\0')
			break;
	}
}

LabelMenuItem::LabelMenuItem(const char string[36]) : MenuItem(string)
{
	setEnabled(false);
}

void LabelMenuItem::draw()
{
	int oldWindowX = WindowX;
	int oldWindowY = WindowY;
	WindowX = menu->getX();
	WindowW = menu->getWidth();
	US_CPrint(BigFont, string, gameinfo.FontColors[GameInfo::MENU_TITLE]);
	WindowX = oldWindowX;
	WindowY = oldWindowY;
}

BooleanMenuItem::BooleanMenuItem(const char string[36], bool &value, MENU_LISTENER_PROTOTYPE(activateListener)) : MenuItem(string, activateListener), value(value)
{
}

void BooleanMenuItem::activate()
{
	value ^= 1;
	MenuItem::activate();
}

void BooleanMenuItem::draw()
{
	if(IWad::CheckGameFilter("Corridor7"))
	{
		const int x = PrintX-23;
		const int y = PrintY+2;
		DrawWindow(x, y, 9, 9, MENUWIN_BACKGROUND, MENUWIN_BOTBORDER, MENUWIN_TOPBORDER);
		if(value)
			VWB_Clear(MENUWINHGLT_TOPBORDER, x+2, y+2, x+7, y+7);
	}
	else
	{
		static FTexture *selected = TexMan("M_SELCT"), *deselected = TexMan("M_NSELCT");
		if(value)
			VWB_DrawGraphic(selected, PrintX-24, PrintY+3, MENU_CENTER);
		else
			VWB_DrawGraphic(deselected, PrintX-24, PrintY+3, MENU_CENTER);
	}
	MenuItem::draw();
}

MenuSwitcherMenuItem::MenuSwitcherMenuItem(const char string[36], Menu &menu, MENU_LISTENER_PROTOTYPE(activateListener)) : MenuItem(string, activateListener), menu(menu)
{
}

// Moving between two menu screens changes only the column of items; under the
// Corridor 7 skin the splash art on the left is identical either side of the
// switch, so dipping the whole display to black to swap a list of words throws
// away the one part of the picture that was never going to change. Fade just the
// column instead, and leave the art standing.
//
// Both guards matter. The skin declines for every other game, which keeps their
// menus exactly as they were; and an already-faded screen needs the whole
// picture brought back rather than the column, which is the state the F-key
// entry points from gameplay arrive in.
static bool MenuColumnFade(const Menu *menu, bool out)
{
	if(screenfaded || menusAreFaded)
		return false;
	return C7Menu_FadeColumn(menu, out);
}

void MenuSwitcherMenuItem::activate()
{
	// If there is an activateListener then use it to determine if the menu should switch
	if(activateListener == NULL || activateListener(MenuItem::menu->getCurrentPosition()))
	{
		if(!MenuColumnFade(MenuItem::menu, true))
			MenuFadeOut();
		menu.show();
		if(!Menu::areMenusClosed())
		{
			// The column fade draws as it goes. Drawing first would put the
			// returned-to screen on the display at full strength for a frame
			// before the fade began.
			if(!MenuColumnFade(MenuItem::menu, false))
			{
				MenuItem::menu->draw();
				MenuFadeIn();
			}
		}
	}
}

SliderMenuItem::SliderMenuItem(int &value, int width, int max, const char begString[36], const char endString[36], MENU_LISTENER_PROTOTYPE(activateListener)) : MenuItem(endString, activateListener), value(value), width(width), max(max)
{
	strcpy(this->begString, begString);
}

void SliderMenuItem::draw()
{
	US_Print(BigFont, begString, getTextColor());
	PrintX += 8;

	unsigned int bx = PrintX, by = PrintY+1, bw = width, bh = 10;
	MenuToRealCoords(bx, by, bw, bh, MENU_CENTER);

	DrawWindow(PrintX, PrintY+1, width, 10, MENUWIN_BACKGROUND, MENUWIN_BOTBORDER, MENUWIN_TOPBORDER);

	//calc position
	int x = int(ceil((double(width-20)/double(max))*double(value)));
	x -= x+20 >= width ? 1 : 0;

	bx = PrintX + x;
	by = PrintY + 1;
	bw = 20;
	bh = 10;
	MenuToRealCoords(bx, by, bw, bh, MENU_CENTER);

	DrawWindow(PrintX + x, PrintY + 1, 20, 10, MENUWINHGLT_BACKGROUND, MENUWINHGLT_BOTBORDER, MENUWINHGLT_TOPBORDER);

	PrintX += width+8;
	MenuItem::draw();
}

void SliderMenuItem::left()
{
	value -= value > 0 ? 1 : 0;
	if(activateListener != NULL)
		activateListener(menu->getCurrentPosition());
	SD_PlaySound("menu/move1");
}

void SliderMenuItem::right()
{
	value += value < max ? 1 : 0;
	if(activateListener != NULL)
		activateListener(menu->getCurrentPosition());
	SD_PlaySound("menu/move1");
}

MultipleChoiceMenuItem::MultipleChoiceMenuItem(MENU_LISTENER_PROTOTYPE(changeListener), const char** options, unsigned int numOptions, int curOption) : MenuItem("", changeListener),
	curOption(curOption), numOptions(numOptions)
{
	// Copy all of the options
	this->options = new char *[numOptions];
	for(unsigned int i = 0;i < numOptions;i++)
	{
		if(options[i] == NULL)
			this->options[i] = NULL;
		else
		{
			this->options[i] = new char[strlen(options[i])+1];
			strcpy(this->options[i], options[i]);
		}
	}

	// clamp current option
	if(curOption < 0)
		curOption = 0;
	else if((unsigned)curOption >= numOptions)
		curOption = numOptions-1;

	while(options[curOption] == NULL)
	{
		curOption--; // Easier to go backwards
		if(curOption < 0)
			curOption = numOptions-1;
	}

	if(numOptions > 0)
		setText(options[curOption]);
}

MultipleChoiceMenuItem::~MultipleChoiceMenuItem()
{
	for(unsigned int i = 0;i < numOptions;i++)
		delete[] options[i];
	delete[] options;
}

void MultipleChoiceMenuItem::activate()
{
	right();
}

void MultipleChoiceMenuItem::setCurrentOption(int option)
{
	if(option < 0 || (unsigned)option >= numOptions || options[option] == NULL)
		return;
	curOption = option;
	setText(options[option]);
}

void MultipleChoiceMenuItem::draw()
{
	DrawWindow(PrintX, PrintY, menu->getWidth()-menu->getIndent()-menu->getX(), BigFont->GetHeight(), BKGDCOLOR, BKGDCOLOR, BKGDCOLOR);
	MenuItem::draw();
}

void MultipleChoiceMenuItem::left()
{
	do
	{
		curOption--;
		if(curOption < 0)
			curOption = numOptions-1;
	}
	while(options[curOption] == NULL);
	setText(options[curOption]);
	if(activateListener != NULL)
		activateListener(curOption);
	SD_PlaySound("menu/move1");
}

void MultipleChoiceMenuItem::right()
{
	do
	{
		curOption++;
		if((unsigned)curOption >= numOptions)
			curOption = 0;
	}
	while(options[curOption] == NULL);
	setText(options[curOption]);
	if(activateListener != NULL)
		activateListener(curOption);
	SD_PlaySound("menu/move1");
}

TextInputMenuItem::TextInputMenuItem(const FString &text, unsigned int max, MENU_LISTENER_PROTOTYPE(preeditListener), MENU_LISTENER_PROTOTYPE(posteditListener), bool clearFirst) : MenuItem("", posteditListener), clearFirst(clearFirst), max(max), preeditListener(preeditListener)
{
	setValue(text);
}

// Passed to the Corridor 7 editor so it can write the text being typed into
// this item; c7_menu.cpp cannot see TextInputMenuItem itself.
static void SetTextInputValue(MenuItem *item, const FString &text)
{
	static_cast<TextInputMenuItem *>(item)->setValue(text);
}

void TextInputMenuItem::activate()
{
	if(preeditListener == NULL || preeditListener(menu->getCurrentPosition()))
	{
		if(C7Menu_Active())
		{
			FString edited = clearFirst ? FString() : FString(getValue());
			if(C7Menu_LineInput(menu, this, edited, max, SetTextInputValue))
				MenuItem::activate();
			else
				SD_PlaySound("menu/escape");
			return;
		}

		PrintY = menu->getHeight(menu->getCurrentPosition()) + menu->getY() + 1 + (5-SmallFont->GetHeight()/2);
		char* buffer = new char[max+1];
		bool accept = US_LineInput(SmallFont,
			menu->getX() + menu->getIndent() + 2,
			PrintY, buffer,
			clearFirst ? "" : getValue(), true, max, menu->getWidth() - menu->getIndent() - 16,
			BKGDCOLOR, getTextColor()
		);

		if(accept)
			setValue(buffer);
		delete[] buffer;
		if(accept)
			MenuItem::activate();
		else
		{
			SD_PlaySound("menu/escape");
			PrintY = menu->getHeight(menu->getCurrentPosition()) + menu->getY();
			draw();
		}
	}
}

void TextInputMenuItem::draw()
{
	int color = ColorMatcher.Pick(V_LogColorFromColorRange(getTextColor()));

	DrawWindow(menu->getX() + menu->getIndent(), PrintY, menu->getWidth() - menu->getIndent() - 12, 11, BKGDCOLOR, color, color);
	PrintX = menu->getX() + menu->getIndent() + 2;
	PrintY += 1 + (5-SmallFont->GetHeight()/2);
	US_Print(SmallFont, getValue(), getTextColor());
}

int ControlMenuItem::column = 0;
static const char* const KeyNames[512] =
{
	"?","?","?","?","?","?","?","?",                                //   0
	"BkSp","Tab","?","?","?","Ret","?","?",                      //   8
	"?","?","?","Paus","?","?","?","?",                            //  16
	"?","?","?","Esc","?","?","?","?",                              //  24
	"Spce","!","\"","#","$","?","&","'",                           //  32
	"(",")","*","+",",","-",".","/",                                //  40
	"0","1","2","3","4","5","6","7",                                //  48
	"8","9",":",";","<","=",">","?",                                //  56
	"@","A","B","C","D","E","F","G",                                //  64
	"H","I","J","K","L","M","N","O",                                //  72
	"P","Q","R","S","T","U","V","W",                                //  80
	"X","Y","Z","[","\\","]","^","_",                               //  88
	"`","a","b","c","d","e","f","g",                                //  96
	"h","i","j","k","l","m","n","o",                                // 104
	"p","q","r","s","t","u","v","w",                                // 112
	"x","y","z","{","|","}","~","Del",                              // 120
	"?","?","?","?","?","?","?","?",                                // 128
	"?","?","?","?","?","?","?","?",                                // 136
	"?","?","?","?","?","?","?","?",                                // 144
	"?","?","?","?","?","?","?","?",                                // 152
	"?","?","?","?","?","?","?","?",                                // 160
	"?","?","?","?","?","?","?","?",                                // 168
	"?","?","?","?","?","?","?","?",                                // 176
	"?","?","?","?","?","?","?","?",                                // 184
	"?","?","?","?","?","?","?","?",                                // 192
	"?","?","?","?","?","?","?","?",                                // 200
	"?","?","?","?","?","?","?","?",                                // 208
	"?","?","?","?","?","?","?","?",                                // 216
	"?","?","?","?","?","?","?","?",                                // 224
	"?","?","?","?","?","?","?","?",                                // 232
	"?","?","?","?","?","?","?","?",                                // 240
	"?","?","?","?","?","?","?","?",                                // 248
	"KP0","KP1","KP2","KP3","KP4","KP5","KP6","KP7",                // 256
	"KP8","KP9","Perd","Divd","Mult","Mins","Plus","Entr",          // 264
	"Equl","Up","Down","Rght","Left","Ins","Home","End",            // 272
	"PgUp","PgDn","F1","F2","F3","F4","F5","F6",                    // 280
	"F7","F8","F9","F10","F11","F12","F13","F14",                   // 288
	"F15","?","?","?","NmLk","CpLk","ScLk","RShf",                  // 296
	"Shft","RCtl","Ctrl","RAlt","Alt","RMet","Meta","Supr",         // 304
	"RSpr","Mode","Comp","Help","PrtS","Brk","Pwr","Euro",          // 312
	"Undo","?"                                                      // 320
};

static const char* const MWheelNames[4] = {
	"WhLt", "WhRt", "WhDn", "WhUp"
};

ControlMenuItem::ControlMenuItem(ControlScheme &button) : MenuItem(button.name), button(button)
{
}

void ControlMenuItem::activate()
{
	// The shell asks for any device at once and draws the question in its own
	// language; the column below belongs to the menu it replaced. See
	// C7Menu_BindControl.
	if(C7Menu_BindControl(menu, this, button))
	{
		MenuItem::activate();
		menu->draw();
		return;
	}

	if(mouseenabled)
	{
		// Check for mouse up
		ControlInfo ci;
		do { ReadAnyControl(&ci); } while(ci.button0 || ci.button1);
	}

	DrawWindow(160 + (52*column), PrintY + 1, 50 - 2, 11, MENUWIN_BACKGROUND, MENUWIN_BOTBORDER, MENUWINHGLT_TOPBORDER);
	PrintX = 162 + (52*column);
	US_Print(BigFont, "???");
	VW_UpdateScreen();

	IN_ClearKeysDown();
	ControlInfo ci;
	bool exit = false;
	int btn = 0;
	while(!exit)
	{
		SDL_Delay(5);

		switch(column)
		{
			default:
			case 0:
				if(LastScan != 0)
				{
					ControlScheme::setKeyboard(controlScheme, button.button, LastScan);
					ShootSnd();
					IN_ClearKeysDown();
					exit = true;
				}
				break;
			case 1:
			{
				if(!mouseenabled)
				{
					exit = true;
					break;
				}

				if((btn = IN_MouseButtons()))
				{
					for(int i = 0;btn != 0 && i < 32;i++)
					{
						if(btn & (1<<i))
						{
							ControlScheme::setMouse(controlScheme, button.button, i);
							exit = true;
						}
					}
				}
				else
				{
					if(MouseWheel[di_west])
						btn = ControlScheme::MWheel_Left;
					if(MouseWheel[di_east])
						btn = ControlScheme::MWheel_Right;
					if(MouseWheel[di_north])
						btn = ControlScheme::MWheel_Up;
					if(MouseWheel[di_south])
						btn = ControlScheme::MWheel_Down;

					if(btn)
					{
						ControlScheme::setMouse(controlScheme, button.button, btn);
						exit = true;
					}
				}

				break;
			}
			case 2:
				if(!IN_JoyPresent())
				{
					exit = true;
					break;
				}

				btn = IN_JoyButtons();
				if(btn != 0)
				{
					for(int i = 0;btn != 0 && i < 32;i++)
					{
						if(btn & (1<<i))
						{
							ControlScheme::setJoystick(controlScheme, button.button, i);
							exit = true;
						}
					}
				}
				else
				{
					btn = IN_JoyAxes();
					for(int i = 0;btn != 0 && i < 32;i++)
					{
						if(btn & (1<<i))
						{
							ControlScheme::setJoystick(controlScheme, button.button, i+32);
							exit = true;
						}
					}
				}
				break;
		}

		ReadAnyControl(&ci);
		if(LastScan == sc_Escape)
			break;
	}

	PrintX = menu->getX() + menu->getIndent();

	MenuItem::activate();

	// Setting one vale could affect another
	menu->draw();

	if(mouseenabled)
	{
		// Check for mouse up
		ControlInfo ci;
		do { ReadAnyControl(&ci); } while(ci.button0 || ci.button1);
	}
}

FString ControlMenuItem::getValueText() const
{
	extern int SDL2Backconvert(int sc);

	FString out;
	const int key = SDL2Backconvert(button.keyboard);
	if(button.keyboard >= 0 && button.keyboard < 512 && KeyNames[key])
		out = KeyNames[key];
	if(button.mouse != -1)
	{
		FString btn;
		if(button.mouse >= ControlScheme::MWheel_Left && button.mouse <= ControlScheme::MWheel_Up)
			btn = MWheelNames[button.mouse - ControlScheme::MWheel_Left];
		else
			btn.Format("MS%d", button.mouse);
		if(out.IsNotEmpty())
			out += " / ";
		out += btn;
	}
	if(button.joystick != -1)
	{
		FString btn;
		btn.Format("JS%d", button.joystick);
		if(out.IsNotEmpty())
			out += " / ";
		out += btn;
	}
	if(out.IsEmpty())
		out = "---";
	return out;
}

void ControlMenuItem::draw()
{
	extern int SDL2Backconvert(int sc);

	DrawWindow(159, PrintY, ((52)*3) - 1, 13, BKGDCOLOR, BKGDCOLOR, BKGDCOLOR);
	if(isSelected())
		DrawWindow(160 + (52*column), PrintY + 1, 50 - 2, 11, MENUWIN_BACKGROUND, MENUWIN_BOTBORDER, MENUWIN_TOPBORDER);

	US_Print(BigFont, getString(), getTextColor());

	const int key = SDL2Backconvert(button.keyboard);

	if(button.keyboard >= 0 && button.keyboard < 512 && KeyNames[key])
	{
		PrintX = 162;
		US_Print(BigFont, KeyNames[key], getTextColor());
	}
	if(button.mouse != -1)
	{
		PrintX = 214;
		FString btn;
		if(button.mouse >= ControlScheme::MWheel_Left && button.mouse <= ControlScheme::MWheel_Up)
			btn = MWheelNames[button.mouse - ControlScheme::MWheel_Left];
		else
			btn.Format("MS%d", button.mouse);
		US_Print(BigFont, btn, getTextColor());
	}
	if(button.joystick != -1)
	{
		PrintX = 266;
		FString btn;
		if(button.joystick < 32)
			btn.Format("JY%d", button.joystick);
		else
			btn.Format("A%d%c", (button.joystick-32)/2, (button.joystick&1) ? 'D' : 'U');
		US_Print(BigFont, btn, getTextColor());
	}

	PrintX = menu->getX() + menu->getIndent();
}

void ControlMenuItem::left()
{
	if(column != 0)
		column--;
}

void ControlMenuItem::right()
{
	if(column != 2)
		column++;
}

void Menu::drawGunHalfStep(int x, int y)
{
	// The skin draws its own cursor; this one would land in the wrong place.
	if(C7Menu_Active())
		return;
	// Corridor 7's arrow jumps directly between items with a single sound.
	if(MenuStyle == MENUSTYLE_Wolf)
	{
		VWB_DrawGraphic (cursor, x, y-2, MENU_CENTER);
		VW_UpdateScreen ();
		SD_PlaySound ("menu/move1");
		SDL_Delay (TICS2MS(8));
	}
}

void Menu::eraseGun(int x, int y)
{
	// The skin draws its own cursor; this one would land in the wrong place.
	if(C7Menu_Active())
		return;
	if(MenuStyle == MENUSTYLE_Wolf)
	{
		int gx = x, gy = y, gw = cursor->GetScaledWidth(), gh = cursor->GetScaledHeight();
		MenuToRealCoords(gx, gy, gw, gh, MENU_CENTER);
		VWB_Clear(BKGDCOLOR, gx, gy, gx+gw, gy+gh);
	}
}

Menu::Menu(int x, int y, int w, int indent, MENU_LISTENER_PROTOTYPE(entryListener)) :
	entryListener(entryListener), animating(false), controlHeaders(false),
	curPos(0), headPicture(NULL), headTextInStripes(false),
	headPictureIsAlternate(false), backgroundPicture(NULL),
	backgroundCursorX(0), backgroundCursorY(0), escapeSound("menu/escape"), defaultsListener(NULL),
	height(0), indent(indent), x(x), y(y), w(w),
	itemOffset(0)
{
	for(unsigned int i = 0;i < 36;i++)
		headText[i] = '\0';
}
Menu::~Menu()
{
	clear();
}

void Menu::addItem(MenuItem *item)
{
	item->setMenu(this);
	items.Push(item);
	if(item->isVisible() && !item->isEnabled() && (signed)countItems()-1 == curPos)
		curPos++;
	height += item->getHeight();
}

void Menu::clear()
{
	for(unsigned int i = 0;i < items.Size();i++)
		delete items[i];
	items.Delete(0, items.Size());
}

void Menu::closeMenus(bool close)
{
	if(close)
	{
		MenuFadeOut();
		VL_FadeClear();
	}

	Menu::close = close;
}

unsigned int Menu::countItems() const
{
	unsigned int num = 0;
	for(unsigned int i = 0;i < items.Size();i++)
	{
		if(items[i]->isVisible())
			num++;
	}
	return num;
}

int Menu::getHeight(int position) const
{
	// Make sure we have the position we think we have.
	if(position != -1)
	{
		for(unsigned int i = 0;i < items.Size() && i < (unsigned)position;i++)
		{
			if(!items[i]->isVisible())
				position++;
		}
	}

	unsigned int num = 0;
	unsigned int ignore = itemOffset;
	for(unsigned int i = 0;i < items.Size();i++)
	{
		if((unsigned)position == i)
			break;

		if(items[i]->isVisible())
		{
			if(getY() + num + items[i]->getHeight() + 6 >= 200)
				break;

			if(ignore)
				--ignore;
			else
				num += items[i]->getHeight();
		}
	}
	if(position >= 0)
		return num;
	return num + 6;
}

MenuItem *Menu::getIndex(int index) const
{
	unsigned int idx = 0;
	for(idx = 0;idx < items.Size() && index >= 0;idx++)
	{
		if(items[idx]->isVisible())
			index--;
	}
	idx--;
	return idx >= items.Size() ? items[items.Size()-1] : items[idx];
}

void Menu::drawMenu() const
{
	if(cursor == NULL && MenuStyle != MENUSTYLE_Blake)
		cursor = TexMan("M_CURS1");

	lastIndexDrawn = 0;

	WindowX = PrintX = getX() + getIndent();
	WindowY = PrintY = getY();
	WindowW = 320;
	WindowH = 200;

	PrintY = getY();
	int y = getY();
	int selectedY = getY(); // See later

	unsigned int count = countItems();
	for (unsigned int i = itemOffset; i < count; i++)
	{
		if(i == (unsigned)curPos)
			selectedY = y;
		else
		{
			PrintY = y;
			if(PrintY + getIndex(i)->getHeight() + 6 >= 200)
				break;
			getIndex(i)->draw();
			lastIndexDrawn = i;
		}
		y += getIndex(i)->getHeight();
	}

	if(MenuStyle == MENUSTYLE_Blake)
	{
		double curx = getX() + getIndent() - 1;
		double curw = getWidth() - getIndent() + 1;
		double cury = selectedY;
		double curh = getIndex(curPos)->getHeight();
		MenuToRealCoords(curx, cury, curw, curh, MENU_CENTER);
		VWB_Clear(MENUWIN_BACKGROUND, curx, cury, curx+curw, cury+curh);
	}

	// In order to draw the skill menu correctly we need to draw the selected option now
	if(curPos < (signed)count && curPos >= (signed)itemOffset)
	{
		PrintY = selectedY;
		getIndex(curPos)->draw();
		if(curPos > (signed)lastIndexDrawn)
			lastIndexDrawn = curPos;
	}
}

void Menu::draw() const
{
	R_XBRZNoteScreen(); // a screen, not the game, for C7FilterScreens (#73)

	// Corridor 7 replaces the whole presentation: splash art on the left, the
	// menu in the cleared space on the right. The skin can decline (missing
	// font or art), in which case the stock presentation below still runs.
	if(C7Menu_Active() && C7Menu_Draw(this))
	{
		VW_UpdateScreen();
		return;
	}

	if(backgroundPicture)
	{
		// The picture holds the window and every label; only the cursor moves.
		// The cursor must use the same full-screen 320x200 stretch as
		// CA_CacheScreen (MENU_NONE), not the letterboxed menu scaling, or it
		// drifts off the picture's rows as the window aspect changes.
		CA_CacheScreen(backgroundPicture);
		drawMenu();
		if(cursor && !isAnimating() && countItems() > 0)
			VWB_DrawGraphic(cursor, backgroundCursorX, backgroundCursorY + getHeight(curPos), MENU_NONE);
		VW_UpdateScreen();
		return;
	}

	static FTextureID mcontrolID = TexMan.CheckForTexture("M_MCONTL", FTexture::TEX_Any);
	ClearMScreen();
	if(headPicture && !headPictureIsAlternate)
	{
		DrawStripes(10);
		VWB_DrawGraphic(headPicture, 160-headPicture->GetScaledWidth()/2, 0, MENU_TOP);
	}
	if(mcontrolID.isValid())
	{
		FTexture *mcontrol = TexMan(mcontrolID);
		VWB_DrawGraphic(mcontrol, 160-mcontrol->GetScaledWidth()/2, 200-mcontrol->GetScaledHeight(), MENU_BOTTOM);
	}

	WindowX = 0;
	WindowW = 320;
    PrintY = getY() - 22;
	if(controlHeaders)
	{
		PrintX = getX() + getIndent();
		US_Print(BigFont, "Control", gameinfo.FontColors[GameInfo::MENU_TITLE]);
		PrintX = 168;
		US_Print(BigFont, "Key", gameinfo.FontColors[GameInfo::MENU_TITLE]);
		PrintX = 220;
		US_Print(BigFont, "Mse", gameinfo.FontColors[GameInfo::MENU_TITLE]);
		PrintX = 272;
		US_Print(BigFont, "Joy", gameinfo.FontColors[GameInfo::MENU_TITLE]);
	}
	else
	{
		if(headTextInStripes)
		{
			DrawStripes(10);
			PrintY = 15;
		}

		if(headPictureIsAlternate && headPicture)
			VWB_DrawGraphic(headPicture, 160-headPicture->GetScaledWidth()/2, PrintY, MENU_CENTER);
		else
			US_CPrint(BigFont, headText, gameinfo.FontColors[GameInfo::MENU_TITLE]);
	}

	if(MenuStyle != MENUSTYLE_Blake)
		DrawWindow(getX() - 8, getY() - 3, getWidth(), getHeight(), BKGDCOLOR);
	drawMenu();

	if(cursor && !isAnimating() && countItems() > 0)
		VWB_DrawGraphic (cursor, x - 4, y + getHeight(curPos) - 2, MENU_CENTER);
	VW_UpdateScreen ();
}

// Repaint just the selected row. The stock presentation can do that in place
// with the bitmap font, which is why handle() does it on every keypress. The
// Corridor 7 skin cannot: it owns the whole screen, so an in-place item draw
// lands on top of it in the old font at the old coordinates. That is what
// produced flashes of stale text when changing a value or moving the cursor.
void Menu::redrawSelection()
{
	if(C7Menu_Active())
	{
		draw();
		return;
	}
	PrintX = getX() + getIndent();
	PrintY = getY() + getHeight(curPos);
	getIndex(curPos)->draw();
}

int Menu::handle()
{
	char key;
	static int redrawitem = 1, lastitem = -1;
	int x, y, basey, exit, shape;
	int32_t lastBlinkTime;
	ControlInfo ci;

	if(close)
		return -1;

	x = getX() - 4;
	basey = getY();
	y = basey + getHeight(curPos);

	if (redrawitem)
	{
		redrawSelection();
	}
	VW_UpdateScreen ();

	shape = 0;
	exit = 0;
	lastBlinkTime = GetTimeCount ();
	IN_ClearKeysDown ();

	do
	{
		NetWatch("in a menu");
		//
		// CHANGE GUN SHAPE
		//
		if (getIndent() != 0 && lastBlinkTime != GetTimeCount())
		{
			lastBlinkTime = GetTimeCount();
			TexMan.UpdateAnimations(lastBlinkTime*14);

			if(MenuStyle != MENUSTYLE_Blake)
				cursor = TexMan("M_CURS1");
			draw();
		}
		else SDL_Delay(5);

		CheckPause ();

		//
		// SEE IF ANY KEYS ARE PRESSED FOR INITIAL CHAR FINDING
		//
		key = LastASCII;
		if (key)
		{
			int ok = 0;

			if (key >= 'a')
				key -= 'a' - 'A';

			for (unsigned int i = curPos + 1; i < countItems(); i++)
				if (getIndex(i)->isEnabled() && getIndex(i)->getString()[0] == key)
				{
					curPos = i;
					ok = 1;
					SD_PlaySound("menu/move1");
					IN_ClearKeysDown ();
					break;
				}

			//
			// DIDN'T FIND A MATCH FIRST TIME THRU. CHECK AGAIN.
			//
			if (!ok)
			{
				for (int i = 0; i < curPos; i++)
				{
					if (getIndex(i)->isEnabled() && getIndex(i)->getString()[0] == key)
					{
						curPos = i;
						SD_PlaySound("menu/move1");
						IN_ClearKeysDown ();
						break;
					}
				}
			}
		}

		if(LastScan == SDLx_SCANCODE(DELETE))
		{
			handleDelete();
			LastScan = 0;

			// Leave menu if we delete everything.
			if(countItems() == 0)
			{
				lastitem = curPos; // Prevent redrawing
				exit = 2;
			}
		}

#ifdef MISTER_HYBRID
		// Resolution from the core's menu
		if(MiSTer_UpdateResolution())
			draw();
#endif

		//
		// GET INPUT
		//
		ReadAnyControl (&ci);
		switch (ci.dir)
		{
			default:
				break;

				////////////////////////////////////////////////
				//
				// MOVE UP
				//
			case dir_North:
			{
				if(countItems() <= 1)
					break;

				//
				// MOVE TO NEXT AVAILABLE SPOT
				//
				int oldPos = curPos;
				do
				{
					if (curPos == 0)
					{
						curPos = countItems() - 1;
						itemOffset = curPos - lastIndexDrawn;
					}
					else if (itemOffset > 0 && (unsigned)curPos == itemOffset+1)
					{
						--itemOffset;
						--curPos;
					}
					else
						--curPos;
				}
				while (!getIndex(curPos)->isEnabled());

				if(oldPos - curPos == 1)
				{
					animating = true;
					draw();
					drawGunHalfStep(x, getY() + getHeight(oldPos) - 6);
					animating = false;
				}
				draw();
				SD_PlaySound("menu/move2");
				//
				// WAIT FOR BUTTON-UP OR DELAY NEXT MOVE
				//
				TicDelay (20);
				break;
			}

				////////////////////////////////////////////////
				//
				// MOVE DOWN
				//
			case dir_South:
			{
				if(countItems() <= 1)
					break;

				int oldPos = curPos;
				do
				{
					unsigned int lastPos = countItems() - 1;
					if ((unsigned)curPos == lastPos)
					{
						curPos = 0;
						itemOffset = 0;
					}
					else if (lastIndexDrawn != lastPos && (unsigned)curPos >= lastIndexDrawn-1)
					{
						++itemOffset;
						++curPos;
					}
					else
						++curPos;
				}
				while (!getIndex(curPos)->isEnabled());

				if(oldPos - curPos == -1)
				{
					animating = true;
					draw();
					drawGunHalfStep(x, getY() + getHeight(oldPos) + 6);
					animating = false;
				}
				draw();
				SD_PlaySound("menu/move2");
				//
				// WAIT FOR BUTTON-UP OR DELAY NEXT MOVE
				//
				TicDelay (20);
				break;
			}
			case dir_West:
				getIndex(curPos)->left();
				redrawSelection();
				VW_UpdateScreen();
				TicDelay(20);
				break;
			case dir_East:
				getIndex(curPos)->right();
				redrawSelection();
				VW_UpdateScreen();
				TicDelay(20);
				break;
		}

		// F12 puts the bindings back, on the screen that has any. Answered
		// here rather than by an item because it belongs to the screen as a
		// whole, and a player looking for it should not have to find the
		// right row first.
		if (Keyboard[sc_F12] && defaultsListener != NULL)
		{
			IN_ClearKeysDown();
			const bool changed = defaultsListener(curPos);

			// Drain whatever is still held before this loop reads again.
			//
			// The listener puts a dialog up and that dialog answers the press
			// that dismissed it -- but the press is still reported for a few
			// passes afterwards, and this loop treats a second button as
			// "go back". Measured: confirming the restore closed the controls
			// list and dropped the player onto the screen above it, with
			// ci.button1 set and no key down at all. ControlMenuItem::activate
			// drains the same way for the same reason.
			//
			// Bounded, because a controller with a stuck button would
			// otherwise never let the menu run again.
			for (int settle = 0; settle < 100; ++settle)
			{
				ReadAnyControl(&ci);
				if (!ci.button0 && !ci.button1 && !ci.button2 && !ci.button3)
					break;
				SDL_Delay(5);
			}
			IN_ClearKeysDown();

			if (changed)
			{
				draw();
				VW_UpdateScreen();
			}
			TicDelay(20);
			continue;
		}

		if (ci.button0 || Keyboard[sc_Space] || Keyboard[sc_Enter])
			exit = 1;

		if ((ci.button1 && !Keyboard[sc_Alt]) || Keyboard[sc_Escape])
			exit = 2;

	}
	while (!exit);


	IN_ClearKeysDown ();

	//
	// ERASE EVERYTHING
	//
	if (lastitem != curPos)
	{
		redrawSelection();
		redrawitem = 1;
	}
	else
		redrawitem = 0;

	VW_UpdateScreen ();

	lastitem = curPos;
	switch (exit)
	{
		case 1:
			if(getIndex(curPos)->playActivateSound())
				SD_PlaySound (getIndex(curPos)->getActivateSound());
			getIndex(curPos)->activate();
			if(!Menu::areMenusClosed())
			{
				redrawSelection();
				VW_UpdateScreen();
			}

			// Check for mouse up
			do { ReadAnyControl(&ci); } while(ci.button0);
			return curPos;

		case 2:
			if(!escapeSound.IsEmpty())
				SD_PlaySound(escapeSound);

			// Check for mouse up
			do { ReadAnyControl(&ci); } while(ci.button1);
			return -1;
	}

	return 0;                   // JUST TO SHUT UP THE ERROR MESSAGES!
}

void Menu::setCurrentPosition(int position)
{
	unsigned int count;

	if(position <= 0) // At start
	{
		curPos = 0;
		itemOffset = 0;
	}
	else if((unsigned) position >= (count = countItems())-1) // At end
	{
		curPos = count-1;
		itemOffset = curPos;
		unsigned int accumulatedHeight = getY() + getIndex(itemOffset)->getHeight() + 6;
		while(accumulatedHeight < 200)
		{
			if(itemOffset == 0)
				break;

			accumulatedHeight += getIndex(--itemOffset)->getHeight();
		}
		if(accumulatedHeight >= 200)
			++itemOffset;
	}
	else // Somewhere in the middle
	{
		curPos = position;
		itemOffset = curPos;
		unsigned int accumulatedHeight = getY() + getIndex(itemOffset)->getHeight() + 6;
		unsigned int lastIndex = curPos;
		while(accumulatedHeight < 200)
		{
			if(lastIndex < items.Size()-1)
			{
				accumulatedHeight += getIndex(++lastIndex)->getHeight();
				if(accumulatedHeight >= 200)
					break;
			}

			if(itemOffset > 0)
				accumulatedHeight += getIndex(--itemOffset)->getHeight();
			else
				break;
		}
		if(accumulatedHeight >= 200)
			++itemOffset;
	}
}

void Menu::setBackground(const char* picture, int cursorX, int cursorY)
{
	FTextureID picID = TexMan.CheckForTexture(picture, FTexture::TEX_Any);
	if(picID.isValid())
	{
		backgroundPicture = TexMan(picID);
		backgroundCursorX = cursorX;
		backgroundCursorY = cursorY;
	}
}

void Menu::setHeadPicture(const char* picture, bool isAlt)
{
	// Corridor 7's menus are titled with text over its own backdrop, and it has
	// none of Wolfenstein's banner art. The names still resolve, though --
	// textures.txt maps M_CUSTOM, M_CONTRL and friends by ART chunk index, which
	// under Corridor 7 lands on entirely unrelated graphics. The Controls screen
	// drew one of those next to its title as a small block of garbage; worse,
	// the non-alternate path draws the picture *and* the text, so it was extra
	// rather than instead.
	if(MenuStyle == MENUSTYLE_Corridor7)
		return;

	FTextureID picID = TexMan.CheckForTexture(picture, FTexture::TEX_Any);
	if(picID.isValid())
	{
		headPicture = TexMan(picID);
		headPictureIsAlternate = isAlt;
	}
}

void Menu::setHeadText(const char text[36], bool drawInStripes)
{
	strcpy(headText, text);
	headTextInStripes = drawInStripes;
}

void Menu::show()
{
	if(Menu::areMenusClosed())
		return;

	if(entryListener != NULL)
		entryListener(0);

	if(countItems() == 0) // Do nothing.
		return;
	validateCurPos();

	if(!MenuColumnFade(this, false))
	{
		draw();
		MenuFadeIn();
	}
	WaitKeyUp();

	int item = 0;
	while((item = handle()) != -1) {}

	if(!Menu::areMenusClosed())
	{
		if(!MenuColumnFade(this, true))
			MenuFadeOut ();
	}
}

void Menu::validateCurPos()
{
	if(curPos >= (signed)countItems())
		curPos = countItems()-1;

	// If current item is disable try to move off it
	const int oldCurPos = curPos;
	while(!getIndex(curPos)->isEnabled() && curPos > 0)
		--curPos;

	// Reached top? Try searching downwards
	if(curPos == 0 && !getIndex(0)->isEnabled())
	{
		curPos = oldCurPos+1;
		while(!getIndex(curPos)->isEnabled() && curPos < (signed)countItems())
			++curPos;
	}
}
