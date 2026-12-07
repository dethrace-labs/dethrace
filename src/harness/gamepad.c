#include "harness/gamepad.h"
#include "harness/hooks.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static const char* const axis_names[] = {
    "LEFTX", "LEFTY", "RIGHTX", "RIGHTY", "LEFT_TRIGGER", "RIGHT_TRIGGER"
};
static const char* const button_names[] = {
    "SOUTH", "EAST", "WEST", "NORTH", "BACK", "GUIDE", "START",
    "LEFT_STICK", "RIGHT_STICK", "LEFT_SHOULDER", "RIGHT_SHOULDER",
    "DPAD_UP", "DPAD_DOWN", "DPAD_LEFT", "DPAD_RIGHT"
};
static const char* const mapping_names[] = {
    "Joy1X", "Joy1Y", "Joy2X", "Joy2Y",
    "Joy1Button1", "Joy1Button2", "Joy1Button3", "Joy1Button4",
    "Joy2Button1", "Joy2Button2", "Joy2Button3", "Joy2Button4"
};
/* Button sources follow the axes in this harness-private source namespace. */
static const int default_sources[] = {
    eHarness_gamepad_axis_LEFTX, eHarness_gamepad_axis_RIGHT_TRIGGER,
    eHarness_gamepad_axis_RIGHTX, eHarness_gamepad_axis_LEFT_TRIGGER,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_SOUTH,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_EAST,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_WEST,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_NORTH,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_LEFT_SHOULDER,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_RIGHT_SHOULDER,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_LEFT_STICK,
    eHarness_gamepad_axis_count + eHarness_gamepad_button_RIGHT_STICK
};
static int sources[12];
static float thresholds[12];
static int mappings_initialized;

typedef struct tHarness_joystick_state {
    /* 0..65535, centre 32768; -1 means disconnected or unmapped. */
    br_int_32 x;
    br_int_32 y;
    br_uint_32 buttons; /* Bits 0..3 represent buttons 1..4. */
} tHarness_joystick_state;

static tHarness_joystick_state joystick_states[2] = {
    { -1, -1, 0 },
    { -1, -1, 0 }
};

void Harness_Gamepad_ResetMappings(void) {
    int i;
    memcpy(sources, default_sources, sizeof(sources));
    for (i = 0; i < 12; i++) {
        thresholds[i] = 0.5f;
    }
    mappings_initialized = 1;
}

int Harness_Gamepad_Configure(const char* name, const char* value) {
    int target, source, i;
    char token[64];
    const char* end;
    char* number_end;
    size_t length;
    float threshold = 0.5f;

    if (!mappings_initialized) {
        Harness_Gamepad_ResetMappings();
    }
    for (target = 0; target < 12; target++) {
        if (strcmp(name, mapping_names[target]) == 0) {
            break;
        }
    }
    if (target == 12) {
        return 0;
    }
    while (isspace((unsigned char)*value)) {
        value++;
    }
    end = value;
    while (*end && !isspace((unsigned char)*end) && *end != '>') {
        end++;
    }
    length = end - value;
    if (length == 0 || length >= sizeof(token)) {
        return 0;
    }
    memcpy(token, value, length);
    token[length] = '\0';
    source = -2;
    if (strcmp(token, "NONE") == 0) {
        source = -1;
    }
    for (i = 0; i < eHarness_gamepad_axis_count; i++) {
        if (strcmp(token, axis_names[i]) == 0) {
            source = i;
        }
    }
    if (target >= 4) {
        for (i = 0; i < eHarness_gamepad_button_count; i++) {
            if (strcmp(token, button_names[i]) == 0) {
                source = eHarness_gamepad_axis_count + i;
            }
        }
        /* Only one-sided triggers can serve as button sources. */
        if (source >= 0 && source < eHarness_gamepad_axis_LEFT_TRIGGER) {
            return 0;
        }
    }
    if (source == -2) {
        return 0;
    }
    while (isspace((unsigned char)*end)) {
        end++;
    }
    if (*end == '>') {
        if (target < 4 || source < eHarness_gamepad_axis_LEFT_TRIGGER
            || source >= eHarness_gamepad_axis_count) {
            return 0;
        }
        threshold = strtod(end + 1, &number_end);
        if (number_end == end + 1 || !(threshold >= 0.0f && threshold < 1.0f)) {
            return 0;
        }
        end = number_end;
        while (isspace((unsigned char)*end)) {
            end++;
        }
    }
    if (*end) {
        return 0;
    }
    sources[target] = source;
    thresholds[target] = threshold;
    return 1;
}

void Harness_GetGamepadState_NoOp(tHarness_gamepad_state* state) {
    memset(state, 0, sizeof(*state));
}

void Harness_ReadJoysticks(void) {
    tHarness_joystick_state* states = joystick_states;
    tHarness_gamepad_state physical;
    br_int_32 axes[4];
    int i, source, pressed;

    if (!mappings_initialized) {
        Harness_Gamepad_ResetMappings();
    }
    Harness_GetGamepadState_NoOp(&physical);
    if (gHarness_platform.GetGamepadState != NULL) {
        gHarness_platform.GetGamepadState(&physical);
    }
    memset(states, 0, 2 * sizeof(*states));
    for (i = 0; i < 4; i++) {
        source = sources[i];
        axes[i] = physical.connected && source >= 0 ? (br_int_32)physical.axes[source] + 32768 : -1;
    }
    states[0].x = axes[0];
    states[0].y = axes[1];
    states[1].x = axes[2];
    states[1].y = axes[3];
    if (!physical.connected) {
        return;
    }
    for (i = 4; i < 12; i++) {
        source = sources[i];
        if (source < 0) {
            continue;
        }
        if (source < eHarness_gamepad_axis_count) {
            pressed = physical.axes[source] > thresholds[i] * 32767.0f;
        } else {
            pressed = (physical.buttons & (1u << (source - eHarness_gamepad_axis_count))) != 0;
        }
        if (pressed) {
            states[(i - 4) / 4].buttons |= 1u << ((i - 4) % 4);
        }
    }
}

int Harness_GetJoystickAxis(int joystick, int axis) {
    if (joystick < 0 || joystick >= 2 || axis < 0 || axis >= 2) {
        return -1;
    }
    return axis == 0 ? joystick_states[joystick].x : joystick_states[joystick].y;
}

int Harness_GetJoystickButton(int joystick, int button) {
    if (joystick < 0 || joystick >= 2 || button < 0 || button >= 4) {
        return 0;
    }
    return (joystick_states[joystick].buttons & (1u << button)) != 0;
}
