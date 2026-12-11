#include "gamepad.h"
#include "controller_ui.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#include <SDL.h>

#include "combat.h"
#include "animation_speed.h"
#include "combat_target.h"
#include "color.h"
#include "dinput.h"
#include "game.h"
#include "game_dialog.h"
#include "game_mouse.h"
#include "gamepad_repeat.h"
#include "ground_loot_navigation.h"
#include "inventory.h"
#include "input.h"
#include "kb.h"
#include "loadsave.h"
#include "loot_gamepad.h"
#include "mainmenu.h"
#include "map.h"
#include "mouse.h"
#include "options.h"
#include "pipboy.h"
#include "object.h"
#include "sfall_config.h"
#include "skilldex_gamepad.h"
#include "skill_target.h"
#include "svga.h"
#include "text_font.h"
#include "tile.h"
#include "window_manager.h"
#include "worldmap.h"

namespace fallout {

// Below this stick deflection (out of 32767) the stick is considered centered.
static constexpr int kGamepadDeadzone = 6000;

// Cursor speed at full stick deflection, px per second.
static constexpr float kGamepadMaxSpeed = 900.0f;

// Trigger press threshold (analog value out of 32767).
static constexpr int kGamepadTriggerThreshold = 16384;

// Stick movement (px) that must accumulate while dormant before the gamepad
// takes the cursor over from the physical mouse. Filters stick drift noise.
static constexpr int kStickIntentPixels = 3;

// Virtual cursor resync threshold: differences larger than this are treated as
// external cursor movement (physical mouse/touchpad), not edge clipping.
static constexpr int kResyncThreshold = 24;

// Maps a gamepad button (or trigger, see kTriggerIndexes below) to a keyboard
// scancode injected into the game's regular keyboard pipeline. Negative values
// select gamepad-specific actions instead of keystrokes:
// - kActionCombatToggle: outside combat starts combat, in combat ends it.
static constexpr int kActionCombatToggle = -1;
static constexpr int kActionToggleHexSnap = -3;

struct GamepadKeyBinding {
    int button;
    int scancode;
    const char* description;
};

static constexpr int kTriggerLeftIndex = SDL_CONTROLLER_BUTTON_MAX;
static constexpr int kTriggerRightIndex = SDL_CONTROLLER_BUTTON_MAX + 1;
static constexpr int kPseudoButtonCount = SDL_CONTROLLER_BUTTON_MAX + 2;

// Naming follows the Steam Deck labeling: shoulders are L1/R1, triggers are
// L2/R2, stick clicks are L3/R3, upper paddles are L4/R4, lower paddles are
// L5/R5. NOTE: SDL numbers the Deck's physical paddles in its own order -
// calibrated against the PADBTN log: PADDLE1 = R4, PADDLE2 = L4,
// PADDLE3 = R5, PADDLE4 = L5.
static const GamepadKeyBinding gKeyBindings[] = {
    { SDL_CONTROLLER_BUTTON_START, SDL_SCANCODE_ESCAPE, "main menu" },
    { SDL_CONTROLLER_BUTTON_B, SDL_SCANCODE_ESCAPE, "cancel/back" },
    { SDL_CONTROLLER_BUTTON_LEFTSTICK, SDL_SCANCODE_P, "pipboy" },
    { SDL_CONTROLLER_BUTTON_X, SDL_SCANCODE_R, "reload" },
    { SDL_CONTROLLER_BUTTON_Y, SDL_SCANCODE_N, "cycle attack mode" },
    { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_SCANCODE_SPACE, "end turn (combat)" },
    { SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_SCANCODE_TAB, "automap" },
    { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_SCANCODE_I, "inventory" },
    { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_SCANCODE_C, "character (SPECIAL)" },
    { SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_SCANCODE_S, "skilldex" },
    { SDL_CONTROLLER_BUTTON_PADDLE2, SDL_SCANCODE_Z, "pipboy rest (L4)" },
    { SDL_CONTROLLER_BUTTON_PADDLE1, SDL_SCANCODE_B, "change hands (R4)" },
    { SDL_CONTROLLER_BUTTON_PADDLE3, kActionCombatToggle, "start/end combat (R5)" },
};

// Increment when gamepad behavior changes; logged at startup so the running
// build can be verified from game.log.
static constexpr int kGamepadBuild = 60;

// Baseline build: hex snap is OFF by default (it was suspected of breaking
// the cursor in menus). L4 toggles it for experimentation.
static bool gHexSnapEnabled = false;
static bool gLootHighlightEnabled = false;

// Hex snapping is for exploration on the local map only. Every modal UI
// screen sets its GameMode flag, so "no UI mode active" doubles as "the
// player is actually walking around".
static constexpr int kUiGameModes = GameMode::kDialog
    | GameMode::kOptions
    | GameMode::kSaveGame
    | GameMode::kLoadGame
    | GameMode::kPreferences
    | GameMode::kHelp
    | GameMode::kEditor
    | GameMode::kPipboy
    | GameMode::kInventory
    | GameMode::kAutomap
    | GameMode::kSkilldex
    | GameMode::kUseOn
    | GameMode::kLoot
    | GameMode::kBarter
    | GameMode::kHero
    | GameMode::kDialogReview
    | GameMode::kCounter
    | GameMode::kWorldmap;

static SDL_GameController* gGameController = nullptr;
static SkilldexGamepadState gSkilldexGamepadState;
static GamepadSkillRepeat gSkillAdjustmentRepeat;
static UiGamepadState gUiGamepadState;
static UiGamepadContext gActiveUiContext = UiGamepadContext::None;
static GroundLootInput gGroundLootInput;
static bool gSuppressLootFocusClick = false;
static CombatTargetInput gCombatTargetInput;
static bool gSuppressCombatTargetClick = false;
static SkillTargetInput gSkillTargetInput;
static bool gSuppressSkillLootModifier = false;
static bool gSuppressSkillHandClick = false;
static AnimationSpeedInput gPreviousSpeedInput;
static LootGamepadState gLootGamepadState;
static bool gLootNeedsSnapshot = true;
static bool gSuppressLeftTriggerClick = false;
static bool gSuppressRightTriggerClick = false;
static unsigned int gLastTicks = 0;

// Virtual cursor position in game screen coordinates, -1 = not synced yet.
static int gVirtualX = -1;
static int gVirtualY = -1;

// Absolute cursor position the game has after our last emitted delta.
static int gLastEmittedX = -1;
static int gLastEmittedY = -1;

static bool gStickWasActive = false;

// Current pressed state of mapped buttons/triggers.
static bool gPrevKeyStates[kPseudoButtonCount];

// Debug logging state for unmapped buttons (paddle discovery).
static bool gPrevControllerButtons[SDL_CONTROLLER_BUTTON_MAX];
static bool gPrevJoystickButtons[64];

// ---------------------------------------------------------------------------
// Quick menu (L5): save / load / exit without touching the native UI.
// ---------------------------------------------------------------------------

static int gQuickMenuWindow = -1;
static unsigned char* gQuickMenuBuffer = nullptr;
static int gQuickMenuSelection = 0;
static bool gQuickMenuConfirm = false;

static const char* quickMenuItem(int index)
{
    const char* items[] = {
        controllerUiText("QUICK SAVE", "\xC1\xDB\xD1\xD2\xD0\xCE\xC5 \xD1\xCE\xD5\xD0\xC0\xCD\xC5\xCD\xC8\xC5"),
        controllerUiText("QUICK LOAD", "\xC1\xDB\xD1\xD2\xD0\xC0\xDF \xC7\xC0\xC3\xD0\xD3\xC7\xCA\xC0"),
        controllerUiText("MAIN MENU", "\xC2 \xC3\xCB\xC0\xC2\xCD\xCE\xC5 \xCC\xC5\xCD\xDE"),
        controllerUiText("CONTROLS / LANGUAGE", "\xD3\xCF\xD0\xC0\xC2\xCB\xC5\xCD\xC8\xC5 / \xDF\xC7\xDB\xCA"),
    };
    return items[index];
}
static constexpr int kQuickMenuItemCount = 4;
static constexpr int kQuickMenuWidth = 340;
static constexpr int kQuickMenuRowHeight = 22;
static constexpr int kQuickMenuHeight = 2 * 12 + kQuickMenuItemCount * kQuickMenuRowHeight;

static int gLootNavCommand = 0;

int gamepadTakeLootNavCommand()
{
    int command = gLootNavCommand;
    gLootNavCommand = 0;
    return command;
}

static int gBarterNavCommand = 0;

int gamepadTakeBarterNavCommand()
{
    int command = gBarterNavCommand;
    gBarterNavCommand = 0;
    return command;
}

static int gDialogNavCommand = 0;

int gamepadTakeDialogNavCommand()
{
    int command = gDialogNavCommand;
    gDialogNavCommand = 0;
    return command;
}

static int gInvenNavCommand = 0;

int gamepadTakeInvenNavCommand()
{
    int command = gInvenNavCommand;
    gInvenNavCommand = 0;
    return command;
}

bool gamepadQuickMenuIsOpen()
{
    return gQuickMenuWindow != -1;
}

static void gamepadQuickMenuDraw()
{
    if (gQuickMenuBuffer == nullptr) {
        return;
    }

    int oldFont = fontGetCurrent();
    fontSetCurrent(101);

    // Full clear each redraw: fontDrawText only sets pixels where glyphs are,
    // so stale markers and highlights survive partial redraws otherwise.
    memset(gQuickMenuBuffer, 0, kQuickMenuWidth * kQuickMenuHeight);

    if (gQuickMenuConfirm) {
        unsigned char* dest1 = gQuickMenuBuffer + kQuickMenuWidth * 28 + 40;
        fontDrawText(dest1, controllerUiText("QUICK LOAD?", "\xC1\xDB\xD1\xD2\xD0\xC0\xDF \xC7\xC0\xC3\xD0\xD3\xC7\xCA\xC0?"), kQuickMenuWidth, kQuickMenuWidth, _colorTable[18979]);
        unsigned char* dest2 = gQuickMenuBuffer + kQuickMenuWidth * 56 + 40;
        fontDrawText(dest2, controllerUiText("A - YES,  B - NO", "A - \xC4\xC0,  B - \xCD\xC5\xD2"), kQuickMenuWidth, kQuickMenuWidth, _colorTable[32328]);

        fontSetCurrent(oldFont);
        windowRefresh(gQuickMenuWindow);
        return;
    }

    for (int index = 0; index < kQuickMenuItemCount; index++) {
        const char* marker = index == gQuickMenuSelection ? "> " : "  ";
        char line[64];
        snprintf(line, sizeof(line), "%s%s", marker, quickMenuItem(index));

        unsigned char* dest = gQuickMenuBuffer
            + kQuickMenuWidth * (12 + index * kQuickMenuRowHeight)
            + 16;
        fontDrawText(dest, line, kQuickMenuWidth, kQuickMenuWidth,
            _colorTable[index == gQuickMenuSelection ? 18979 : 32328]);
    }

    fontSetCurrent(oldFont);

    windowRefresh(gQuickMenuWindow);
}

static void gamepadQuickMenuClose()
{
    gQuickMenuConfirm = false;
    if (gQuickMenuWindow != -1) {
        windowDestroy(gQuickMenuWindow);
        gQuickMenuWindow = -1;
        gQuickMenuBuffer = nullptr;
    }

    // Buttons that are still held while the menu closes must not surface as
    // fresh presses to the regular bindings (e.g. X would trigger a reload
    // right after an X quick save).
    if (gGameController != nullptr) {
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_B] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_X] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_X) != 0;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_Y] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_PADDLE4] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_PADDLE4) != 0;
    }
}

static void gamepadQuickMenuExecute(int selection)
{
    gamepadQuickMenuClose();

    switch (selection) {
    case 0:
        lsgSaveGame(LOAD_SAVE_MODE_QUICK);
        break;
    case 1:
        lsgLoadGame(LOAD_SAVE_MODE_QUICK);
        break;
    case 3:
        gamepadEndUiInput();
        enqueueInputEvent(KEY_F1);
        break;
    case 2:
        // Same as the options screen "Main Menu" button.
        _game_user_wants_to_quit = 2;
        break;
    default:
        break;
    }
}

// Quick menu button edge states at file scope so gamepadQuickMenuOpen can
// sync them: the menu opens while L5 is still held, and the stale false
// sPrevPaddle closed the freshly opened menu on its very first frame (the
// "first L5 press double-fires" bug).
static bool gQuickPrevA = false;
static bool gQuickPrevB = false;
static bool gQuickPrevPaddle = false;
static bool gQuickPrevX = false;
static bool gQuickPrevY = false;

static void gamepadQuickMenuOpen()
{
    if (gQuickMenuWindow != -1) {
        return;
    }

    int x = (screenGetWidth() - kQuickMenuWidth) / 2;
    int y = (screenGetHeight() - kQuickMenuHeight) / 2;
    gQuickMenuWindow = windowCreate(x, y, kQuickMenuWidth, kQuickMenuHeight, 0, WINDOW_MOVE_ON_TOP);
    if (gQuickMenuWindow == -1) {
        return;
    }

    gQuickMenuBuffer = windowGetBuffer(gQuickMenuWindow);
    gQuickMenuSelection = 0;
    gQuickMenuConfirm = false;

    // The menu opens while its buttons may be held: seed the edge states
    // from the physical pad so the first Process frame does not treat them
    // as fresh presses (the first-L5 double-fire).
    if (gGameController != nullptr) {
        gQuickPrevA = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        gQuickPrevB = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0;
        gQuickPrevPaddle = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_PADDLE4) != 0;
        gQuickPrevX = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_X) != 0;
        gQuickPrevY = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;
    }

    gamepadQuickMenuDraw();
}

static void gamepadQuickMenuSelectionIdle()
{
    static bool sPrevMenuUp = false;
    static bool sPrevMenuDown = false;
    bool menuUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
    bool menuDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;

    if (menuUp && !sPrevMenuUp) {
        if (gQuickMenuSelection > 0) {
            gQuickMenuSelection--;
            gamepadQuickMenuDraw();
        }
    } else if (menuDown && !sPrevMenuDown) {
        if (gQuickMenuSelection < kQuickMenuItemCount - 1) {
            gQuickMenuSelection++;
            gamepadQuickMenuDraw();
        }
    }
    sPrevMenuUp = menuUp;
    sPrevMenuDown = menuDown;
}

static void gamepadQuickMenuProcess()
{

    // While the quick menu is open the face buttons are consumed here so
    // their gameplay meaning (and the emulated mouse click) does not fire.
    bool sPrevA = gQuickPrevA;
    bool sPrevB = gQuickPrevB;
    bool sPrevPaddle = gQuickPrevPaddle;
    bool sPrevX = gQuickPrevX;
    bool sPrevY = gQuickPrevY;

    bool aPressed = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
    bool bPressed = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0;
    bool paddlePressed = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_PADDLE4) != 0;
    bool xPressed = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_X) != 0;
    bool yPressed = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;

    if (gQuickMenuConfirm) {
        // Load confirmation: A proceeds, B goes back to the item list.
        if (aPressed && !sPrevA) {
            gamepadQuickMenuExecute(1);
        } else if (bPressed && !sPrevB) {
            gQuickMenuConfirm = false;
            gamepadQuickMenuDraw();
        }
    } else {
        // Direct shortcuts: X saves instantly, Y asks to load - no
        // scrolling needed.
        if (xPressed && !sPrevX) {
            gamepadQuickMenuExecute(0);
        } else if (yPressed && !sPrevY) {
            gQuickMenuConfirm = true;
            gamepadQuickMenuDraw();
        } else if (aPressed && !sPrevA) {
            if (gQuickMenuSelection == 1) {
                gQuickMenuConfirm = true;
                gamepadQuickMenuDraw();
            } else {
                gamepadQuickMenuExecute(gQuickMenuSelection);
            }
        } else if ((bPressed && !sPrevB) || (paddlePressed && !sPrevPaddle)) {
            gamepadQuickMenuClose();
        }

        // D-pad only moves the selection outside confirm mode.
        if (!gQuickMenuConfirm) {
            gamepadQuickMenuSelectionIdle();
        }
    }

    gQuickPrevA = aPressed;
    gQuickPrevB = bPressed;
    gQuickPrevPaddle = paddlePressed;
    gQuickPrevX = xPressed;
    gQuickPrevY = yPressed;
}

bool gamepadInit()
{
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER) != 0) {
        return false;
    }

    // Paddle raw button indexes are controller-specific; ddraw.ini overrides.
    fprintf(stderr, "GAMEPAD build=%d targets=View\n", kGamepadBuild);

    int numJoysticks = SDL_NumJoysticks();
    fprintf(stderr, "GAMEPAD joysticks=%d\n", numJoysticks);

    // Several gamepads may be visible at once: the real hardware, Valve's
    // native HID device (the only one exposing the back paddles as raw
    // buttons) and Steam's virtual pad, which is dead when Steam Input is
    // disabled for the shortcut. Score candidates and open the best one:
    // Valve devices win outright, then the one with the most raw buttons.
    int best = -1;
    int bestScore = -1;
    for (int index = 0; index < numJoysticks; index++) {
        if (SDL_IsGameController(index) != SDL_TRUE) {
            fprintf(stderr, "GAMEPAD joy[%d] name=\"%s\" not-a-gamepad\n",
                index,
                SDL_JoystickNameForIndex(index));
            continue;
        }

        SDL_Joystick* probe = SDL_JoystickOpen(index);
        int buttons = probe != nullptr ? SDL_JoystickNumButtons(probe) : 0;
        if (probe != nullptr) {
            SDL_JoystickClose(probe);
        }

        unsigned short vendor = SDL_JoystickGetDeviceVendor(index);
        const char* name = SDL_JoystickNameForIndex(index);

        // When Steam Input is enabled, SDL also sees Steam's virtual pad.
        // The template on the virtual pad rewrites buttons/axes (R2 became
        // "end combat", the trackpad fed the left stick), so the physical
        // device must always win: exact "Steam Deck" name first, Valve
        // vendor next, then the raw button count as a tiebreaker.
        int score = buttons;
        if (name != nullptr && std::strcmp(name, "Steam Deck") == 0) {
            score += 1000;
        } else if (vendor == 0x28DE) {
            score += 100;
        }
        fprintf(stderr, "GAMEPAD joy[%d] name=\"%s\" vendor=0x%04x buttons=%d score=%d\n",
            index,
            SDL_JoystickNameForIndex(index),
            vendor,
            buttons,
            score);

        if (score > bestScore) {
            bestScore = score;
            best = index;
        }
    }

    if (best != -1) {
        gGameController = SDL_GameControllerOpen(best);
    }

    if (gGameController == nullptr) {
        fprintf(stderr, "GAMEPAD no controller opened\n");
    }

    gLastTicks = SDL_GetTicks();

    // Absence of gamepad is fine - it can be plugged in later.
    return true;
}

void gamepadExit()
{
    if (gGameController != nullptr) {
        SDL_GameControllerClose(gGameController);
        gGameController = nullptr;
    }
}

bool gamepadIsConnected()
{
    return gGameController != nullptr;
}

void gamepadWarpCursor(int x, int y)
{
    int oldX, oldY;
    mouseGetPosition(&oldX, &oldY);
    _mouse_simulate_input(x - oldX, y - oldY, 0);
    gLastEmittedX = gVirtualX = x;
    gLastEmittedY = gVirtualY = y;
}

void gamepadBeginUiInput()
{
    uiGamepadSuspend(gUiGamepadState);
}

void gamepadEndUiInput()
{
    gamepadBeginUiInput();
    if (gGameController == nullptr) return;
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        gPrevKeyStates[i] = SDL_GameControllerGetButton(gGameController,
            static_cast<SDL_GameControllerButton>(i)) != 0;
    }
    gSuppressSkillHandClick = gPrevKeyStates[SDL_CONTROLLER_BUTTON_A];
    gSuppressSkillLootModifier = gPrevKeyStates[SDL_CONTROLLER_BUTTON_LEFTSHOULDER];
    gSuppressLeftTriggerClick = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > kGamepadTriggerThreshold;
    gSuppressRightTriggerClick = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > kGamepadTriggerThreshold;
}

int gamepadUiGetInput(UiGamepadContext context)
{
    uiGamepadUseContext(gUiGamepadState, gGameController, context);
    gActiveUiContext = context;
    int key = inputGetInput();
    gActiveUiContext = UiGamepadContext::None;
    return key;
}

void gamepadResetSkillAdjustmentRepeat()
{
    gSkillAdjustmentRepeat = {};
}

int gamepadGetSkillAdjustmentRepeat()
{
    int direction = 0;
    if (gGameController != nullptr) {
        bool left = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
        bool right = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
        direction = static_cast<int>(right) - static_cast<int>(left);
    }
    int repeat = gSkillAdjustmentRepeat.poll(direction, SDL_GetTicks());
    return repeat < 0 ? KEY_ARROW_LEFT : repeat > 0 ? KEY_ARROW_RIGHT : 0;
}

void gamepadBlockSkillAdjustmentRepeat()
{
    gSkillAdjustmentRepeat.blocked = true;
}

void gamepadBeginLootNavigation()
{
    gLootNavCommand = 0;
    lootGamepadBegin(gLootGamepadState, gGameController);
    gLootNeedsSnapshot = false;
    for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
        gPrevKeyStates[i] = gLootGamepadState.previous[i];
    }
}

void gamepadBeginSkilldex()
{
    skilldexGamepadBegin(gSkilldexGamepadState, gGameController);
    if (gGameController != nullptr) {
        for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) {
            gPrevKeyStates[button] = SDL_GameControllerGetButton(gGameController,
                static_cast<SDL_GameControllerButton>(button)) != 0;
        }
    }
}

// Syncs the state of a mapped button to the game's keyboard pipeline: a
// rising edge produces a key press, a falling edge produces a key release.
static void gamepadSyncKeyBinding(const GamepadKeyBinding& binding, bool pressed)
{
    KeyboardData data;
    data.key = binding.scancode;
    data.down = pressed ? 1 : 0;
    _kb_simulate_key(&data);
}

// Reads the current pressed state of a mapped button or trigger.
static bool gamepadReadMappedButton(int button)
{
    if (button == kTriggerLeftIndex) {
        return SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > kGamepadTriggerThreshold;
    }

    if (button == kTriggerRightIndex) {
        return SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > kGamepadTriggerThreshold;
    }

    return SDL_GameControllerGetButton(gGameController, static_cast<SDL_GameControllerButton>(button)) != 0;
}

// Logs state changes of every button (including ones not available through
// the standard game controller mapping, like Deck paddles) to stderr.
static void gamepadLogUnmappedButtons()
{
    for (int index = 0; index < SDL_CONTROLLER_BUTTON_MAX; index++) {
        bool pressed = SDL_GameControllerGetButton(gGameController, static_cast<SDL_GameControllerButton>(index)) != 0;
        if (pressed != gPrevControllerButtons[index]) {
            fprintf(stderr, "PADBTN %d -> %d\n", index, pressed ? 1 : 0);
            gPrevControllerButtons[index] = pressed;
        }
    }

    SDL_Joystick* joystick = SDL_GameControllerGetJoystick(gGameController);
    int rawCount = SDL_JoystickNumButtons(joystick);
    if (rawCount > 64) {
        rawCount = 64;
    }

    for (int index = 0; index < rawCount; index++) {
        bool pressed = SDL_JoystickGetButton(joystick, index) != 0;
        if (pressed != gPrevJoystickButtons[index]) {
            fprintf(stderr, "RAWBTN %d -> %d\n", index, pressed ? 1 : 0);
            gPrevJoystickButtons[index] = pressed;
        }
    }
}

// Session tracking of corpses the player has taken loot from (by object id,
// which is unique per session - pointers would dangle across map loads).
// Used by the loot highlight to color partially looted corpses differently.
static int gLootedCorpseIds[256];
static int gLootedCorpseCount = 0;

void gamepadMarkCorpseLooted(Object* critter)
{
    if (critter == nullptr) {
        return;
    }

    for (int index = 0; index < gLootedCorpseCount; index++) {
        if (gLootedCorpseIds[index] == critter->id) {
            return;
        }
    }

    if (gLootedCorpseCount < static_cast<int>(sizeof(gLootedCorpseIds) / sizeof(gLootedCorpseIds[0]))) {
        gLootedCorpseIds[gLootedCorpseCount++] = critter->id;
    }
}

static bool gamepadCorpseWasLooted(Object* critter)
{
    for (int index = 0; index < gLootedCorpseCount; index++) {
        if (gLootedCorpseIds[index] == critter->id) {
            return true;
        }
    }

    return false;
}

// Outlines every floor item and lootable corpse on the current elevation so
// loot is visible at a glance (the keyboard equivalent of vanilla's Alt
// highlight, which fallout2-ce does not implement). Bound to L1 as a HOLD:
// shown while the button is down, refreshed continuously so emptied corpses
// go dark as you loot them. Fully looted corpses stay dark; corpses you
// have taken from (but which still hold something) get a different outline
// color so "did I finish this one?" is answerable at a glance.
static void gamepadApplyLootHighlight(bool show)
{
    gLootHighlightEnabled = show;

    int count;
    Object** objects;

    count = objectListCreate(-1, gElevation, OBJ_TYPE_ITEM, &objects);
    for (int index = 0; index < count; index++) {
        Rect rect;
        if (gLootHighlightEnabled) {
            objectSetOutline(objects[index], OUTLINE_TYPE_ITEM, &rect);
        } else {
            objectClearOutline(objects[index], &rect);
        }
    }
    if (count > 0) {
        objectListFree(objects);
    }

    count = objectListCreate(-1, gElevation, OBJ_TYPE_CRITTER, &objects);
    for (int index = 0; index < count; index++) {
        Object* critter = objects[index];
        if (critter == gDude) {
            continue;
        }

        if ((critter->data.critter.combat.results & DAM_DEAD) == 0) {
            continue;
        }

        Rect rect;
        if (!gLootHighlightEnabled || critter->data.inventory.length == 0) {
            // Hidden or fully looted corpses stay dark.
            objectClearOutline(critter, &rect);
            continue;
        }

        if (gamepadCorpseWasLooted(critter)) {
            // Partially looted: something was taken, something remains.
            objectSetOutline(critter, OUTLINE_TYPE_4, &rect);
        } else {
            objectSetOutline(critter, OUTLINE_TYPE_ITEM, &rect);
        }
    }
    if (count > 0) {
        objectListFree(objects);
    }

    tileWindowRefresh();

    fprintf(stderr, "LOOTHIGHLIGHT %d\n", gLootHighlightEnabled ? 1 : 0);
}

// Converts screen point to the center of the hex tile it belongs to.
// Uses the same conversion the game itself uses for the bouncing cursor.
static bool gamepadSnapToHex(int* x, int* y)
{
    int tile = tileFromScreenXY(*x, *y, 0);
    if (tile == -1) {
        return false;
    }

    int screenX;
    int screenY;
    if (tileToScreenXY(tile, &screenX, &screenY, 0) == 0) {
        *x = screenX + 16;
        *y = screenY + 15;
        return true;
    }

    return false;
}

// Syncs gamepad buttons (hotkey bindings, target/loot commands, debug log).
// Runs from the frame input pump regardless of cursor visibility,
// so hotkeys keep working while the cursor is hidden.
bool gamepadIsUiModalActive()
{
    return mainMenuIsActive() || gActiveUiContext != UiGamepadContext::None || gamepadQuickMenuIsOpen();
}

void gamepadProcessButtons()
{
    if (gGameController == nullptr) {
        return;
    }

    AnimationSpeedInput speedInput = {
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_RIGHTSTICK) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0,
    };
    auto speedCommand = animationSpeedPoll(gPreviousSpeedInput, speedInput,
        animationSpeedWorldAvailable(), animationSpeedMenuIsOpen());
    animationSpeedQueueCommand(speedCommand.action);
    if (speedCommand.consume) {
        // A direction used by the selector must not also open inventory or
        // move a combat/loot target when the selector closes in this poll.
        for (int button = 0; button < kPseudoButtonCount; button++) {
            gPrevKeyStates[button] = gamepadReadMappedButton(button);
        }
        bool a = gPrevKeyStates[SDL_CONTROLLER_BUTTON_A];
        if (a) gSuppressSkillHandClick = true;
        if (gPrevKeyStates[kTriggerLeftIndex]) gSuppressLeftTriggerClick = true;
        if (gPrevKeyStates[kTriggerRightIndex]) gSuppressRightTriggerClick = true;
        gSuppressSkillLootModifier = gPrevKeyStates[SDL_CONTROLLER_BUTTON_LEFTSHOULDER];
        SkillTargetInput skill = { speedInput.left, speedInput.right, speedInput.cancel };
        skillTargetPoll(gSkillTargetInput, skill, false, false);
        CombatTargetInput combat = { gPrevKeyStates[SDL_CONTROLLER_BUTTON_BACK],
            speedInput.left, speedInput.right, a, speedInput.cancel };
        combatTargetPoll(gCombatTargetInput, combat, false, false);
        GroundLootInput loot = { false, speedInput.up, speedInput.down,
            speedInput.left, speedInput.right, a, combat.view, speedInput.cancel };
        groundLootPoll(gGroundLootInput, loot, false, false);
        return;
    }

    bool leftShoulderHeld = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
    if (!leftShoulderHeld) gSuppressSkillLootModifier = false;
    bool skillControls = !mainMenuIsActive() && gActiveUiContext == UiGamepadContext::None
        && !gamepadQuickMenuIsOpen() && skillTargetControlsAvailable();
    if (leftShoulderHeld && !gSuppressSkillLootModifier) skillControls = false;
    bool skillCycle = skillControls && skillTargetCanCycle();
    SkillTargetInput skillInput = {
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0,
    };
    int skillEvent = skillTargetPoll(gSkillTargetInput, skillInput, skillControls, skillCycle);
    if (skillEvent != 0) enqueueInputEvent(skillEvent);
    if (skillControls) gPrevKeyStates[SDL_CONTROLLER_BUTTON_B] = skillInput.cancel;
    if (skillCycle) {
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = skillInput.left;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = skillInput.right;
    }

    bool targetAvailable = !mainMenuIsActive()
        && gActiveUiContext == UiGamepadContext::None && !gamepadQuickMenuIsOpen()
        && combatTargetControlsAvailable()
        && SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) == 0;
    CombatTargetInput targetInput = {
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_BACK) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0,
    };
    bool targetControls = targetAvailable && (combatTargetIsActive()
        || (targetInput.view && !gCombatTargetInput.view)
        || (targetInput.cancel && !gCombatTargetInput.cancel));
    int targetEvent = combatTargetPoll(gCombatTargetInput, targetInput, targetAvailable, targetControls);
    if (targetEvent != 0) enqueueInputEvent(targetEvent);
    if (targetControls) {
        if (targetInput.attack) gSuppressCombatTargetClick = true;
        for (int button : { SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B,
                 SDL_CONTROLLER_BUTTON_DPAD_UP,
                 SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_CONTROLLER_BUTTON_DPAD_RIGHT }) {
            gPrevKeyStates[button] = gamepadReadMappedButton(button);
        }
    }

    bool groundLootModifier = !mainMenuIsActive() && !GameMode::isInGameMode(kUiGameModes)
        && gActiveUiContext == UiGamepadContext::None && !gamepadQuickMenuIsOpen()
        && leftShoulderHeld && !gSuppressSkillLootModifier;
    bool lootViewAvailable = !mainMenuIsActive()
        && gActiveUiContext == UiGamepadContext::None && !gamepadQuickMenuIsOpen()
        && !groundLootModifier && groundLootViewAvailable();
    GroundLootInput lootInput = {
        groundLootModifier,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0,
        SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0,
        targetInput.view,
        targetInput.cancel,
    };
    bool corpseControls = lootViewAvailable && (groundLootHasFocus()
        || (lootInput.view && !gGroundLootInput.view));
    GroundLootCommand lootCommand = groundLootPoll(gGroundLootInput, lootInput,
        lootViewAvailable, corpseControls);
    if (lootCommand.reset) enqueueInputEvent(GROUND_LOOT_RESET);
    if (lootCommand.action != 0) enqueueInputEvent(lootCommand.action);
    if (groundLootModifier) {
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = lootInput.up;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = lootInput.down;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = lootInput.left;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = lootInput.right;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = lootInput.activate;
        if (lootInput.activate) gSuppressLootFocusClick = true;
    }
    if (corpseControls) {
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = lootInput.activate;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_B] = lootInput.cancel;
        if (lootInput.activate) gSuppressLootFocusClick = true;
    }

    if (gActiveUiContext != UiGamepadContext::None) {
        int action = uiGamepadPoll(gUiGamepadState, gGameController, gActiveUiContext, SDL_GetTicks());
        if (action != 0) enqueueInputEvent(action);
        for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
            gPrevKeyStates[i] = gUiGamepadState.previous[i];
        }
        return;
    }

    // A native child dialog owns these polls. On returning, snapshot held
    // controls again so its B/Enter cannot cancel or finish the parent too.
    uiGamepadSuspend(gUiGamepadState);

    // Quick menu on L5 (PADDLE4): consumes all gamepad input while open.
    if (gamepadQuickMenuIsOpen()) {
        gamepadQuickMenuProcess();
        return;
    }

    {
        bool paddle4 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_PADDLE4) != 0;
        if (paddle4 && !gPrevKeyStates[SDL_CONTROLLER_BUTTON_PADDLE4]) {
            if (!mainMenuIsActive() && !GameMode::isInGameMode(kUiGameModes) && !isInCombat()) {
                gamepadQuickMenuOpen();
            }
        }
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_PADDLE4] = paddle4;
    }

    // Loot highlight (L1) is a HOLD, like the vanilla Shift highlight:
    // shown while the button is down and refreshed at a steady cadence, so
    // emptied corpses go dark as you loot them without re-pressing.
    if (!mainMenuIsActive() && !GameMode::isInGameMode(kUiGameModes)) {
        static unsigned int sHighlightLastRefresh = 0;
        bool highlightHeld = leftShoulderHeld && !gSuppressSkillLootModifier;
        unsigned int now = SDL_GetTicks();
        if (highlightHeld != gLootHighlightEnabled
            || (highlightHeld && now - sHighlightLastRefresh >= 150)) {
            sHighlightLastRefresh = now;
            gamepadApplyLootHighlight(highlightHeld);
        }
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = highlightHeld;
    }

    // Main menu: the game's own letter shortcuts work natively - expose the
    // ones the player actually needs. X = Load, Y = New Game, Start = Options,
    // B = Exit. Everything else is suspended so no gameplay hotkeys leak into
    // the menu.
    if (mainMenuIsActive()) {
        struct MenuBinding {
            int button;
            int scancode;
        };
        static const MenuBinding menuBindings[] = {
            { SDL_CONTROLLER_BUTTON_X, SDL_SCANCODE_L },
            { SDL_CONTROLLER_BUTTON_Y, SDL_SCANCODE_N },
            { SDL_CONTROLLER_BUTTON_START, SDL_SCANCODE_O },
            { SDL_CONTROLLER_BUTTON_B, SDL_SCANCODE_E },
        };
        for (const MenuBinding& binding : menuBindings) {
            bool pressed = gamepadReadMappedButton(binding.button);
            if (pressed && !gPrevKeyStates[binding.button]) {
                KeyboardData data;
                data.key = binding.scancode;
                data.down = 1;
                _kb_simulate_key(&data);
                data.down = 0;
                _kb_simulate_key(&data);
            }
            gPrevKeyStates[binding.button] = pressed;
        }
        return;
    }

    // Inside modal UI screens (load/save, character editor, inventory,
    // dialogs) the d-pad becomes arrow keys so lists can be scrolled without
    // the mouse. Their gameplay hotkey meaning is suspended while a UI screen
    // is open.
    bool uiActive = GameMode::isInGameMode(kUiGameModes);

    if (GameMode::isInGameMode(GameMode::kSkilldex)) {
        int action = skilldexGamepadPoll(gSkilldexGamepadState, gGameController);
        if (action != 0) {
            if (action >= 501 && action <= 509 && leftShoulderHeld) gSuppressSkillLootModifier = true;
            if (action == 509) gSuppressSkillHandClick = true;
            enqueueInputEvent(action >= 501 && action <= 509
                ? SKILLDEX_GAMEPAD_EVENT_BASE + action - 501 : action);
        }
        // Consume the modal controls so their gameplay hotkeys cannot fire
        // while closing the menu or on the first frame after selection.
        for (int button = 0; button < SDL_CONTROLLER_BUTTON_MAX; button++) {
            gPrevKeyStates[button] = SDL_GameControllerGetButton(gGameController,
                static_cast<SDL_GameControllerButton>(button)) != 0;
        }
        return;
    }

    // Quantity window (how many?): d-pad adjusts by the current step, L1/R1
    // scale the step (1/10/100/1000, cycling), Y = take all (max), A
    // confirms, B cancels via its global Escape binding. The window's own
    // hidden button codes are injected directly: 6000 = +1, 7000 = -1,
    // 5000 = max; 6100/7100/6200/7200 are the gamepad step extensions
    // handled in inventoryQuantitySelect. The native +- buttons only step
    // by one, which is unusable for large cap stacks on a gamepad.
    if (GameMode::isInGameMode(GameMode::kCounter)) {
        gLootNeedsSnapshot = true;
        static bool sPrevQUp = false;
        static bool sPrevQDown = false;
        static bool sPrevQY = false;
        static bool sPrevQA = false;
        static bool sPrevQL1 = false;
        static bool sPrevQR1 = false;
        static unsigned int sQRepeatAt = 0;

        bool qUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        bool qDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
        bool qY = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;
        bool qA = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        bool qL1 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;
        bool qR1 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;

        if (qUp && !sPrevQUp) {
            enqueueInputEvent(6100);
            sQRepeatAt = SDL_GetTicks() + 300;
        } else if (qDown && !sPrevQDown) {
            enqueueInputEvent(7100);
            sQRepeatAt = SDL_GetTicks() + 300;
        } else if (qUp != qDown && SDL_GetTicks() >= sQRepeatAt) {
            // Hold repeat at a fixed pace; one queued event per frame is the
            // window's own apply rate anyway.
            enqueueInputEvent(qUp ? 6100 : 7100);
            sQRepeatAt = SDL_GetTicks() + 150;
        }

        if (qL1 && !sPrevQL1) {
            // Shrink step.
            enqueueInputEvent(7200);
        }
        if (qR1 && !sPrevQR1) {
            // Grow step.
            enqueueInputEvent(6200);
        }

        if (qY && !sPrevQY) {
            enqueueInputEvent(5000);
        }

        if (qA && !sPrevQA) {
            KeyboardData data;
            data.key = SDL_SCANCODE_RETURN;
            data.down = 1;
            _kb_simulate_key(&data);
            data.down = 0;
            _kb_simulate_key(&data);
        }

        static bool sPrevQB = false;
        bool qB = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B) != 0;
        if (qB && !sPrevQB) {
            KeyboardData data;
            data.key = SDL_SCANCODE_ESCAPE;
            data.down = 1;
            _kb_simulate_key(&data);
            data.down = 0;
            _kb_simulate_key(&data);
        }
        sPrevQB = qB;

        sPrevQUp = qUp;
        sPrevQDown = qDown;
        sPrevQY = qY;
        sPrevQA = qA;
        sPrevQL1 = qL1;
        sPrevQR1 = qR1;

        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = qUp;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = qDown;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = qA;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_Y] = qY;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = qL1;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = qR1;
        return;
    }

    // Loot screen navigation: the engine's loot loop owns all drawing and
    // executes these queued commands at its safe point (see inventory.cc).
    if (inventoryLootIsOpen()) {
        if (gLootNeedsSnapshot) gamepadBeginLootNavigation();
        int command = lootGamepadPoll(gLootGamepadState, gGameController);
        if (command >= 1 && command <= 7) {
            gLootNavCommand = command;
        } else if (command != 0) {
            enqueueInputEvent(command);
        }
        // Loot owns all its shortcuts, including Y/B/Start. Consume them so
        // no second action reaches the generic UI or gameplay bindings.
        for (int i = 0; i < SDL_CONTROLLER_BUTTON_MAX; i++) {
            gPrevKeyStates[i] = gLootGamepadState.previous[i];
        }
        return;
    }

    // Barter screen navigation: same queue pattern as the loot screen. The
    // ring is TRADE, four item panels (player inventory, player offer table,
    // barterer offer table, barterer inventory), TALK; d-pad left/right
    // moves through it with wrap-around. X and Y offer the deal (the
    // on-screen TRADE button), A activates whatever the selection is on.
    // While the quantity window is open the kCounter block above consumes
    // the input instead.
    if (GameMode::isInGameMode(GameMode::kBarter)) {
        static bool sPrevNavUp = false;
        static bool sPrevNavDown = false;
        static bool sPrevNavLeft = false;
        static bool sPrevNavRight = false;
        static bool sPrevNavA = false;
        static bool sPrevNavX = false;
        static bool sPrevNavY = false;
        static bool sPrevNavR1 = false;
        static bool sPrevNavL1 = false;

        bool navUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        bool navDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
        bool navLeft = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
        bool navRight = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
        bool navA = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        bool navX = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_X) != 0;
        bool navY = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;
        bool navR1 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
        bool navL1 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;

        if (navDown && !sPrevNavDown) {
            gBarterNavCommand = 1;
        } else if (navUp && !sPrevNavUp) {
            gBarterNavCommand = 2;
        } else if (navLeft && !sPrevNavLeft) {
            gBarterNavCommand = 3;
        } else if (navRight && !sPrevNavRight) {
            gBarterNavCommand = 4;
        } else if (navA && !sPrevNavA) {
            gBarterNavCommand = 5;
        } else if (navX && !sPrevNavX) {
            gBarterNavCommand = 6;
        } else if (navY && !sPrevNavY) {
            // Offer the deal (X duplicate, per user request).
            gBarterNavCommand = 6;
        } else if (navR1 && !sPrevNavR1) {
            // R1: sort the active panel.
            gBarterNavCommand = 7;
        } else if (navL1 && !sPrevNavL1) {
            // L1: cycle the category filter of the active inventory panel.
            gBarterNavCommand = 8;
        }

        sPrevNavUp = navUp;
        sPrevNavDown = navDown;
        sPrevNavLeft = navLeft;
        sPrevNavRight = navRight;
        sPrevNavL1 = navL1;
        sPrevNavA = navA;
        sPrevNavX = navX;
        sPrevNavY = navY;
        sPrevNavR1 = navR1;

        // Consume these buttons locally; do NOT return so the remaining
        // bindings (B = Escape returns to the dialog) keep working.
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = navUp;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = navDown;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = navLeft;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = navRight;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = navA;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_X] = navX;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_Y] = navY;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = navR1;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = navL1;
    }

    // Dialog option navigation: d-pad up/down moves through the reply
    // options, A activates the highlighted one. Only while options are
    // actually on screen (not inside barter, which is also dialog mode).
    if (gameDialogOptionNavActive()) {
        static bool sPrevDlgUp = false;
        static bool sPrevDlgDown = false;
        static bool sPrevDlgA = false;
        static bool sPrevDlgY = false;

        bool dlgUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        bool dlgDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
        bool dlgA = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        bool dlgY = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;

        if (dlgUp && !sPrevDlgUp) {
            gDialogNavCommand = 1;
        } else if (dlgDown && !sPrevDlgDown) {
            gDialogNavCommand = 2;
        } else if (dlgA && !sPrevDlgA) {
            gDialogNavCommand = 3;
        } else if (dlgY && !sPrevDlgY) {
            // Y: barter with the speaker without walking the dialog options.
            gameDialogRequestBarter();
        }

        sPrevDlgUp = dlgUp;
        sPrevDlgDown = dlgDown;
        sPrevDlgA = dlgA;
        sPrevDlgY = dlgY;

        // Consume locally; do NOT return so the remaining bindings keep
        // working. These buttons are also skipped as uiActive arrow keys
        // below.
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = dlgUp;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = dlgDown;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = dlgA;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_Y] = dlgY;
    }

    // Pause/options menu: d-pad cycles Save/Load/Preferences/Exit/Done and
    // parks the cursor on the selected button for feedback; A activates it
    // (native button codes 500-504). Inactive while the save/load/preferences
    // sub-screens are open - there the arrows scroll the slot lists as usual.
    bool optionsNavActive = GameMode::isInGameMode(GameMode::kOptions)
        && !GameMode::isInGameMode(GameMode::kSaveGame)
        && !GameMode::isInGameMode(GameMode::kLoadGame)
        && !GameMode::isInGameMode(GameMode::kPreferences);
    static int sOptionsSelection = 0;
    static bool sOptionsWasActive = false;
    if (!sOptionsWasActive && optionsNavActive) {
        // Fresh menu: default to Save, like the mouse flow.
        sOptionsSelection = 0;
    }
    sOptionsWasActive = optionsNavActive;

    if (optionsNavActive) {
        static bool sPrevOptUp = false;
        static bool sPrevOptDown = false;
        static bool sPrevOptA = false;

        bool optUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        bool optDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
        bool optA = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;

        bool selectionChanged = false;
        if (optUp && !sPrevOptUp) {
            sOptionsSelection = (sOptionsSelection + 4) % 5;
            selectionChanged = true;
        } else if (optDown && !sPrevOptDown) {
            sOptionsSelection = (sOptionsSelection + 1) % 5;
            selectionChanged = true;
        }

        if (selectionChanged) {
            // Park the cursor on the button so the selection is visible.
            int centerX;
            int centerY;
            if (optionsMenuGetButtonCenter(sOptionsSelection, &centerX, &centerY)) {
                int mouseX;
                int mouseY;
                mouseGetPosition(&mouseX, &mouseY);
                _mouse_simulate_input(centerX - mouseX, centerY - mouseY, 0);
            }
        }

        if (optA && !sPrevOptA) {
            // The options loop handles these button codes natively.
            enqueueInputEvent(500 + sOptionsSelection);
            if (sOptionsSelection == 3) {
                // Exit opens the blocking "Are you sure?" yes/no box; a
                // queued Y lands in its input loop and answers "yes".
                enqueueInputEvent(KEY_UPPERCASE_Y);
            }
        }

        sPrevOptUp = optUp;
        sPrevOptDown = optDown;
        sPrevOptA = optA;

        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = optUp;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = optDown;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = optA;
    }

    // Normal inventory screen: d-pad moves the yellow selection through the
    // item list (up/down) and into the equipment slots (right to hand 1,
    // then hand 2, up to armor, left back to the list); A puts the selected
    // item in hand 1 / takes off the selected slot, X = hand 2 / take off.
    // Executed by the inventory loop.
    if (GameMode::isInGameMode(GameMode::kInventory)) {
        static bool sPrevInvUp = false;
        static bool sPrevInvDown = false;
        static bool sPrevInvLeft = false;
        static bool sPrevInvRight = false;
        static bool sPrevInvA = false;
        static bool sPrevInvX = false;
        static bool sPrevInvY = false;
        static bool sPrevInvR1 = false;
        static bool sPrevInvL1 = false;

        bool invUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        bool invDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;
        bool invLeft = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_LEFT) != 0;
        bool invRight = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) != 0;
        bool invA = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        bool invX = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_X) != 0;
        bool invY = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_Y) != 0;
        bool invR1 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) != 0;
        bool invL1 = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0;

        if (invDown && !sPrevInvDown) {
            gInvenNavCommand = 1;
        } else if (invUp && !sPrevInvUp) {
            gInvenNavCommand = 2;
        } else if (invA && !sPrevInvA) {
            gInvenNavCommand = 3;
        } else if (invX && !sPrevInvX) {
            gInvenNavCommand = 4;
        } else if (invRight && !sPrevInvRight) {
            gInvenNavCommand = 5;
        } else if (invLeft && !sPrevInvLeft) {
            gInvenNavCommand = 6;
        } else if (invY && !sPrevInvY) {
            // Y: use the item / reload-unload the hand weapon.
            gInvenNavCommand = 7;
        } else if (invR1 && !sPrevInvR1) {
            // R1: cycle the sort mode (type -> price -> weight).
            gInvenNavCommand = 8;
        } else if (invL1 && !sPrevInvL1) {
            // L1: cycle the category filter of the item list.
            gInvenNavCommand = 9;
        }

        sPrevInvUp = invUp;
        sPrevInvDown = invDown;
        sPrevInvLeft = invLeft;
        sPrevInvRight = invRight;
        sPrevInvA = invA;
        sPrevInvX = invX;
        sPrevInvY = invY;
        sPrevInvR1 = invR1;
        sPrevInvL1 = invL1;

        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = invUp;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = invDown;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_LEFT] = invLeft;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_RIGHT] = invRight;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = invA;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_X] = invX;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_Y] = invY;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_RIGHTSHOULDER] = invR1;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_LEFTSHOULDER] = invL1;
    }

    // Worldmap: the d-pad taps the city district hotkeys - up = 1,
    // right = 2, down = 3, left = 4 (the engine jumps into the hovered
    // city's Nth entrance). Scrolling stays on the left stick and the
    // trackpad edges.
    if (GameMode::isInGameMode(GameMode::kWorldmap)) {
        struct CityKey {
            int button;
            int scancode;
        };
        static const CityKey cityKeys[] = {
            { SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_SCANCODE_1 },
            { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_SCANCODE_2 },
            { SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_SCANCODE_3 },
            { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_SCANCODE_4 },
        };
        for (const CityKey& cityKey : cityKeys) {
            bool pressed = SDL_GameControllerGetButton(gGameController, static_cast<SDL_GameControllerButton>(cityKey.button)) != 0;
            if (pressed && !gPrevKeyStates[cityKey.button]) {
                KeyboardData data;
                data.key = cityKey.scancode;
                data.down = 1;
                _kb_simulate_key(&data);
                data.down = 0;
                _kb_simulate_key(&data);
            }
            gPrevKeyStates[cityKey.button] = pressed;
        }
    }

    // Pipboy: d-pad up/down parks the cursor on the current tab's list
    // buttons (quests, holodisks, rest options...) - the pipboy highlights
    // the entry under the cursor; A clicks it (see gamepadGetInput where A
    // is a click, not Enter, while the pipboy is open).
    bool pipboyNavActive = GameMode::isInGameMode(GameMode::kPipboy);
    static int sPipboySelection = 0;
    static bool sPipboyWasActive = false;
    if (!sPipboyWasActive && pipboyNavActive) {
        sPipboySelection = 0;
    }
    sPipboyWasActive = pipboyNavActive;

    if (pipboyNavActive) {
        static bool sPrevPipUp = false;
        static bool sPrevPipDown = false;

        bool pipUp = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_UP) != 0;
        bool pipDown = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_DPAD_DOWN) != 0;

        bool selectionMoved = false;
        int count = pipboyGetListButtonCount();
        if (count > 0) {
            if (pipUp && !sPrevPipUp) {
                sPipboySelection = (sPipboySelection + count - 1) % count;
                selectionMoved = true;
            } else if (pipDown && !sPrevPipDown) {
                sPipboySelection = (sPipboySelection + 1) % count;
                selectionMoved = true;
            }
        }

        if (selectionMoved) {
            int centerX;
            int centerY;
            if (pipboyGetListButtonCenter(sPipboySelection, &centerX, &centerY)) {
                int mouseX;
                int mouseY;
                mouseGetPosition(&mouseX, &mouseY);
                _mouse_simulate_input(centerX - mouseX, centerY - mouseY, 0);
            }
        }

        sPrevPipUp = pipUp;
        sPrevPipDown = pipDown;

        // Consume the d-pad and A so no arrow keys or the pipboy-closing
        // Enter leak; A itself clicks via gamepadGetInput.
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_UP] = pipUp;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_DPAD_DOWN] = pipDown;
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
    }


    if (uiActive) {
        struct UiArrowBinding {
            int button;
            int scancode;
        };
        // In the loot, barter and inventory screens, and while dialog
        // options are on screen, the d-pad drives the engine navigation
        // commands instead - skip only the arrows here; the R1 unload below
        // must keep working in the loot screen.
        static const UiArrowBinding uiArrows[] = {
            { SDL_CONTROLLER_BUTTON_DPAD_UP, SDL_SCANCODE_UP },
            { SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_SCANCODE_DOWN },
            { SDL_CONTROLLER_BUTTON_DPAD_LEFT, SDL_SCANCODE_LEFT },
            { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_SCANCODE_RIGHT },
        };
        if (!inventoryLootIsOpen() && !inventoryBarterIsOpen() && !gameDialogOptionNavActive() && !GameMode::isInGameMode(GameMode::kInventory) && !GameMode::isInGameMode(GameMode::kWorldmap)) {
            for (const UiArrowBinding& arrow : uiArrows) {
                bool pressed = gamepadReadMappedButton(arrow.button);
                if (pressed && !gPrevKeyStates[arrow.button]) {
                    KeyboardData data;
                    data.key = arrow.scancode;
                    data.down = 1;
                    _kb_simulate_key(&data);
                    data.down = 0;
                    _kb_simulate_key(&data);
                }
                gPrevKeyStates[arrow.button] = pressed;
            }
        }

        // A confirms the highlighted entry (Enter) instead of clicking
        // wherever the cursor happens to rest - the classic gamepad flow:
        // d-pad selects, A confirms, B cancels. Position clicking stays
        // available through the trackpad click and R2.
        bool aPressed = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
        if (aPressed && !gPrevKeyStates[SDL_CONTROLLER_BUTTON_A]) {
            KeyboardData data;
            data.key = SDL_SCANCODE_RETURN;
            data.down = 1;
            _kb_simulate_key(&data);
            data.down = 0;
            _kb_simulate_key(&data);
        }
        gPrevKeyStates[SDL_CONTROLLER_BUTTON_A] = aPressed;
    }

    // Sync mapped buttons to keyboard state.
    for (const GamepadKeyBinding& binding : gKeyBindings) {
        if (skillControls && binding.button == SDL_CONTROLLER_BUTTON_B) continue;
        if (skillCycle && (binding.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT
            || binding.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) continue;
        if (corpseControls && binding.button == SDL_CONTROLLER_BUTTON_B) continue;
        if (targetControls && (binding.button == SDL_CONTROLLER_BUTTON_B
            || binding.button == SDL_CONTROLLER_BUTTON_DPAD_UP
            || binding.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT
            || binding.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) continue;
        // D-pad entries were consumed as arrow keys above while a UI screen
        // is open - skip their hotkey meaning there.
        if ((uiActive || groundLootModifier)
            && (binding.button == SDL_CONTROLLER_BUTTON_DPAD_UP
                || binding.button == SDL_CONTROLLER_BUTTON_DPAD_DOWN
                || binding.button == SDL_CONTROLLER_BUTTON_DPAD_LEFT
                || binding.button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) {
            continue;
        }

        bool pressed = gamepadReadMappedButton(binding.button);
        if (pressed != gPrevKeyStates[binding.button]) {
            if (binding.scancode == kActionCombatToggle) {
                // Toggle on the press edge only - injecting on release too
                // fired the action twice and combat switched on and straight
                // back off.
                if (pressed) {
                    KeyboardData data;
                    data.key = isInCombat() ? SDL_SCANCODE_RETURN : SDL_SCANCODE_A;
                    data.down = 1;
                    _kb_simulate_key(&data);
                    data.down = 0;
                    _kb_simulate_key(&data);
                }
            } else if (pressed) {
                // Send a complete tap instead of holding the key down: the
                // game's keyboard repeat re-fires held keys and toggles
                // (menus, screens) flash open and closed.
                KeyboardData data;
                data.key = binding.scancode;
                data.down = 1;
                _kb_simulate_key(&data);
                data.down = 0;
                _kb_simulate_key(&data);
            }
            gPrevKeyStates[binding.button] = pressed;
        }
    }

    gamepadLogUnmappedButtons();

}

void gamepadGetInput(int* deltaX, int* deltaY, int* buttons)
{
    *deltaX = 0;
    *deltaY = 0;
    *buttons = 0;

    if (gGameController == nullptr) {
        return;
    }

    unsigned int ticks = SDL_GetTicks();
    unsigned int elapsedTicks = ticks - gLastTicks;
    gLastTicks = ticks;

    // Ignore huge gaps (app was inactive, etc).
    if (elapsedTicks > 100) {
        elapsedTicks = 100;
    }

    if (animationSpeedMenuIsOpen()) return;

    float seconds = elapsedTicks / 1000.0f;

    short axisX = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_RIGHTX);
    short axisY = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_RIGHTY);

    float normalizedX = 0.0f;
    float normalizedY = 0.0f;

    float range = 32767.0f - kGamepadDeadzone;
    if (axisX > kGamepadDeadzone) {
        normalizedX = (axisX - kGamepadDeadzone) / range;
    } else if (axisX < -kGamepadDeadzone) {
        normalizedX = (axisX + kGamepadDeadzone) / range;
    }

    if (axisY > kGamepadDeadzone) {
        normalizedY = (axisY - kGamepadDeadzone) / range;
    } else if (axisY < -kGamepadDeadzone) {
        normalizedY = (axisY + kGamepadDeadzone) / range;
    }

    // Quadratic response for finer control at low deflection.
    int stickDx = static_cast<int>(normalizedX * std::fabs(normalizedX) * kGamepadMaxSpeed * seconds);
    int stickDy = static_cast<int>(normalizedY * std::fabs(normalizedY) * kGamepadMaxSpeed * seconds);

    bool stickActive = stickDx != 0 || stickDy != 0;

    // While the stick drives the cursor, edge scrolling is off so the cursor
    // can rest on screen borders without the map creeping. Holding the cursor
    // pinned at a border for a moment deliberately pans the map using the
    // game's own edge scrolling.
    static bool gWeDisabledScrolling = false;
    static unsigned int gEdgePinTicks = 0;
    int screenW = screenGetWidth();
    int screenH = screenGetHeight();
    bool pinnedAtBorder = stickActive
        && (gVirtualX <= 0 || gVirtualX >= screenW - 1 || gVirtualY <= 0 || gVirtualY >= screenH - 1);
    if (pinnedAtBorder) {
        gEdgePinTicks += elapsedTicks;
    } else {
        gEdgePinTicks = 0;
    }

    if (stickActive && gEdgePinTicks < 400) {
        if (gmouse_scrolling_is_enabled()) {
            _gmouse_disable_scrolling();
            gWeDisabledScrolling = true;
        }
    } else if (gWeDisabledScrolling) {
        if (!gmouse_scrolling_is_enabled()) {
            _gmouse_enable_scrolling();
        }
        gWeDisabledScrolling = false;
    }

    // R2 acts like A (action/attack), L2 acts like B (cancel/right click) -
    // the triggers duplicate the primary face buttons following the standard
    // gamepad convention. B itself is Escape (see key bindings). Inside UI
    // screens A is Enter (see gamepadProcessButtons) and must not also click
    // wherever the cursor rests.
    // In the pipboy A must click (the list buttons), not send Enter -
    // Enter closes the pipboy.
    bool aIsUiConfirm = (GameMode::isInGameMode(kUiGameModes) && !GameMode::isInGameMode(GameMode::kPipboy))
        || gamepadQuickMenuIsOpen() || gActiveUiContext != UiGamepadContext::None;
    bool skilldexActive = GameMode::isInGameMode(GameMode::kSkilldex);
    bool leftTrigger = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > kGamepadTriggerThreshold;
    bool rightTrigger = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > kGamepadTriggerThreshold;
    if (skilldexActive && leftTrigger) gSuppressLeftTriggerClick = true;
    if (skilldexActive && rightTrigger) gSuppressRightTriggerClick = true;
    if (!leftTrigger) gSuppressLeftTriggerClick = false;
    if (!rightTrigger) gSuppressRightTriggerClick = false;
    bool aHeld = SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A) != 0;
    if (!aHeld) {
        gSuppressLootFocusClick = false;
        gSuppressCombatTargetClick = false;
        gSuppressSkillHandClick = false;
    }
    bool lootModifier = !mainMenuIsActive() && !GameMode::isInGameMode(kUiGameModes)
        && SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_LEFTSHOULDER) != 0
        && !gSuppressSkillLootModifier;
    if ((aHeld && !aIsUiConfirm && !lootModifier && !gSuppressLootFocusClick
            && !gSuppressCombatTargetClick && !gSuppressSkillHandClick)
        || (rightTrigger && !skilldexActive && !gSuppressRightTriggerClick)) {
        *buttons |= MOUSE_STATE_LEFT_BUTTON_DOWN;
    }

    if (leftTrigger && !skilldexActive && !gSuppressLeftTriggerClick) {
        *buttons |= MOUSE_STATE_RIGHT_BUTTON_DOWN;
    }

    // Diagnostics: log raw click sources whenever the emulated button state
    // changes - a stuck trigger shows up here as a persistent bit with no
    // user press.
    static int sPrevLoggedButtons = 0;
    if (*buttons != sPrevLoggedButtons) {
        fprintf(stderr, "GAMEPADBTN %d (L2axis=%d R2axis=%d A=%d B=%d)\n",
            *buttons,
            SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERLEFT),
            SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_TRIGGERRIGHT),
            SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_A),
            SDL_GameControllerGetButton(gGameController, SDL_CONTROLLER_BUTTON_B));
        sPrevLoggedButtons = *buttons;
    }

    // Left stick pans the map using the game's own scrolling. The right stick
    // owns the cursor; this one is free otherwise. On the worldmap mapScroll
    // would shift the background buffer (the sliding-window glitch), so there
    // the stick drives the worldmap's native arrow-key scrolling instead.
    if (!mainMenuIsActive() && !GameMode::isInGameMode(GameMode::kHelp)) {
        static unsigned int gPanAccumMs = 0;
        short leftX = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_LEFTX);
        short leftY = SDL_GameControllerGetAxis(gGameController, SDL_CONTROLLER_AXIS_LEFTY);
        if (std::abs(leftX) > kGamepadDeadzone || std::abs(leftY) > kGamepadDeadzone) {
            gPanAccumMs += elapsedTicks;
            unsigned int stepMs = worldmapIsOpen() ? 120 : 50;
            if (gPanAccumMs >= stepMs) {
                gPanAccumMs = 0;
                if (worldmapIsOpen()) {
                    // Worldmap: stream arrow-key taps, the engine scrolls
                    // itself by one step per tap (wmInterfaceScroll).
                    auto tap = [](int scancode) {
                        KeyboardData data;
                        data.key = scancode;
                        data.down = 1;
                        _kb_simulate_key(&data);
                        data.down = 0;
                        _kb_simulate_key(&data);
                    };
                    if (leftY < -kGamepadDeadzone) {
                        tap(SDL_SCANCODE_UP);
                    } else if (leftY > kGamepadDeadzone) {
                        tap(SDL_SCANCODE_DOWN);
                    }
                    if (leftX < -kGamepadDeadzone) {
                        tap(SDL_SCANCODE_LEFT);
                    } else if (leftX > kGamepadDeadzone) {
                        tap(SDL_SCANCODE_RIGHT);
                    }
                } else {
                    int dx = 0;
                    int dy = 0;
                    if (leftX > kGamepadDeadzone) dx = 1;
                    else if (leftX < -kGamepadDeadzone) dx = -1;
                    if (leftY > kGamepadDeadzone) dy = 1;
                    else if (leftY < -kGamepadDeadzone) dy = -1;
                    mapScroll(dx, dy);
                }
            }
        } else {
            gPanAccumMs = 50; // pan starts immediately on a fresh deflection
        }
    }

    // Stick noise gate: a drifting stick just above the deadzone produces
    // 1-2px phantom deltas that kept the gamepad path active forever and
    // starved the physical mouse ("the trackpad died after reload"). While
    // dormant, stick movement only counts once it accumulates a few pixels
    // of real intent; any emulated click takes over immediately.
    static int sIdleAccumX = 0;
    static int sIdleAccumY = 0;
    if (!gStickWasActive && *buttons == 0) {
        sIdleAccumX += stickDx;
        sIdleAccumY += stickDy;
        if (std::abs(sIdleAccumX) < kStickIntentPixels && std::abs(sIdleAccumY) < kStickIntentPixels) {
            stickDx = 0;
            stickDy = 0;
            stickActive = false;
        } else {
            stickDx = sIdleAccumX;
            stickDy = sIdleAccumY;
            sIdleAccumX = 0;
            sIdleAccumY = 0;
            stickActive = true;
        }
    } else {
        sIdleAccumX = 0;
        sIdleAccumY = 0;
    }

    if (!stickActive && !gStickWasActive && *buttons == 0) {
        // Fully idle - let the physical mouse work, keep our state dormant.
        gStickWasActive = false;
        return;
    }

    // Sync the virtual cursor with the real one when it was moved externally.
    int mouseX;
    int mouseY;
    mouseGetPosition(&mouseX, &mouseY);
    if (gVirtualX == -1 || std::abs(mouseX - gLastEmittedX) > kResyncThreshold || std::abs(mouseY - gLastEmittedY) > kResyncThreshold) {
        gVirtualX = mouseX;
        gVirtualY = mouseY;
        gLastEmittedX = mouseX;
        gLastEmittedY = mouseY;
    }

    // Integrate stick movement into the virtual cursor.
    if (stickActive) {
        gVirtualX += stickDx;
        gVirtualY += stickDy;

        int screenX = screenGetWidth();
        int screenY = screenGetHeight();
        if (gVirtualX < 0) gVirtualX = 0;
        if (gVirtualY < 0) gVirtualY = 0;
        if (gVirtualX > screenX - 1) gVirtualX = screenX - 1;
        if (gVirtualY > screenY - 1) gVirtualY = screenY - 1;
    }

    // Phase 2: snap to hex centers in move mode (toggleable with L4). Snapping
    // every frame while the stick is deflected feels jumpy - the cursor moves
    // freely instead and snaps once when the stick is released. Final
    // positions are kept 1px away from the screen border so a parked cursor
    // never lands inside the game's edge-scroll zone (the dpad "micro-scroll").
    // Never snap on the worldmap or in any modal UI (menus, inventory,
    // dialogs, load/save): tile conversion belongs to the local map only and
    // felt like the cursor being glued to a grid.
    int emitX;
    int emitY;
    bool freeEmit = false;
    if (gameMouseGetMode() == GAME_MOUSE_MODE_MOVE && gHexSnapEnabled
        && !worldmapIsOpen()
        && !GameMode::isInGameMode(kUiGameModes)) {
        if (stickActive) {
            freeEmit = true;
        } else if (gStickWasActive) {
            emitX = gVirtualX;
            emitY = gVirtualY;
            gamepadSnapToHex(&emitX, &emitY);
            if (emitX < 1) emitX = 1;
            if (emitY < 1) emitY = 1;
            if (emitX > screenW - 2) emitX = screenW - 2;
            if (emitY > screenH - 2) emitY = screenH - 2;
            gVirtualX = emitX;
            gVirtualY = emitY;
        } else {
            emitX = gLastEmittedX;
            emitY = gLastEmittedY;
        }
    } else {
        if (stickActive) {
            freeEmit = true;
        } else {
            emitX = gVirtualX;
            emitY = gVirtualY;
            if (emitX < 1) emitX = 1;
            if (emitY < 1) emitY = 1;
            if (emitX > screenW - 2) emitX = screenW - 2;
            if (emitY > screenH - 2) emitY = screenH - 2;
            gVirtualX = emitX;
            gVirtualY = emitY;
        }
    }

    if (freeEmit) {
        emitX = gVirtualX;
        emitY = gVirtualY;
    }

    *deltaX = emitX - gLastEmittedX;
    *deltaY = emitY - gLastEmittedY;
    gLastEmittedX = emitX;
    gLastEmittedY = emitY;

    gStickWasActive = stickActive;
}

} // namespace fallout
