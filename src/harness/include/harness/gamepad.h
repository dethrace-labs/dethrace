#ifndef HARNESS_GAMEPAD_H
#define HARNESS_GAMEPAD_H

#include "brender.h"

/* Harness-owned names mirror SDL3, without exposing SDL types or values. */
typedef enum tHarness_gamepad_axis {
    eHarness_gamepad_axis_LEFTX,
    eHarness_gamepad_axis_LEFTY,
    eHarness_gamepad_axis_RIGHTX,
    eHarness_gamepad_axis_RIGHTY,
    eHarness_gamepad_axis_LEFT_TRIGGER,
    eHarness_gamepad_axis_RIGHT_TRIGGER,
    eHarness_gamepad_axis_count
} tHarness_gamepad_axis;

typedef enum tHarness_gamepad_button {
    eHarness_gamepad_button_SOUTH,
    eHarness_gamepad_button_EAST,
    eHarness_gamepad_button_WEST,
    eHarness_gamepad_button_NORTH,
    eHarness_gamepad_button_BACK,
    eHarness_gamepad_button_GUIDE,
    eHarness_gamepad_button_START,
    eHarness_gamepad_button_LEFT_STICK,
    eHarness_gamepad_button_RIGHT_STICK,
    eHarness_gamepad_button_LEFT_SHOULDER,
    eHarness_gamepad_button_RIGHT_SHOULDER,
    eHarness_gamepad_button_DPAD_UP,
    eHarness_gamepad_button_DPAD_DOWN,
    eHarness_gamepad_button_DPAD_LEFT,
    eHarness_gamepad_button_DPAD_RIGHT,
    eHarness_gamepad_button_count
} tHarness_gamepad_button;

typedef struct tHarness_gamepad_state {
    int connected;
    /* Sticks: -32768..32767, +X right, +Y down. Triggers: 0..32767. */
    br_int_16 axes[eHarness_gamepad_axis_count];
    br_uint_32 buttons; /* One bit per harness button enum. */
} tHarness_gamepad_state;

void Harness_Gamepad_ResetMappings(void);
/* Returns zero for an invalid key/value, leaving the previous mapping intact. */
int Harness_Gamepad_Configure(const char* name, const char* value);
/* Samples once and maps one physical gamepad to two legacy joysticks. */
void Harness_ReadJoysticks(void);
/* Read the cached sample. Indices are zero-based: joystick 0/1, axis 0=X/1=Y,
 * button 0..3. Axes are 0..65535 (centre 32768), or -1 if unavailable.
 * Buttons return 0 or 1. Invalid indices return -1 for axes, 0 for buttons. */
int Harness_GetJoystickAxis(int joystick, int axis);
int Harness_GetJoystickButton(int joystick, int button);
/* SDL1 and unsupported backends report a fully cleared snapshot. */
void Harness_GetGamepadState_NoOp(tHarness_gamepad_state* state);

#endif
