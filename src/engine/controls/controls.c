#include "controls.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>

#include "../platform/platform.h"

/*
 * Environment (set by the launch script, all optional):
 *   NFH_BUTTONS=positional   (default) PSP layout by position:
 *                              Cross=bottom, Circle=right, Square=left, Triangle=top
 *   NFH_BUTTONS=swapped      confirm/cancel on the other buttons (Cross=right, Circle=bottom,
 *                              Square=top, Triangle=left) - for handhelds whose firmware reports
 *                              the Nintendo-labelled A/B/X/Y swapped.
 *   NFH_INPUT_DEBUG=1        log every SDL button/axis change to stderr (-> log.txt).
 * Built in: hold Select+Start for ~1 second to quit (fallback if gptokeyb is not running).
 */

#define STICK_DEADZONE   4096   /* of 32767: ignore drift on cheap handheld sticks */
#define TRIGGER_THRESH   8192   /* analog L2/R2 count as pressed above this */
#define QUIT_COMBO_FRAMES 60

typedef struct {
    int sdl_button;             /* SDL_GameControllerButton */
    unsigned int psp;
} ButtonMap;

/* Buttons identical in both layouts. L1/R1 and L2/R2 both drive the PSP shoulders. */
static const ButtonMap COMMON_MAP[] = {
    { SDL_CONTROLLER_BUTTON_DPAD_UP,       PSP_CTRL_UP },
    { SDL_CONTROLLER_BUTTON_DPAD_DOWN,     PSP_CTRL_DOWN },
    { SDL_CONTROLLER_BUTTON_DPAD_LEFT,     PSP_CTRL_LEFT },
    { SDL_CONTROLLER_BUTTON_DPAD_RIGHT,    PSP_CTRL_RIGHT },
    { SDL_CONTROLLER_BUTTON_LEFTSHOULDER,  PSP_CTRL_LTRIGGER },
    { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PSP_CTRL_RTRIGGER },
    { SDL_CONTROLLER_BUTTON_START,         PSP_CTRL_START },
    { SDL_CONTROLLER_BUTTON_BACK,          PSP_CTRL_SELECT },
    { SDL_CONTROLLER_BUTTON_GUIDE,         PSP_CTRL_HOME },
};

static const ButtonMap FACE_POSITIONAL[] = {
    { SDL_CONTROLLER_BUTTON_A, PSP_CTRL_CROSS },      /* A = bottom */
    { SDL_CONTROLLER_BUTTON_B, PSP_CTRL_CIRCLE },     /* B = right  */
    { SDL_CONTROLLER_BUTTON_X, PSP_CTRL_SQUARE },     /* X = left   */
    { SDL_CONTROLLER_BUTTON_Y, PSP_CTRL_TRIANGLE },   /* Y = top    */
};

static const ButtonMap FACE_SWAPPED[] = {
    { SDL_CONTROLLER_BUTTON_B, PSP_CTRL_CROSS },
    { SDL_CONTROLLER_BUTTON_A, PSP_CTRL_CIRCLE },
    { SDL_CONTROLLER_BUTTON_Y, PSP_CTRL_SQUARE },
    { SDL_CONTROLLER_BUTTON_X, PSP_CTRL_TRIANGLE },
};

/* Keyboard fallback so the port can be tested on a PC. */
static const struct { int scancode; unsigned int psp; } KEY_MAP[] = {
    { SDL_SCANCODE_UP,     PSP_CTRL_UP },
    { SDL_SCANCODE_DOWN,   PSP_CTRL_DOWN },
    { SDL_SCANCODE_LEFT,   PSP_CTRL_LEFT },
    { SDL_SCANCODE_RIGHT,  PSP_CTRL_RIGHT },
    { SDL_SCANCODE_Z,      PSP_CTRL_CROSS },
    { SDL_SCANCODE_X,      PSP_CTRL_CIRCLE },
    { SDL_SCANCODE_A,      PSP_CTRL_SQUARE },
    { SDL_SCANCODE_S,      PSP_CTRL_TRIANGLE },
    { SDL_SCANCODE_Q,      PSP_CTRL_LTRIGGER },
    { SDL_SCANCODE_W,      PSP_CTRL_RTRIGGER },
    { SDL_SCANCODE_RETURN, PSP_CTRL_START },
    { SDL_SCANCODE_RSHIFT, PSP_CTRL_SELECT },
};

static struct {
    SDL_GameController* ctrl;
    const ButtonMap* face;
    unsigned int pressed, held, released;
    int stick_x, stick_y;
    int quit_frames;
    bool debug;
    unsigned int dbg_buttons;       /* last logged raw state, for change detection */
} pad;

static void open_first_controller(void) {
    if (pad.ctrl)
        return;
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (SDL_IsGameController(i)) {
            pad.ctrl = SDL_GameControllerOpen(i);
            if (pad.ctrl) {
                fprintf(stderr, "controls: using '%s'\n", SDL_GameControllerName(pad.ctrl));
                return;
            }
        }
    }
    if (SDL_NumJoysticks() > 0)
        fprintf(stderr, "controls: %d joystick(s) found but none has an SDL GameController "
                        "mapping (check SDL_GAMECONTROLLERCONFIG); keyboard only\n", SDL_NumJoysticks());
}

void controls_init(void) {
    memset(&pad, 0, sizeof(pad));
    const char* layout = getenv("NFH_BUTTONS");
    pad.face = (layout && !strcmp(layout, "swapped")) ? FACE_SWAPPED : FACE_POSITIONAL;
    const char* dbg = getenv("NFH_INPUT_DEBUG");
    pad.debug = dbg && *dbg && *dbg != '0';
    fprintf(stderr, "controls: face buttons = %s\n", pad.face == FACE_SWAPPED ? "swapped" : "positional");

    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS);
    open_first_controller();
}

static int axis_to_nub(int16_t v) {
    if (v > -STICK_DEADZONE && v < STICK_DEADZONE)
        return 0;
    return v >> 8;                          /* -128..127, like the PSP nub */
}

static unsigned int read_buttons(void) {
    unsigned int cur = 0;
    if (!pad.ctrl)
        return 0;

    for (size_t i = 0; i < sizeof(COMMON_MAP) / sizeof(COMMON_MAP[0]); i++)
        if (SDL_GameControllerGetButton(pad.ctrl, (SDL_GameControllerButton)COMMON_MAP[i].sdl_button))
            cur |= COMMON_MAP[i].psp;
    for (int i = 0; i < 4; i++)
        if (SDL_GameControllerGetButton(pad.ctrl, (SDL_GameControllerButton)pad.face[i].sdl_button))
            cur |= pad.face[i].psp;

    /* L2/R2: analog axes on most mappings; they act as the PSP L/R as well. */
    if (SDL_GameControllerGetAxis(pad.ctrl, SDL_CONTROLLER_AXIS_TRIGGERLEFT)  > TRIGGER_THRESH) cur |= PSP_CTRL_LTRIGGER;
    if (SDL_GameControllerGetAxis(pad.ctrl, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > TRIGGER_THRESH) cur |= PSP_CTRL_RTRIGGER;
    return cur;
}

static void debug_log(unsigned int cur) {
    if (!pad.debug || !pad.ctrl)
        return;
    /* log raw SDL buttons so the user can see which physical key is which */
    unsigned int raw = 0;
    for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX && b < 31; b++)
        if (SDL_GameControllerGetButton(pad.ctrl, (SDL_GameControllerButton)b))
            raw |= 1u << b;
    if (raw != pad.dbg_buttons) {
        for (int b = 0; b < SDL_CONTROLLER_BUTTON_MAX && b < 31; b++) {
            unsigned int bit = 1u << b;
            if ((raw ^ pad.dbg_buttons) & bit)
                fprintf(stderr, "input: SDL button '%s' %s  (game mask now 0x%05x)\n",
                        SDL_GameControllerGetStringForButton((SDL_GameControllerButton)b),
                        (raw & bit) ? "down" : "up  ", cur);
        }
        pad.dbg_buttons = raw;
    }
}

void controls_read(void) {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
            case SDL_QUIT:
                platform_exit();
                break;
            case SDL_CONTROLLERDEVICEADDED:
                open_first_controller();
                break;
            case SDL_CONTROLLERDEVICEREMOVED:
                if (pad.ctrl && e.cdevice.which == SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pad.ctrl))) {
                    SDL_GameControllerClose(pad.ctrl);
                    pad.ctrl = NULL;
                    open_first_controller();
                }
                break;
            default:
                break;
        }
    }

    unsigned int cur = read_buttons();
    pad.stick_x = pad.stick_y = 0;
    if (pad.ctrl) {
        pad.stick_x = axis_to_nub(SDL_GameControllerGetAxis(pad.ctrl, SDL_CONTROLLER_AXIS_LEFTX));
        pad.stick_y = axis_to_nub(SDL_GameControllerGetAxis(pad.ctrl, SDL_CONTROLLER_AXIS_LEFTY));
    }

    const Uint8* keys = SDL_GetKeyboardState(NULL);
    for (size_t i = 0; i < sizeof(KEY_MAP) / sizeof(KEY_MAP[0]); i++)
        if (keys[KEY_MAP[i].scancode])
            cur |= KEY_MAP[i].psp;

    debug_log(cur);

    /* Fallback quit: hold Select+Start. */
    if ((cur & (PSP_CTRL_SELECT | PSP_CTRL_START)) == (PSP_CTRL_SELECT | PSP_CTRL_START)) {
        if (++pad.quit_frames >= QUIT_COMBO_FRAMES)
            platform_exit();
    } else {
        pad.quit_frames = 0;
    }

    /* Edge detection: "pressed"/"released" are true for exactly one frame. */
    pad.pressed  = cur & ~pad.held;
    pad.released = pad.held & ~cur;
    pad.held     = cur;
}

bool controls_pressed(const unsigned int button)  { return (pad.pressed  & button) == button; }
bool controls_held(const unsigned int button)     { return (pad.held     & button) == button; }
bool controls_released(const unsigned int button) { return (pad.released & button) == button; }
int  controls_AnalogX(void) { return pad.stick_x; }
int  controls_AnalogY(void) { return pad.stick_y; }
