// Gamepad support, added by dethrace (the original game only reads keyboard and joystick).
//
// The first gamepad the platform layer reports is mapped onto the game's key functions
// (gKey_mapping, so remapped keys keep working) and onto the analog car controls the original game
// fed from a joystick. Which gamepad input does what is set in [Gamepad] of dethrace.ini
// (harness_game_config.gamepad_config, defaults in harness.c).
//
// In menus the d-pad and the left stick act as arrow keys, plus MenuConfirm (Enter) and MenuBack
// (Escape). During the race the actions of [Gamepad] apply; Pratcam switches the pratcam.
// Rumble: light when running over a pedestrian, strong when crashing into another car.

#include "constants.h"
#include "globvars.h"
#include "globvrkm.h"
#include "harness/config.h"
#include "harness/hooks.h"
#include "harness/trace.h"
#include "input.h"
#include "pd/sys.h"
#include <math.h>

#define GAMEPAD_STICK_PRESS 0.6f
#define GAMEPAD_TRIGGER_PRESS 0.5f
#define GAMEPAD_TRIGGER_THRESHOLD 0.05f
#define GAMEPAD_MAX_KEYS 32
#define GAMEPAD_STEER_SMOOTH_TIME 0.15f
#define GAMEPAD_STEER_SPEED_SMOOTH_TIME 0.003f
#define GAMEPAD_STEER_RELEASE_SMOOTH_TIME 0.08f
#define GAMEPAD_STEER_RELEASE_SPEED_SMOOTH_TIME 0.0015f
#define GAMEPAD_STEER_SPEED_CURVE 80.f
#define GAMEPAD_STEER_SPEED_MAX 120.f
#define GAMEPAD_STEER_MIN_OUTPUT 0.01f
#define GAMEPAD_CAMERA_STICK_THRESHOLD 0.25f
#define GAMEPAD_CAMERA_STICK_RELEASE 0.15f
#define GAMEPAD_CAMERA_AXIS_DEADZONE 0.15f
#define GAMEPAD_CAMERA_SPEED_MULTIPLIER 2.5f

static tHarness_gamepad_state gGamepad;
static int gGamepad_debug = -1;
static tHarness_gamepad_state gGamepad_previous;
static float gGamepad_steer;
static int gGamepad_steer_active;
static int gGamepad_orbit_direction;
static int gGamepad_orbit_active;

static int GamepadActionHeld(const tHarness_gamepad_state* pState, tHarness_gamepad_action pAction);
static void GamepadPressKey(int* pKeys, int pMark, int pKey);
// Keys set from the gamepad during the last poll, released again once the gamepad lets go of them
static int gGamepad_keys[GAMEPAD_MAX_KEYS];
static int gGamepad_key_count;

// Race actions that hold a key function while the input is held (index into gKey_mapping)
static const struct {
    tHarness_gamepad_action action;
    int function;
} gGamepad_key_actions[] = {
    { eGamepad_action_accelerate, 48 },
    { eGamepad_action_handbrake, 53 },
    { eGamepad_action_gear_down, 55 },
    { eGamepad_action_horn, 58 },
    { eGamepad_action_recovery, KEYMAP_RECOVERY },
    { eGamepad_action_repair, KEYMAP_REPAIR },
    { eGamepad_action_cockpit, KEYMAP_COCKPIT },
    { eGamepad_action_map, KEYMAP_MAP },
    { eGamepad_action_menu, KEYMAP_ESCAPE },
};

static void GamepadLookKeys(int* pKeys, int pMark) {
    int direction;
    float threshold;

    if (gMap_mode) {
        return;
    }
    if (gProgram_state.cockpit_on) {
        if (GamepadActionHeld(&gGamepad, eGamepad_action_look_left)) {
            GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_LOOK_LEFT]);
        }
        if (GamepadActionHeld(&gGamepad, eGamepad_action_look_forward)) {
            GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_LOOK_FORWARD]);
        }
        if (GamepadActionHeld(&gGamepad, eGamepad_action_look_right)) {
            GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_LOOK_RIGHT]);
        }
        gGamepad_orbit_direction = 0;
        gGamepad_orbit_active = 0;
        return;
    }

    // Chase camera: swing with the move-left/right actions (inverted so right stick right
    // swings the view right); holding both recentres it behind the car.
    threshold = gGamepad_orbit_direction == 0 ? GAMEPAD_CAMERA_STICK_THRESHOLD : GAMEPAD_CAMERA_STICK_RELEASE;
    if (gGamepad.right_x < -threshold) {
        direction = -1;
    } else if (gGamepad.right_x > threshold) {
        direction = 1;
    } else {
        direction = 0;
    }
    if (direction < 0) {
        GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_MOVE_RIGHT]);
        gGamepad_orbit_active = 1;
    } else if (direction > 0) {
        GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_MOVE_LEFT]);
        gGamepad_orbit_active = 1;
    } else if (gGamepad_orbit_active) {
        if (gCamera_yaw == 0) {
            gGamepad_orbit_active = 0;
        } else {
            GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_MOVE_LEFT]);
            GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_MOVE_RIGHT]);
        }
    }
    gGamepad_orbit_direction = direction;
}

static int GamepadInputHeld(const tHarness_gamepad_state* pState, int pInput) {
    switch (pInput) {
    case eGamepad_input_none:
        return 0;
    case eGamepad_input_left_stick_left:
        return pState->left_x < -GAMEPAD_STICK_PRESS;
    case eGamepad_input_left_stick_right:
        return pState->left_x > GAMEPAD_STICK_PRESS;
    case eGamepad_input_left_stick_up:
        return pState->left_y < -GAMEPAD_STICK_PRESS;
    case eGamepad_input_left_stick_down:
        return pState->left_y > GAMEPAD_STICK_PRESS;
    case eGamepad_input_right_stick_left:
        return pState->right_x < -GAMEPAD_STICK_PRESS;
    case eGamepad_input_right_stick_right:
        return pState->right_x > GAMEPAD_STICK_PRESS;
    case eGamepad_input_right_stick_up:
        return pState->right_y < -GAMEPAD_STICK_PRESS;
    case eGamepad_input_right_stick_down:
        return pState->right_y > GAMEPAD_STICK_PRESS;
    case eGamepad_input_left_trigger:
        return pState->left_trigger > GAMEPAD_TRIGGER_PRESS;
    case eGamepad_input_right_trigger:
        return pState->right_trigger > GAMEPAD_TRIGGER_PRESS;
    default:
        return (pState->buttons >> pInput) & 1;
    }
}

static int GamepadActionHeld(const tHarness_gamepad_state* pState, tHarness_gamepad_action pAction) {
    const int* binding = harness_game_config.gamepad_config.bindings[pAction];
    int i;

    for (i = 0; i < HARNESS_GAMEPAD_BINDINGS; i++) {
        if (GamepadInputHeld(pState, binding[i])) {
            return 1;
        }
    }
    return 0;
}

static void GamepadPressKey(int* pKeys, int pMark, int pKey) {
    if (pKey < 0 || pKey >= 123 || gGamepad_key_count >= GAMEPAD_MAX_KEYS) {
        return;
    }
    pKeys[pKey] = pMark;
    gKeys_pressed = pKey + (gKeys_pressed << 8) + 1;
    gGamepad_keys[gGamepad_key_count++] = pKey;
}

static void GamepadRaceKeys(int* pKeys, int pMark) {
    size_t i;

    for (i = 0; i < COUNT_OF(gGamepad_key_actions); i++) {
        if (GamepadActionHeld(&gGamepad, gGamepad_key_actions[i].action)) {
            GamepadPressKey(pKeys, pMark, gKey_mapping[gGamepad_key_actions[i].function]);
        }
    }
    if (GamepadActionHeld(&gGamepad, eGamepad_action_pratcam)) {
        GamepadPressKey(pKeys, pMark, gKey_mapping[KEYMAP_PRATCAM]);
    }
    GamepadLookKeys(pKeys, pMark);
}

static void GamepadMenuKeys(int* pKeys, int pMark) {
    if (GamepadInputHeld(&gGamepad, eGamepad_button_dpad_up) || GamepadInputHeld(&gGamepad, eGamepad_input_left_stick_up)) {
        GamepadPressKey(pKeys, pMark, KEY_UP);
    } else if (GamepadInputHeld(&gGamepad, eGamepad_button_dpad_down) || GamepadInputHeld(&gGamepad, eGamepad_input_left_stick_down)) {
        GamepadPressKey(pKeys, pMark, KEY_DOWN);
    }
    if (GamepadInputHeld(&gGamepad, eGamepad_button_dpad_left) || GamepadInputHeld(&gGamepad, eGamepad_input_left_stick_left)) {
        GamepadPressKey(pKeys, pMark, KEY_LEFT);
    } else if (GamepadInputHeld(&gGamepad, eGamepad_button_dpad_right) || GamepadInputHeld(&gGamepad, eGamepad_input_left_stick_right)) {
        GamepadPressKey(pKeys, pMark, KEY_RIGHT);
    }
    if (GamepadActionHeld(&gGamepad, eGamepad_action_menu_confirm)) {
        GamepadPressKey(pKeys, pMark, KEY_RETURN);
    }
    if (GamepadActionHeld(&gGamepad, eGamepad_action_menu_back)) {
        GamepadPressKey(pKeys, pMark, KEY_ESCAPE);
    }
}

void PDGamepadSetKeyArray(int* pKeys, int pMark) {
    int previous_keys[GAMEPAD_MAX_KEYS];
    int previous_count;
    int i;

    if (!harness_game_config.gamepad || gHarness_platform.GetGamepadState == NULL) {
        return;
    }
    gGamepad_previous = gGamepad;
    gHarness_platform.GetGamepadState(&gGamepad);

    previous_count = gGamepad_key_count;
    memcpy(previous_keys, gGamepad_keys, sizeof(previous_keys));
    gGamepad_key_count = 0;
    if (gGamepad.connected) {
        // The menu opened with Escape during a race keeps racing set; gInterface_within_race_mode
        // tells it apart
        if (gProgram_state.racing && !gInterface_within_race_mode) {
            GamepadRaceKeys(pKeys, pMark);
        } else {
            GamepadMenuKeys(pKeys, pMark);
        }
    }
    // DETHRACE_GAMEPAD_DEBUG=1: log every change of the buttons and the keys they set
    if (gGamepad_debug < 0) {
        gGamepad_debug = getenv("DETHRACE_GAMEPAD_DEBUG") != NULL;
    }
    if (gGamepad_debug && gGamepad.buttons != gGamepad_previous.buttons) {
        LOG_INFO("gamepad: connected %d racing %d menu %d buttons 0x%x keys %d (%d %d %d)", gGamepad.connected, gProgram_state.racing,
            gInterface_within_race_mode, gGamepad.buttons, gGamepad_key_count, gGamepad_key_count > 0 ? gGamepad_keys[0] : -1,
            gGamepad_key_count > 1 ? gGamepad_keys[1] : -1, gGamepad_key_count > 2 ? gGamepad_keys[2] : -1);
    }
    // Release keys the gamepad no longer holds, unless the keyboard holds them (marked this poll)
    for (i = 0; i < previous_count; i++) {
        if (pKeys[previous_keys[i]] != pMark) {
            pKeys[previous_keys[i]] = 0;
        }
    }
}

static float GamepadAxis(tHarness_gamepad_axis pAxis) {
    switch (pAxis) {
    case eGamepad_axis_left_x:
        return gGamepad.left_x;
    case eGamepad_axis_right_x:
        return gGamepad.right_x;
    case eGamepad_axis_left_trigger:
        return gGamepad.left_trigger;
    case eGamepad_axis_right_trigger:
        return gGamepad.right_trigger;
    default:
        return 0.f;
    }
}

float PDGamepadCameraSpeedScale(void) {
    float x;

    if (!harness_game_config.gamepad || gHarness_platform.GetGamepadState == NULL) {
        return 1.f;
    }
    gHarness_platform.GetGamepadState(&gGamepad);
    if (!gGamepad.connected || !gProgram_state.racing || gMap_mode || gProgram_state.cockpit_on) {
        return 1.f;
    }
    x = fabsf(gGamepad.right_x);
    if (x <= GAMEPAD_CAMERA_AXIS_DEADZONE) {
        return 1.f;
    }
    x = (x - GAMEPAD_CAMERA_AXIS_DEADZONE) / (1.f - GAMEPAD_CAMERA_AXIS_DEADZONE);
    if (x > 1.f) {
        x = 1.f;
    }
    return 1.f + (GAMEPAD_CAMERA_SPEED_MULTIPLIER - 1.f) * x;
}

// Analog steering and pedals, applied over the keyboard's car controls unless the keyboard steers
// or pedals itself. Values as the original joystick code produced them (car.c, ControlCar*).
void PDGamepadSetCarControls(tJoystick* pJoystick, tCar_controls* pKeys, tU32 pTime_difference, float pSpeed) {
    const tHarness_gamepad_config* config = &harness_game_config.gamepad_config;
    float steer;
    float target;
    float steer_gamma;
    float smooth_time;
    float dt;
    float alpha;
    float throttle;
    float brake;

    if (!harness_game_config.gamepad || !gGamepad.connected) {
        gGamepad_steer = 0.f;
        gGamepad_steer_active = 0;
        return;
    }
    if (config->steer != eGamepad_axis_none && !pKeys->left && !pKeys->right) {
        if (pSpeed < 0.f) {
            pSpeed = 0.f;
        } else if (pSpeed > GAMEPAD_STEER_SPEED_MAX) {
            pSpeed = GAMEPAD_STEER_SPEED_MAX;
        }
        steer_gamma = 1.f + pSpeed / GAMEPAD_STEER_SPEED_CURVE;
        steer = GamepadAxis(config->steer);
        target = 0.f;
        if (fabsf(steer) >= config->deadzone) {
            steer = (steer - (steer > 0.f ? config->deadzone : -config->deadzone)) / (1.f - config->deadzone);
            if (steer > 1.f) {
                steer = 1.f;
            } else if (steer < -1.f) {
                steer = -1.f;
            }
            target = powf(fabsf(steer), steer_gamma);
            if (steer < 0.f) {
                target = -target;
            }
        }
        dt = pTime_difference * 0.001f;
        if (dt > 0.25f) {
            dt = 0.25f;
        }
        if (target == 0.f
            || (gGamepad_steer != 0.f && target * gGamepad_steer <= 0.f)
            || fabsf(target) < fabsf(gGamepad_steer)) {
            smooth_time = GAMEPAD_STEER_RELEASE_SMOOTH_TIME + pSpeed * GAMEPAD_STEER_RELEASE_SPEED_SMOOTH_TIME;
        } else {
            smooth_time = GAMEPAD_STEER_SMOOTH_TIME + pSpeed * GAMEPAD_STEER_SPEED_SMOOTH_TIME;
        }
        alpha = dt > 0.f ? 1.f - expf(-dt / smooth_time) : 0.f;
        gGamepad_steer += (target - gGamepad_steer) * alpha;
        if (target == 0.f && fabsf(gGamepad_steer) < GAMEPAD_STEER_MIN_OUTPUT) {
            gGamepad_steer = 0.f;
        }
        if (gGamepad_steer < -GAMEPAD_STEER_MIN_OUTPUT) {
            pJoystick->left = (tS32)(-gGamepad_steer * 65535.f);
            pJoystick->right = -1;
            gGamepad_steer_active = 1;
        } else if (gGamepad_steer > GAMEPAD_STEER_MIN_OUTPUT) {
            pJoystick->left = -1;
            pJoystick->right = (tS32)(gGamepad_steer * 65535.f);
            gGamepad_steer_active = 1;
        } else if (gGamepad_steer_active) {
            // stick returned to the centre: straighten the wheels once
            pJoystick->left = -1;
            pJoystick->right = 0;
            gGamepad_steer_active = 0;
        }
    } else {
        // keyboard / d-pad steering takes priority
        gGamepad_steer = 0.f;
        gGamepad_steer_active = 0;
    }
    throttle = GamepadAxis(config->throttle);
    if (!pKeys->acc && throttle > GAMEPAD_TRIGGER_THRESHOLD) {
        pJoystick->acc = (tS32)(throttle * 65535.f);
    }
    brake = GamepadAxis(config->brake);
    if (!pKeys->dec && brake > GAMEPAD_TRIGGER_THRESHOLD) {
        pJoystick->dec = (tS32)(brake * 65536.f);
    }
}

// Rumble for collisions, scaled by [Gamepad] RumblePedestrian / RumbleCar
void PDGamepadRumble(tGamepad_rumble pKind, float pStrength) {
    const tHarness_gamepad_config* config = &harness_game_config.gamepad_config;
    float scale;

    if (!harness_game_config.gamepad || !config->rumble || !gGamepad.connected || gHarness_platform.RumbleGamepad == NULL) {
        return;
    }
    if (pKind == eGamepad_rumble_pedestrian) {
        scale = config->rumble_pedestrian;
        gHarness_platform.RumbleGamepad(0.4f * scale, scale, 120);
    } else {
        scale = config->rumble_car * MIN(1.f, pStrength);
        gHarness_platform.RumbleGamepad(scale, 0.7f * scale, 300);
    }
}
