#include "input.h"

#include "brender.h"
#include "errors.h"
#include "globvars.h"
#include "grafdata.h"
#include "graphics.h"
#include "harness/hooks.h"
#include "harness/trace.h"
#include "pd/sys.h"
#include "utility.h"
#include <stdlib.h>

// GLOBAL: CARM95 0x00514c70
int gEdge_trigger_mode;

// GLOBAL: CARM95 0x00514c74
tU32 gLast_poll_keys;

// GLOBAL: CARM95 0x00514c78
int gInsert_mode;

// GLOBAL: CARM95 0x00514c80
int gGo_ahead_keys[3] = { 51, 52, 106 }; // enter, return, space

// GLOBAL: CARM95 0x005507c0
tJoy_array gJoy_array;

// GLOBAL: CARM95 0x0053a250
tKey_array gKey_array;

// GLOBAL: CARM95 0x0053a248
int gKey_poll_counter;

// GLOBAL: CARM95 0x0053a1f8
tRolling_letter* gRolling_letters;

// GLOBAL: CARM95 0x0053a440
int gCurrent_cursor;

// GLOBAL: CARM95 0x0053a4c0
int gCurrent_position;

// GLOBAL: CARM95 0x0053a200
int gLetter_x_coords[15];

// GLOBAL: CARM95 0x0053a240
int gVisible_length;

// GLOBAL: CARM95 0x0053a1b8
int gLetter_y_coords[15];

int gThe_key;

// GLOBAL: CARM95 0x0053a444
tU32 gLast_key_down_time;

// GLOBAL: CARM95 0x0053a1f4
int gThe_length;

// GLOBAL: CARM95 0x0053a448
tU32 gLast_roll;

// GLOBAL: CARM95 0x0053a244
int gLast_key_down;

// GLOBAL: CARM95 0x005507e0
int gKey_mapping[67];

// GLOBAL: CARM95 0x0053a450
char gCurrent_typing[110];

#define NBR_ROLLING_LETTERS 500

// IDA: void __usercall SetJoystickArrays(int *pKeys@<EAX>, int pMark@<EDX>)
// FUNCTION: CARM95 0x00471750
void SetJoystickArrays(int* pKeys, int pMark) {
    int i;
    tS32 joyX;
    tS32 joyY;
    // GLOBAL: CARM95 0x53a1b4
    static tS32 old_joy1X;
    // GLOBAL: CARM95 0x53a43c
    static tS32 old_joy1Y;
    // GLOBAL: CARM95 0x53a1b0
    static tS32 old_joy2X;
    // GLOBAL: CARM95 0x53a23c
    static tS32 old_joy2Y;

    for (i = 107; i < 123; ++i) {
        pKeys[i] = 0;
    }
    PDReadJoySticks();
    for (i = 0; i < COUNT_OF(gJoy_array); i++) {
        gJoy_array[i] = -1;
    }
    for (i = kJoyKeys_Joy1Button1; i <= kJoyKeys_Joy2Button4; i++) {
        pKeys[i] = 0;
    }
    if (gJoy1X_enabled || gJoy1Y_enabled) {
        if (PDGetJoy1Button1()) {
            pKeys[kJoyKeys_Joy1Button1] = pMark;
        }
        if (PDGetJoy1Button2()) {
            pKeys[kJoyKeys_Joy1Button2] = pMark;
        }
        if (PDGetJoy1Button3()) {
            pKeys[kJoyKeys_Joy1Button3] = pMark;
        }
        if (PDGetJoy1Button4()) {
            pKeys[kJoyKeys_Joy1Button4] = pMark;
        }
    }
    if (gJoy2X_enabled || gJoy2Y_enabled) {
        if (PDGetJoy2Button1()) {
            pKeys[kJoyKeys_Joy2Button1] = pMark;
        }
        if (PDGetJoy2Button2()) {
            pKeys[kJoyKeys_Joy2Button2] = pMark;
        }
        if (PDGetJoy2Button3()) {
            pKeys[kJoyKeys_Joy2Button3] = pMark;
        }
        if (PDGetJoy2Button4()) {
            pKeys[kJoyKeys_Joy2Button4] = pMark;
        }
    }
    if (gJoy1X_enabled) {
        joyX = PDGetJoy1X();
        if (joyX != -1) {
            if (joyX >= 0x8000) {
                if (joyX > 49152 && old_joy1X <= 49152) {
                    pKeys[kJoyKeys_Joy1Right] = pMark;
                }
                gJoy_array[kJoyArray_Joy1Right] = 2 * joyX - 0x10000;
            } else {
                if (joyX < 0x4000 && old_joy1X >= 0x4000) {
                    pKeys[kJoyKeys_Joy1Left] = pMark;
                }
                gJoy_array[kJoyArray_Joy1Left] = 2 * (0x8000 - joyX);
            }
        }
        old_joy1X = joyX;
    }
    if (gJoy1Y_enabled) {
        joyY = PDGetJoy1Y();
        if (joyY != -1) {
            if (joyY >= 0x8000) {
                if (joyY > 49152 && old_joy1Y <= 49152) {
                    pKeys[kJoyKeys_Joy1Down] = pMark;
                }
                gJoy_array[kJoyArray_Joy1Down] = 2 * joyY - 0x10000;
            } else {
                if (joyY < 0x4000 && old_joy1Y >= 0x4000) {
                    pKeys[kJoyKeys_Joy1Up] = pMark;
                }
                gJoy_array[kJoyArray_Joy1Up] = 2 * (0x8000 - joyY);
            }
        }
        old_joy1Y = joyY;
    }
    if (gJoy2X_enabled) {
        joyX = PDGetJoy2X();
        if (joyX != -1) {
            if (joyX >= 0x8000) {
                if (joyX > 49152 && old_joy2X <= 49152) {
                    pKeys[kJoyKeys_Joy2Right] = pMark;
                }
                gJoy_array[kJoyArray_Joy2Right] = 2 * joyX - 0x10000;
            } else {
                if (joyX < 0x4000 && old_joy2X >= 0x4000) {
                    pKeys[kJoyKeys_Joy2Left] = pMark;
                }
                gJoy_array[kJoyArray_Joy2Left] = 2 * (0x8000 - joyX);
            }
        }
        old_joy2X = joyX;
    }
    if (gJoy2Y_enabled) {
        joyY = PDGetJoy2Y();
        if (joyY != -1) {
            if (joyY >= 0x8000) {
                if (gJoystick_deadzone + 0x8000 < joyY) {
                    if (joyY > 49152 && old_joy2Y <= 49152) {
                        pKeys[kJoyKeys_Joy2Down] = pMark;
                    }
                    gJoy_array[kJoyArray_Joy2Down] = 2 * joyY - 0x10000;
                }
            } else {
                if (joyY < 0x4000 && old_joy2Y >= 0x4000) {
                    pKeys[kJoyKeys_Joy2Up] = pMark;
                }
                gJoy_array[kJoyArray_Joy2Up] = 2 * (0x8000 - joyY);
            }
        }
        old_joy2Y = joyY;
    }
}

// IDA: void __cdecl PollKeys()
// FUNCTION: CARM95 0x00471bbf
void PollKeys(void) {
    int i;

    gKey_poll_counter++;
    PDSetKeyArray(gKey_array, gKey_poll_counter);
    SetJoystickArrays(gKey_array, gKey_poll_counter);
    gLast_poll_keys = PDGetTotalTime();
}

// IDA: void __cdecl CyclePollKeys()
// FUNCTION: CARM95 0x00471c03
void CyclePollKeys(void) {
    int i;

    for (i = 0; i < COUNT_OF(gKey_array); i++) {
        if (gKey_array[i] > gKey_poll_counter) {
            gKey_array[i] = 0;
            if (i > 115) {
                gJoy_array[i - 115] = -1; // yes this is a little weird I know...
            }
        }
    }
    gKey_poll_counter = 0;
}

// IDA: void __cdecl ResetPollKeys()
// FUNCTION: CARM95 0x00471c75
void ResetPollKeys(void) {
    int i;
    for (i = 0; i < COUNT_OF(gKey_array); i++) {
        gKey_array[i] = 0;
    }
    for (i = 0; i < COUNT_OF(gJoy_array); i++) {
        gJoy_array[i] = -1;
    }
}

// IDA: void __cdecl CheckKeysForMouldiness()
// FUNCTION: CARM95 0x00471cdb
void CheckKeysForMouldiness(void) {

    if (PDGetTotalTime() - gLast_poll_keys > 500) {
        ResetPollKeys();
        CyclePollKeys();
        PollKeys();
    }
}

// IDA: int __cdecl EitherMouseButtonDown()
// FUNCTION: CARM95 0x00471d0b
int EitherMouseButtonDown(void) {
    int but_1;
    int but_2;

    PDMouseButtons(&but_1, &but_2);
    return but_1 || but_2;
}

// IDA: tKey_down_result __usercall PDKeyDown2@<EAX>(int pKey_index@<EAX>)
// FUNCTION: CARM95 0x00471d4e
tKey_down_result PDKeyDown2(int pKey_index) {
    tU32 the_time;

    CheckKeysForMouldiness();
    if (!gEdge_trigger_mode) {
        return gKey_array[pKey_index];
    }
    the_time = PDGetTotalTime();
    if (gKey_array[pKey_index]) {
        if (gLast_key_down == pKey_index) {
            if (the_time - gLast_key_down_time < 300) {
                return tKey_down_still;
            } else {
                gLast_key_down_time = the_time;
                return tKey_down_repeat;
            }
        } else {
            gLast_key_down_time = the_time;
            gLast_key_down = pKey_index;
            return tKey_down_yes;
        }
    }
    if (gLast_key_down == pKey_index) {
        gLast_key_down_time = 0;
        gLast_key_down = -1;
    }
    return tKey_down_no;
}

// IDA: int __usercall PDKeyDown@<EAX>(int pKey_index@<EAX>)
// FUNCTION: CARM95 0x00471e2d
int PDKeyDown(int pKey_index) {
    tKey_down_result result;

    result = PDKeyDown2(pKey_index);
    if (!gEdge_trigger_mode || pKey_index <= 10) {
        return result != tKey_down_no;
    }
    return result == tKey_down_yes || result == tKey_down_repeat;
}

// IDA: int __usercall PDKeyDown3@<EAX>(int pKey_index@<EAX>)
int PDKeyDown3(int pKey_index) {
    int last_key_down_time;
    int last_key_down;
    tKey_down_result result;

    last_key_down = gLast_key_down;
    last_key_down_time = gLast_key_down_time;
    result = PDKeyDown2(pKey_index);
    gLast_key_down_time = last_key_down_time;
    gLast_key_down = last_key_down;
    return result == tKey_down_yes || result == tKey_down_repeat;
}

// IDA: int __cdecl PDAnyKeyDown()
// FUNCTION: CARM95 0x00471f08
int PDAnyKeyDown(void) {
    int i;
    tKey_down_result result;

    CheckKeysForMouldiness();
    for (i = COUNT_OF(gKey_array) - 1; i >= 0; --i) {
        if (gKey_array[i]) {
            if (!gEdge_trigger_mode) {
                return i;
            }
            result = PDKeyDown2(i);
            switch (result) {
            case tKey_down_no:
            case tKey_down_still:
                return -1;
            case tKey_down_yes:
            case tKey_down_repeat:
                return i;
            }
        }
    }
    if (gEdge_trigger_mode) {
        gLast_key_down_time = 0;
        gLast_key_down = -1;
    }
    return -1;
}

// IDA: int __cdecl AnyKeyDown()
// FUNCTION: CARM95 0x00471fe4
int AnyKeyDown(void) {
    int the_key;

    the_key = PDAnyKeyDown();
    return (the_key != -1 && the_key != 4) || EitherMouseButtonDown();
}

// IDA: tU32* __cdecl KevKeyService()
// FUNCTION: CARM95 0x0047202c
tU32* KevKeyService(void) {
    // GLOBAL: CARM95 0x514c8c
    static tU32 sum = 0;
    // GLOBAL: CARM95 0x514c90
    static tU32 code = 0;
    // GLOBAL: CARM95 0x514c94
    static tU32 code2 = 0;
    // GLOBAL: CARM95 0x514c98
    static int last_key = -1;
    // GLOBAL: CARM95 0x514c9c
    static int last_single_key = -1;
    // GLOBAL: CARM95 0x53a1fc
    static tU32 last_time = 0;
    // GLOBAL: CARM95 0x00514CA0
    static tU32 return_val[2];
    tU32 keys;

    keys = gKeys_pressed;
    return_val[0] = 0;
    return_val[1] = 0;

    if (keys >= 0x6b) {
        if (keys <= 0x6b00 && ((keys & 0xff) == last_single_key || keys >> 8 == last_single_key)) {
            if ((keys & 0xff) == last_single_key) {
                keys >>= 8;
            } else if (keys >> 8 == last_single_key) {
                keys &= 0xff;
            } else {
                sum = 0;
                code = 0;
                return return_val;
            }
        } else {
            sum = 0;
            code = 0;
            return return_val;
        }
    } else {
        last_single_key = keys;
    }

    if (last_key != keys + 0 && keys > 0) {
        sum += keys;
        code += keys << 11;
        code = (code << 4) + (code >> 17);
        code2 = (code2 >> 29) + keys * keys + (code2 << 3);
        last_time = PDGetTotalTime();
    } else if (PDGetTotalTime() > last_time + 1000) {
        return_val[0] = (code >> 11) + (sum << 21);
        return_val[1] = code2;
        code = 0;
        code2 = 0;
        sum = 0;
    }
    last_key = keys;
    return return_val;
}

// IDA: int __usercall OldKeyIsDown@<EAX>(int pKey_index@<EAX>)
int OldKeyIsDown(int pKey_index) {
    int i;

    switch (pKey_index) {
    case -2:
        return 1;
    case -1:
        for (i = 0; i < COUNT_OF(gGo_ahead_keys); i++) {
            if (PDKeyDown(gGo_ahead_keys[i]) != 0) {
                return 1;
            }
        }
        return 0;
    default:
        return PDKeyDown(gKey_mapping[pKey_index]);
    }
}

// IDA: int __usercall KeyIsDown@<EAX>(int pKey_index@<EAX>)
// FUNCTION: CARM95 0x00472293
int KeyIsDown(int pKey_index) {
    int i;

    CheckKeysForMouldiness();
    if (pKey_index == -2) {
        return 1;
    } else if (pKey_index == -1) {
        for (i = 0; i < BR_ASIZE(gGo_ahead_keys); i++) {
            if (gKey_array[gGo_ahead_keys[i]]) {
                return 1;
            }
        }
        return 0;
    } else {
        return gKey_array[gKey_mapping[pKey_index]];
    }
}

// IDA: void __cdecl WaitForNoKeys()
// FUNCTION: CARM95 0x0047232b
void WaitForNoKeys(void) {

    do {
        CheckQuit();
    } while (AnyKeyDown() || EitherMouseButtonDown());
    CheckQuit();
}

// IDA: void __cdecl WaitForAKey()
// FUNCTION: CARM95 0x0047235a
void WaitForAKey(void) {
    do {
        CheckQuit();
    } while (!AnyKeyDown() && !EitherMouseButtonDown());
    CheckQuit();
    WaitForNoKeys();
}

// IDA: int __usercall CmdKeyDown@<EAX>(int pFKey_ID@<EAX>, int pCmd_key_ID@<EDX>)
// FUNCTION: CARM95 0x0047238e
int CmdKeyDown(int pFKey_ID, int pCmd_key_ID) {
    return KeyIsDown(pFKey_ID) || (KeyIsDown(KEYMAP_CONTROL_ANY) && KeyIsDown(pCmd_key_ID));
}

// IDA: void __usercall GetMousePosition(int *pX_coord@<EAX>, int *pY_coord@<EDX>)
// FUNCTION: CARM95 0x004723e4
void GetMousePosition(int* pX_coord, int* pY_coord) {
    int x_left_margin;
    int x_right_margin;
    int y_top_margin;
    int y_bottom_margin;

    x_left_margin = 0;
    x_right_margin = 0;
    y_top_margin = 0;
    y_bottom_margin = 0;
    PDGetMousePosition(pX_coord, pY_coord);
    if (*pX_coord < x_left_margin) {
        *pX_coord = x_left_margin;
    } else if (gGraf_specs[gGraf_spec_index].total_width - x_right_margin < *pX_coord) {
        *pX_coord = gGraf_specs[gGraf_spec_index].total_width - x_right_margin;
    }
    if (y_top_margin > *pY_coord) {
        *pY_coord = 0;
    } else if (gGraf_specs[gGraf_spec_index].total_height - y_bottom_margin < *pY_coord) {
        *pY_coord = gGraf_specs[gGraf_spec_index].total_height - y_bottom_margin;
    }
}

// IDA: void __cdecl InitRollingLetters()
// FUNCTION: CARM95 0x004724d1
void InitRollingLetters(void) {
    int i;

    gLast_roll = 0;
    gCurrent_cursor = -1;
    gRolling_letters = BrMemAllocate(NBR_ROLLING_LETTERS * sizeof(tRolling_letter), kMem_rolling_letters);
    for (i = 0; i < NBR_ROLLING_LETTERS; i++) {
        gRolling_letters[i].number_of_letters = -1;
    }
}

// IDA: void __cdecl EndRollingLetters()
// FUNCTION: CARM95 0x00472543
void EndRollingLetters(void) {

    BrMemFree(gRolling_letters);
}

// IDA: int __usercall AddRollingLetter@<EAX>(char pChar@<EAX>, int pX@<EDX>, int pY@<EBX>, tRolling_type rolling_type@<ECX>)
// FUNCTION: CARM95 0x0047255c
int AddRollingLetter(char pChar, int pX, int pY, tRolling_type rolling_type) {
    tRolling_letter* let;
    int i;
    int number_of_letters;

    let = &gRolling_letters[0];

    for (i = 0; i < NBR_ROLLING_LETTERS; i++, let++) {
        if (let->number_of_letters < 0) {
            let->rolling_type = rolling_type;
            let->x_coord = pX;
            let->y_coord = pY;

            if (rolling_type == eRT_looping_random) {
                let->number_of_letters = 9;
            } else if (rolling_type == eRT_looping_single) {
                let->number_of_letters = 2;
            } else {
                let->number_of_letters = IRandomBetween(3, 9);
            }

            let->current_offset = gCurrent_graf_data->save_slot_letter_height * let->number_of_letters;
            for (i = let->number_of_letters - 1; ((tU32)(rolling_type - eRT_looping_random) < 1 ? -1 : 0) < i; i--) {
                if (rolling_type != eRT_numeric) {
                    let->letters[i] = IRandomBetween('A', 'Z' + 1);
                } else if (rolling_type != eRT_looping_single) {
                    let->letters[i] = pChar;
                } else {
                    let->letters[i] = IRandomBetween('0', '9' + 1);
                }
            }
            if (rolling_type != eRT_looping_random) {
                let->letters[0] = pChar;
            }
            return i;
        }
    }
    return -1;
}

// IDA: void __usercall AddRollingString(char *pStr@<EAX>, int pX@<EDX>, int pY@<EBX>, tRolling_type rolling_type@<ECX>)
// FUNCTION: CARM95 0x004726c3
void AddRollingString(char* pStr, int pX, int pY, tRolling_type rolling_type) {
    int i;

    for (i = 0; i < strlen(pStr); i++) {
        AddRollingLetter(pStr[i], pX + gCurrent_graf_data->rolling_letter_x_pitch * i, pY, rolling_type);
    }
}

// IDA: void __usercall AddRollingNumber(tU32 pNumber@<EAX>, int pWidth@<EDX>, int pX@<EBX>, int pY@<ECX>)
// FUNCTION: CARM95 0x00472729
void AddRollingNumber(tU32 pNumber, int pWidth, int pX, int pY) {
    char the_string[32];

    sprintf(the_string, VARLZEROINT, pWidth, pNumber);
    AddRollingString(the_string, pX, pY, eRT_numeric);
}

// IDA: void __cdecl RollLettersIn()
// FUNCTION: CARM95 0x00472766
void RollLettersIn(void) {
    tU32 new_time;
    tU32 period;
    tRolling_letter* let;
    int i;
    int j;
    int k;
    int offset;
    int which_letter;
    int font_width;
    int letter_offset;
    int font_height;
    int the_row_bytes;
    tU8* char_ptr;
    tU8* saved_char_ptr;
    tU8* source_ptr;
    tU8 the_byte;

    let = gRolling_letters;
    new_time = PDGetTotalTime();
    if (gLast_roll) {
        period = new_time - gLast_roll;
    } else {
        period = 0;
    }
    font_width = gFonts[FONT_TYPEABLE].width;
    font_height = gFonts[FONT_TYPEABLE].height;
    the_row_bytes = gFonts[FONT_TYPEABLE].images->row_bytes;

    for (i = 0; i < NBR_ROLLING_LETTERS; i++, let++) {
        if (let->number_of_letters >= 0) {
            char_ptr = (tU8*)gBack_screen->pixels + let->y_coord * gBack_screen->row_bytes + let->x_coord;
            if (let->current_offset != 0.0f) {
                let->current_offset -= period * 0.18;
                if (let->current_offset <= 0.0f) {
                    if (let->rolling_type != eRT_looping_random && let->rolling_type != eRT_looping_single) {
                        let->current_offset = 0.0f;
                    } else {
                        let->current_offset = let->current_offset + (float)(gCurrent_graf_data->save_slot_letter_height * let->number_of_letters);
                    }
                }
            }
            for (j = 0; j < gCurrent_graf_data->save_slot_height; j++) {
                saved_char_ptr = char_ptr;
                offset = gCurrent_graf_data->save_slot_table[j] + let->current_offset;
                which_letter = offset / gCurrent_graf_data->save_slot_letter_height;
                letter_offset = offset % gCurrent_graf_data->save_slot_letter_height - (gCurrent_graf_data->save_slot_letter_height - font_height) / 2;
                if (which_letter < let->number_of_letters && which_letter >= 0 && letter_offset >= 0 && letter_offset < font_height) {

                    // LOG_DEBUG("chars %d, %d, %d, %d", let->letters[0], let->letters[1], let->letters[2], let->letters[3]);
                    source_ptr = (tU8*)gFonts[FONT_TYPEABLE].images->pixels + (font_height * (let->letters[which_letter] - ' ') + letter_offset) * the_row_bytes;
                    for (k = 0; k < font_width; k++) {
                        the_byte = *source_ptr;
                        source_ptr++;
                        if (the_byte) {
                            *char_ptr = the_byte;
                        }
                        char_ptr++;
                    }
                }
                char_ptr = saved_char_ptr + gBack_screen->row_bytes;
            }
        }
    }
    gLast_roll = new_time;
}

// IDA: int __usercall ChangeCharTo@<EAX>(int pSlot_index@<EAX>, int pChar_index@<EDX>, char pNew_char@<EBX>)
// FUNCTION: CARM95 0x00472be8
int ChangeCharTo(int pSlot_index, int pChar_index, char pNew_char) {
    int x_coord;
    int y_coord;
    int i;
    int j;
    tRolling_letter* let;
    tRolling_type new_type;

    if (pChar_index < gVisible_length && pChar_index >= 0) {
        y_coord = gLetter_y_coords[pSlot_index];
        x_coord = gCurrent_graf_data->rolling_letter_x_pitch * pChar_index + gLetter_x_coords[pSlot_index];

        if (pNew_char == ROLLING_LETTER_LOOP_RANDOM) {
            new_type = eRT_looping_random;
        } else if (pNew_char >= '0' && pNew_char <= '9') {
            new_type = eRT_numeric;
        } else {
            new_type = eRT_alpha;
        }

        for (let = gRolling_letters, j = 0; j < NBR_ROLLING_LETTERS; j++, let++) {
            if (let->number_of_letters >= 0 && x_coord == let->x_coord && y_coord == let->y_coord) {
                if (pNew_char != ROLLING_LETTER_LOOP_RANDOM) {
#ifdef DETHRACE_FIX_BUGS
                    /* Internationalization - the (tU8) cast makes sure extended ASCII is positive. */
                    let->letters[0] = (tU8)pNew_char;
#else
                    let->letters[0] = pNew_char;
#endif
                }
                if (pNew_char == ' ') {
                    let->letters[0] = pNew_char;
                }
                let->current_offset = gCurrent_graf_data->save_slot_letter_height * let->number_of_letters;
                let->rolling_type = new_type;
                return j;
            }
        }
        return AddRollingLetter(pNew_char, x_coord, y_coord, new_type);
    }
    return -1;
}

// IDA: void __usercall ChangeTextTo(int pXcoord@<EAX>, int pYcoord@<EDX>, char *pNew_str@<EBX>, char *pOld_str@<ECX>)
// FUNCTION: CARM95 0x004729df
void ChangeTextTo(int pXcoord, int pYcoord, char* pNew_str, char* pOld_str) {
    int x_coord;
    int i;
    int len;
    int len2;
    int j;
    tRolling_letter* let;
    tRolling_type new_type;
    char new_char;

    len = strlen(pOld_str);
    len2 = strlen(pNew_str);
#if defined(DETHRACE_FIX_BUGS)
    new_type = eRT_looping_random;
#endif

    for (i = 0; i < len; i++) {
        x_coord = gCurrent_graf_data->rolling_letter_x_pitch * i + pXcoord;
        if (len2 <= i) {
            new_char = ' ';
        } else {
            new_char = pNew_str[i];
        }
        if (new_char == ROLLING_LETTER_LOOP_RANDOM) {
            new_type = eRT_looping_random;
        } else if (new_char >= '0' && new_char <= '9') {
            new_type = eRT_numeric;
        } else {
            new_type = eRT_alpha;
        }
        for (let = gRolling_letters, j = 0; j < NBR_ROLLING_LETTERS; j++, let++) {
            if (let->number_of_letters >= 0 && let->x_coord == x_coord && let->y_coord == pYcoord) {
                if (new_char != ROLLING_LETTER_LOOP_RANDOM) {
                    let->letters[0] = new_char;
                }
                if (new_char == ' ') {
                    let->letters[0] = new_char;
                }
                let->current_offset = let->number_of_letters * gCurrent_graf_data->save_slot_letter_height;
                let->rolling_type = new_type;
            }
        }
    }
    for (i = len; i < len2; i++) {
        AddRollingLetter(pNew_str[i], gCurrent_graf_data->rolling_letter_x_pitch * i + pXcoord, pYcoord, new_type);
    }
}

// IDA: void __usercall SetRollingCursor(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x00472ea8
void SetRollingCursor(int pSlot_index) {

    gCurrent_cursor = ChangeCharTo(pSlot_index, gCurrent_position, ROLLING_LETTER_LOOP_RANDOM);
}

// IDA: void __usercall BlankSlot(int pIndex@<EAX>, int pName_length@<EDX>, int pVisible_length@<EBX>)
// FUNCTION: CARM95 0x00472ba0
void BlankSlot(int pIndex, int pName_length, int pVisible_length) {
    int i;

    gVisible_length = pVisible_length;
    for (i = 0; i < pName_length; i++) {
        ChangeCharTo(pIndex, i, ' ');
    }
}

// IDA: void __usercall DoRLBackspace(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x00472fb9
void DoRLBackspace(int pSlot_index) {
    int i;
    int new_len;

    if (gCurrent_position != 0) {
        if (strlen(gCurrent_typing) == gCurrent_position) {
            ChangeCharTo(pSlot_index, strlen(gCurrent_typing), ' ');
        } else {
            ChangeCharTo(pSlot_index, strlen(gCurrent_typing) - 1, ' ');
        }
        new_len = strlen(gCurrent_typing) - 1;
        for (i = gCurrent_position - 1; i < new_len; i++) {
            gCurrent_typing[i] = gCurrent_typing[i + 1];
            ChangeCharTo(pSlot_index, i, gCurrent_typing[i]);
        }
        gCurrent_typing[new_len] = 0;
        gCurrent_position = gCurrent_position - 1;
        SetRollingCursor(pSlot_index);
    }
}

// IDA: void __usercall DoRLDelete(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x004730be
void DoRLDelete(int pSlot_index) {
    int i;
    int new_len;

    if (gCurrent_position < strlen(gCurrent_typing) - 1) {
        ChangeCharTo(pSlot_index, strlen(gCurrent_typing) - 1, ' ');
        new_len = strlen(gCurrent_typing) - 1;
        for (i = gCurrent_position; new_len > i; i++) {
            gCurrent_typing[i] = gCurrent_typing[i + 1];
            ChangeCharTo(pSlot_index, i, gCurrent_typing[i]);
        }
        gCurrent_typing[new_len] = '\0';
        SetRollingCursor(pSlot_index);
    }
}

// IDA: void __usercall DoRLInsert(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x00473189
void DoRLInsert(int pSlot_index) {

    gInsert_mode = !gInsert_mode;
}

// IDA: void __usercall DoRLCursorLeft(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x004731ba
void DoRLCursorLeft(int pSlot_index) {
    if (gCurrent_position != 0) {
        if (strlen(gCurrent_typing) == gCurrent_position) {
            ChangeCharTo(pSlot_index, strlen(gCurrent_typing), ' ');
        } else {
            ChangeCharTo(pSlot_index, gCurrent_position, gCurrent_typing[gCurrent_position]);
        }

        gCurrent_position--;
        SetRollingCursor(pSlot_index);
    }
}

// IDA: void __usercall DoRLCursorRight(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x00473248
void DoRLCursorRight(int pSlot_index) {

    if (gCurrent_position < strlen(gCurrent_typing)) {
        ChangeCharTo(pSlot_index, gCurrent_position, gCurrent_typing[gCurrent_position]);
        gCurrent_position++;
        SetRollingCursor(pSlot_index);
    }
}

// IDA: void __usercall DoRLTypeLetter(int pChar@<EAX>, int pSlot_index@<EDX>)
// FUNCTION: CARM95 0x004732a2
void DoRLTypeLetter(int pChar, int pSlot_index) {
    int i;
    int new_len;

    // v2 = pSlot_index;
    if (pChar < 32) {
        return;
    }
    if (gInsert_mode) {
        new_len = strlen(gCurrent_typing) + 1;
        if (new_len > 100) {
            new_len = 100;
            DoErrorInterface(kMiscString_FIXED_THAT_YOU_TWISTED_BASTARD);
        }
        for (i = new_len - 1; i > gCurrent_position; i--) {
            gCurrent_typing[i] = gCurrent_typing[i - 1];
            ChangeCharTo(pSlot_index, i, gCurrent_typing[i]);
        }
    } else if (strlen(gCurrent_typing) == gCurrent_position) {
        new_len = strlen(gCurrent_typing) + 1;
    } else {
        new_len = strlen(gCurrent_typing);
    }
    if (new_len > 100) {
        new_len = 100;
        DoErrorInterface(kMiscString_FIXED_THAT_YOU_TWISTED_BASTARD);
    }

    gCurrent_typing[new_len] = 0;
    if (new_len - 1 < gCurrent_position) {
        gCurrent_position = new_len - 1;
    }
    gCurrent_typing[gCurrent_position] = pChar;
    ChangeCharTo(pSlot_index, gCurrent_position, pChar);
    gCurrent_position++;
    SetRollingCursor(pSlot_index);
}

// IDA: void __usercall StopTyping(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x00472d51
void StopTyping(int pSlot_index) {
    int i;

    for (i = 0; i < gThe_length; i++) {
        ChangeCharTo(pSlot_index, i, i < strlen(gCurrent_typing) ? gCurrent_typing[i] : ' ');
    }
}

// IDA: void __usercall RevertTyping(int pSlot_index@<EAX>, char *pRevert_str@<EDX>)
// FUNCTION: CARM95 0x00472dca
void RevertTyping(int pSlot_index, char* pRevert_str) {
    int i;

    for (i = 0; i < gThe_length; i++) {
        ChangeCharTo(pSlot_index, i, i >= strlen(pRevert_str) ? ' ' : pRevert_str[i]);
    }
}

// IDA: void __usercall StartTyping(int pSlot_index@<EAX>, char *pText@<EDX>, int pVisible_length@<EBX>)
// FUNCTION: CARM95 0x00472e42
void StartTyping(int pSlot_index, char* pText, int pVisible_length) {

    gThe_length = pVisible_length;
    strcpy(gCurrent_typing, pText);
    gCurrent_position = strlen(gCurrent_typing);
    gVisible_length = pVisible_length;
    SetRollingCursor(pSlot_index);
}

// IDA: void __usercall TypeKey(int pSlot_index@<EAX>, char pKey@<EDX>)
// FUNCTION: CARM95 0x00472ecc
void TypeKey(int pSlot_index, char pKey) {

    switch (pKey) {
    case KEY_BACKSPACE:
        DoRLBackspace(pSlot_index);
        return;
    case KEY_DELETE:
        DoRLDelete(pSlot_index);
        return;
    case KEY_INSERT:
        DoRLInsert(pSlot_index);
        return;
    case KEY_LEFT:
        DoRLCursorLeft(pSlot_index);
        return;
    case KEY_RIGHT:
        DoRLCursorRight(pSlot_index);
        return;
    case KEY_GRAVE:
        return;
    default:
        DoRLTypeLetter(PDGetASCIIFromKey(pKey), pSlot_index);
        return;
    }
}

// IDA: void __usercall SetSlotXY(int pSlot_index@<EAX>, int pX_coord@<EDX>, int pY_coord@<EBX>)
// FUNCTION: CARM95 0x0047340f
void SetSlotXY(int pSlot_index, int pX_coord, int pY_coord) {

    gLetter_x_coords[pSlot_index] = pX_coord;
    gLetter_y_coords[pSlot_index] = pY_coord;
}

// IDA: void __usercall GetTypedName(char *pDestn@<EAX>, int pMax_length@<EDX>)
// FUNCTION: CARM95 0x00473434
void GetTypedName(char* pDestn, int pMax_length) {

    if (strlen(gCurrent_typing) > pMax_length) {
        memcpy(pDestn, gCurrent_typing, pMax_length);
        pDestn[pMax_length] = 0;
    } else {
        strcpy(pDestn, gCurrent_typing);
    }
}

// IDA: void __usercall KillCursor(int pSlot_index@<EAX>)
// FUNCTION: CARM95 0x004734aa
void KillCursor(int pSlot_index) {
    int x_coord;
    int y_coord;
    int i;
    int j;
    tRolling_letter* let;
    tRolling_type new_type;

    if (gCurrent_position < gVisible_length && gCurrent_position >= 0) {
        y_coord = gLetter_y_coords[pSlot_index];
        x_coord = gCurrent_graf_data->rolling_letter_x_pitch * gCurrent_position + gLetter_x_coords[pSlot_index];
        for (let = gRolling_letters, j = 0; j < NBR_ROLLING_LETTERS; j++, let++) {
            if (let->number_of_letters >= 0 && x_coord == let->x_coord && y_coord == let->y_coord) {
                gRolling_letters[j].number_of_letters = -1;
                break;
            }
        }
    }
}

// IDA: void __cdecl EdgeTriggerModeOn()
// FUNCTION: CARM95 0x00473577
void EdgeTriggerModeOn(void) {
    gEdge_trigger_mode = 1;
}

// IDA: void __cdecl EdgeTriggerModeOff()
// FUNCTION: CARM95 0x0047358c
void EdgeTriggerModeOff(void) {
    gEdge_trigger_mode = 0;
}
