#include "harness.h"
#include "../DETHRACE/constants.h"
#include "ascii_tables.h"
#include "include/harness/config.h"
#include "include/harness/hooks.h"
#include "include/harness/os.h"
#include "ini.h"
#include "version.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

extern br_uint_32 gI_am_cheating;
extern int gSound_override;
extern int gSausage_override;
extern int gGraf_spec_index;

extern void Harness_Platform_Init(tHarness_platform* platform);

extern const tPlatform_bootstrap SDL1_bootstrap;
extern const tPlatform_bootstrap SDL2_bootstrap;
extern const tPlatform_bootstrap SDL3_bootstrap;

static const tPlatform_bootstrap* platform_bootstraps[] = {
#if defined(DETHRACE_PLATFORM_SDL3)
    &SDL3_bootstrap,
#define HAS_PLATFORM_BOOTSTRAP
#endif
#if defined(DETHRACE_PLATFORM_SDL2)
    &SDL2_bootstrap,
#define HAS_PLATFORM_BOOTSTRAP
#endif
#if defined(DETHRACE_PLATFORM_SDL1)
    &SDL1_bootstrap,
#define HAS_PLATFORM_BOOTSTRAP
#endif
#ifndef HAS_PLATFORM_BOOTSTRAP
    // This is the case for MSVC 4.20 builds
    NULL
#endif
};

#define safe_strcpy(DEST, SRC)                \
    do {                                      \
        strncpy((DEST), (SRC), sizeof(DEST)); \
        (DEST)[sizeof(DEST) - 1] = '\0';      \
    } while (0)

// SplatPack or Carmageddon. This is where we represent the code differences between the two. For example, the intro smack file.
tHarness_game_info harness_game_info;

// Configuration options
tHarness_game_config harness_game_config;

// Platform hooks
tHarness_platform gHarness_platform;

static int Harness_ProcessCommandLine(int* argc, char* argv[]);
static int Harness_ProcessIniFile(void);
static void Harness_DefaultGamepadConfig(void);

static int Harness_InitPlatform(void) {
    int required_caps = 0;

    const tPlatform_bootstrap* selected_bootstrap = NULL;

    if (harness_game_config.opengl_3dfx_mode) {
        required_caps &= ~ePlatform_cap_video_mask;
        required_caps |= ePlatform_cap_opengl;
    }

    if (strlen(harness_game_config.platform_name) != 0) {
        size_t i;
        for (i = 0; i < BR_ASIZE(platform_bootstraps); i++) {
            if (strcasecmp(platform_bootstraps[i]->name, harness_game_config.platform_name) == 0) {
                if ((platform_bootstraps[i]->capabilities & required_caps) != required_caps) {
                    fprintf(stderr, "Platform \"%s\" does not support required capabilities. Try another video driver and/or add/remove --opengl\n", platform_bootstraps[i]->name);
                    return 1;
                }
                selected_bootstrap = platform_bootstraps[i];
                break;
            }
        }
        if (selected_bootstrap == NULL) {
            fprintf(stderr, "Could not find a platform named \"%s\"\n", harness_game_config.platform_name);
            return 1;
        }
        if (selected_bootstrap->init(&gHarness_platform) != 0) {
            fprintf(stderr, "%s initialization failed\n", selected_bootstrap->name);
            return 1;
        }
    } else {
        size_t i;
        for (i = 0; i < BR_ASIZE(platform_bootstraps); i++) {
            LOG_DEBUG2("Attempting video driver \"%s\"", platform_bootstraps[i]->name);
            if ((platform_bootstraps[i]->capabilities & required_caps) != required_caps) {
                fprintf(stderr, "Skipping platform \"%s\". Does not support required capabilities.\n", platform_bootstraps[i]->name);
                continue;
            }
            LOG_DEBUG2("Try platform \"%s\"...", platform_bootstraps[i]->name);
            if (platform_bootstraps[i]->init(&gHarness_platform) == 0) {
                selected_bootstrap = platform_bootstraps[i];
                break;
            }
        }
        if (selected_bootstrap == NULL) {
            fprintf(stderr, "Could not find a supported platform\n");
            return 1;
        }
    }
    LOG_INFO3("Platform: %s (%s)", selected_bootstrap->name, selected_bootstrap->description);

    return 0;
}

static void Harness_DetectGameMode(void) {
    FILE* f;
    int filesize;
    char* buffer;
    int nb;

    if (access("DATA/RACES/CASTLE.TXT", F_OK) != -1) {
        // All splatpack edition have the castle track
        if (access("DATA/RACES/CASTLE2.TXT", F_OK) != -1) {
            // Only the full splat release has the castle2 track
            harness_game_info.defines.INTRO_SMK_FILE = "MIX_INTR.SMK";
            harness_game_info.defines.GERMAN_LOADSCRN = "LOADSCRN.PIX";
            harness_game_info.mode = eGame_splatpack;
            printf("Game mode: Splat Pack\n");
        } else if (access("DATA/RACES/TINSEL.TXT", F_OK) != -1) {
            // Only the the splat x-mas demo has the tinsel track
            harness_game_info.defines.INTRO_SMK_FILE = "MIX_INTR.SMK";
            harness_game_info.defines.GERMAN_LOADSCRN = "";
            harness_game_info.mode = eGame_splatpack_xmas_demo;
            printf("Game mode: Splat Pack X-mas demo\n");
        } else {
            // Assume we're using the splatpack demo
            harness_game_info.defines.INTRO_SMK_FILE = "MIX_INTR.SMK";
            harness_game_info.defines.GERMAN_LOADSCRN = "";
            harness_game_info.mode = eGame_splatpack_demo;
            printf("Game mode: Splat Pack demo\n");
        }
    } else if (access("DATA/RACES/CITYB3.TXT", F_OK) != -1) {
        // All non-splatpack edition have the cityb3 track
        if (access("DATA/RACES/CITYA1.TXT", F_OK) == -1) {
            // The demo does not have the citya1 track
            harness_game_info.defines.INTRO_SMK_FILE = "";
            harness_game_info.defines.GERMAN_LOADSCRN = "COWLESS.PIX";
            harness_game_info.mode = eGame_carmageddon_demo;
            printf("Game mode: Carmageddon demo\n");
        } else {
            goto carmageddon;
        }
    } else {
    carmageddon:
        if (access("DATA/CUTSCENE/Mix_intr.smk", F_OK) == -1) {
            harness_game_info.defines.INTRO_SMK_FILE = "Mix_intr.smk";
        } else {
            harness_game_info.defines.INTRO_SMK_FILE = "MIX_INTR.SMK";
        }
        harness_game_info.defines.GERMAN_LOADSCRN = "LOADSCRN.PIX";
        harness_game_info.mode = eGame_carmageddon;
        printf("Game mode: Carmageddon\n");
    }

    harness_game_info.localization = eGameLocalization_none;
    if (access("DATA/TRNSLATE.TXT", F_OK) != -1) {
        f = fopen("DATA/TRNSLATE.TXT", "rb");
        fseek(f, 0, SEEK_END);
        filesize = ftell(f);
        fseek(f, 0, SEEK_SET);
        buffer = malloc(filesize + 1);
        nb = fread(buffer, 1, filesize, f);
        if (nb != filesize) {
            LOG_PANIC("Unable to read DATA/TRNSLATE.TXT");
        }
        buffer[filesize] = '\0';
        fclose(f);
        if (strstr(buffer, "NEUES SPIEL") != NULL) {
            harness_game_info.localization = eGameLocalization_german;
            LOG_INFO2("Language: \"%s\"", "German");
        } else if (strstr(buffer, "NOWA GRA") != NULL) {
            harness_game_info.localization = eGameLocalization_polish;
            LOG_INFO2("Language: \"%s\"", "Polish");
        } else if (strstr(buffer, "NOUVELLE PARTIE") != NULL) {
            harness_game_info.localization = eGameLocalization_french;
            LOG_INFO2("Language: \"%s\"", "French");
        } else {
            LOG_INFO("Language: unrecognized");
        }
        free(buffer);
    }

    switch (harness_game_info.mode) {
    case eGame_carmageddon:
        switch (harness_game_info.localization) {
        case eGameLocalization_german:
            harness_game_info.defines.requires_ascii_table = 1;
            harness_game_info.defines.ascii_table = carmageddon_german_ascii_tables.ascii;
            harness_game_info.defines.ascii_shift_table = carmageddon_german_ascii_tables.ascii_shift;
            break;
        default:
            harness_game_info.defines.ascii_table = carmageddon_ascii_tables.ascii;
            harness_game_info.defines.ascii_shift_table = carmageddon_ascii_tables.ascii_shift;
            break;
        }
        break;
    case eGame_carmageddon_demo:
        harness_game_info.defines.ascii_table = demo_ascii_tables.ascii;
        harness_game_info.defines.ascii_shift_table = demo_ascii_tables.ascii_shift;
        break;
    case eGame_splatpack_demo:
    case eGame_splatpack_xmas_demo:
        harness_game_info.defines.ascii_table = xmas_ascii_tables.ascii;
        harness_game_info.defines.ascii_shift_table = xmas_ascii_tables.ascii_shift;
        break;
    default:
        break;
    }

    // 3dfx code paths require at least smoke.pix which is used instead of writing smoke directly to framebuffer
    if (access("DATA/PIXELMAP/SMOKE.PIX", F_OK) != -1) {
        harness_game_info.data_dir_has_3dfx_assets = 1;
    }
}

void Harness_DetectAndSetWorkingDirectory(char* argv0) {
    char* path;
    char* env_var;
    char pref_path[MAX_PATH];

    env_var = getenv("DETHRACE_ROOT_DIR");

    if (strlen(harness_game_config.selected_dir) > 0) {
        path = harness_game_config.selected_dir;
    } else if (env_var != NULL) {
        LOG_INFO2("DETHRACE_ROOT_DIR is set to '%s'", env_var);
        path = env_var;
    } else {
        path = OS_GetWorkingDirectory(argv0);
        if (access("DATA/GENERAL.TXT", F_OK) == 0) {
            // good, found
        } else if (OS_GetPrefPath(pref_path, "dethrace") == 0) {
            path = pref_path;
        } else {
            // no pref path (e.g. HOME without .local): stay in the current directory
            path = NULL;
        }
    }

    // if root_dir is null or empty, no need to chdir
    if (path != NULL && path[0] != '\0') {
        printf("Using game directory: %s\n", path);
        if (chdir(path) != 0) {
            LOG_PANIC2("Failed to chdir. Error is %s", strerror(errno));
        }
    }
}

int Harness_Init(int* argc, char* argv[]) {

    printf("Dethrace version: %s\n", DETHRACE_VERSION);

    memset(&harness_game_info, 0, sizeof(harness_game_info));

    // disable the original CD check code
    harness_game_config.enable_cd_check = 0;
    // original physics updates every 40ms, causing noticable camera juddering when cornering at slow speed
    // this setting runs physics every frame, smoothing movement out.
    // disabled by default for now until we are happy it doesn't cause other issues
    harness_game_config.physics_per_frame = 0;
    // limit to 60 fps by default
    harness_game_config.fps = 60;
    // do not freeze timer
    harness_game_config.freeze_timer = 0;
    // default demo time out is 240s
    harness_game_config.demo_timeout = 240000;
    // disable developer diagnostics by default
    harness_game_config.enable_diagnostics = 0;
    // no volume multiplier
    harness_game_config.volume_multiplier = 1.0f;
    // start window in windowed mode
    harness_game_config.start_full_screen = 1;
    // Disable gore check emulation
    harness_game_config.gore_check = 0;
    // Disable "Sound Options" menu
    harness_game_config.sound_options = 0;
    // Skip binding socket to allow local network testing
    harness_game_config.no_bind = 0;
    // Disable verbose logging
    harness_game_config.verbose = 0;
    // Use a connected gamepad, with the default layout
    harness_game_config.gamepad = 1;
    Harness_DefaultGamepadConfig();

    // install signal handler
    harness_game_config.install_signalhandler = 1;
    // original pedestrian render queue size
    harness_game_config.max_visible_pedestrians = 100;

    // first load ini file if exists
    Harness_ProcessIniFile();

    // then override any config options with command line args
    if (Harness_ProcessCommandLine(argc, argv) != 0) {
        fprintf(stderr, "Failed to parse harness command line\n");
        return 1;
    }

    // now resolve the platform
    if (Harness_InitPlatform() != 0) {
        return 1;
    }

    if (harness_game_config.install_signalhandler) {
        OS_InstallSignalHandler(argv[0]);
    }

    Harness_DetectAndSetWorkingDirectory(argv[0]);

    if (harness_game_info.mode == eGame_none) {
        Harness_DetectGameMode();
    }

    if (harness_game_config.opengl_3dfx_mode && !harness_game_info.data_dir_has_3dfx_assets) {
        printf("Error: data directory does not contain 3dfx assets so opengl mode cannot be used\n");
        exit(1);
    }

    return 0;
}

void Harness_Quit(void) {

    if (harness_game_config.install_signalhandler) {
        OS_RemoveSignalHandler();
    }
}

int Harness_ProcessCommandLine(int* argc, char* argv[]) {
    int i, j;
    char* val;
    for (i = 1; i < *argc;) {
        int consumed = -1;

        if (strcasecmp(argv[i], "--game") == 0) {
            if (i < *argc + 1) {
                val = argv[i + 1];
                for (i = 0; i < harness_game_config.game_dirs_count; i++) {
                    if (strcmp(harness_game_config.game_dirs[i].name, val) == 0) {
                        safe_strcpy(harness_game_config.selected_dir, harness_game_config.game_dirs[i].directory);
                        break;
                    }
                }
                if (i == harness_game_config.game_dirs_count) {
                    LOG_PANIC2("Failed to find game %s", val);
                }
                consumed = 2;
            }
        } else if (strcasecmp(argv[i], "--dir") == 0) {
            if (i < *argc + 1) {
                safe_strcpy(harness_game_config.selected_dir, argv[i + 1]);
                consumed = 2;
            }
        } else if (strcasecmp(argv[i], "--cdcheck") == 0) {
            harness_game_config.enable_cd_check = 1;
            consumed = 1;
        } else if (strstr(argv[i], "--debug=") != NULL) {
            char* s = strstr(argv[i], "=");
            harness_debug_level = atoi(s + 1);
            LOG_INFO2("debug level set to %d", harness_debug_level);
            consumed = 1;
        } else if (strstr(argv[i], "--physics-step-time=") != NULL) {
            // backwards compat, see `physics-per-frame`
            int val;
            char* s = strstr(argv[i], "=");
            val = atoi(s + 1);
            harness_game_config.physics_per_frame = val < PHYSICS_STEP_TIME;
            if (harness_game_config.physics_per_frame) {
                LOG_INFO("Physics per frame enabled");
            }
            consumed = 1;
#ifdef DETHRACE_FIX_BUGS
        } else if (strcasecmp(argv[i], "--physics-per-frame") == 0) {
            harness_game_config.physics_per_frame = 1;
            LOG_INFO("Physics per frame enabled");
            consumed = 1;
#endif
        } else if (strstr(argv[i], "--fps=") != NULL) {
            char* s = strstr(argv[i], "=");
            harness_game_config.fps = atoi(s + 1);
            LOG_INFO2("FPS limiter set to %f", harness_game_config.fps);
            consumed = 1;
        } else if (strcasecmp(argv[i], "--freeze-timer") == 0) {
            LOG_INFO("Timer frozen");
            harness_game_config.freeze_timer = 1;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--no-signal-handler") == 0) {
            LOG_INFO("Don't install the signal handler");
            harness_game_config.install_signalhandler = 0;
            consumed = 1;
        } else if (strstr(argv[i], "--demo-timeout=") != NULL) {
            char* s = strstr(argv[i], "=");
            harness_game_config.demo_timeout = atoi(s + 1) * 1000;
            LOG_INFO2("Demo timeout set to %d milliseconds", harness_game_config.demo_timeout);
            consumed = 1;
        } else if (strcasecmp(argv[i], "--i-am-cheating") == 0) {
            gI_am_cheating = 0xa11ee75d;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--enable-diagnostics") == 0) {
            harness_game_config.enable_diagnostics = 1;
            consumed = 1;
        } else if (strstr(argv[i], "--volume-multiplier=") != NULL) {
            char* s = strstr(argv[i], "=");
            harness_game_config.volume_multiplier = atof(s + 1);
            LOG_INFO2("Volume multiplier set to %f", harness_game_config.volume_multiplier);
            consumed = 1;
        } else if (strcasecmp(argv[i], "--full-screen") == 0) {
            // option left for backwards compatibility
            harness_game_config.start_full_screen = 1;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--window") == 0) {
            harness_game_config.start_full_screen = 0;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--gore-check") == 0) {
            harness_game_config.gore_check = 1;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--sound-options") == 0) {
            harness_game_config.sound_options = 1;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--opengl") == 0) {
            harness_game_config.opengl_3dfx_mode = 1;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--game-completed") == 0) {
            harness_game_config.game_completed = 1;
            consumed = 1;
        } else if (strcasecmp(argv[i], "--no-bind") == 0) {
            harness_game_config.no_bind = 1;
            consumed = 1;
        } else if (strstr(argv[i], "--network-adapter-name") != NULL) {
            if (i < *argc + 1) {
                safe_strcpy(harness_game_config.network_adapter_name, argv[i + 1]);
                consumed = 2;
            }
        } else if (strcasecmp(argv[i], "--platform") == 0) {
            if (i < *argc + 1) {
                safe_strcpy(harness_game_config.platform_name, argv[i + 1]);
                consumed = 2;
            }
        }

        if (consumed > 0) {
            // shift args downwards
            for (j = i; j < *argc - consumed; j++) {
                argv[j] = argv[j + consumed];
            }
            *argc -= consumed;
        } else {
            i += 1;
        }
    }

    return 0;
}

// Names used in [Gamepad] for the gamepad inputs, actions and axes
static const char* gamepad_input_names[eGamepad_input_count] = {
    "A", "B", "X", "Y", "Back", "Guide", "Start", "LeftStick", "RightStick", "LB", "RB",
    "DpadUp", "DpadDown", "DpadLeft", "DpadRight",
    "LeftStickLeft", "LeftStickRight", "LeftStickUp", "LeftStickDown",
    "RightStickLeft", "RightStickRight", "RightStickUp", "RightStickDown",
    "LT", "RT"
};
static const char* gamepad_action_names[eGamepad_action_count] = {
    "Accelerate", "SteerLeft", "SteerRight", "Handbrake", "GearDown", "Horn", "Recovery", "Repair", "Cockpit", "Map", "Menu",
    "LookLeft", "LookForward", "LookRight", "Pratcam",
    "CameraZoomIn", "CameraZoomOut", "CameraLeft", "CameraRight", "CameraReset",
    "MenuConfirm", "MenuBack"
};
static const char* gamepad_axis_names[] = { "None", "LeftStickX", "RightStickX", "LT", "RT" };

static void Harness_SetGamepadBinding(tHarness_gamepad_action pAction, int pInput0, int pInput1) {
    harness_game_config.gamepad_config.bindings[pAction][0] = pInput0;
    harness_game_config.gamepad_config.bindings[pAction][1] = pInput1;
}

static void Harness_DefaultGamepadConfig(void) {
    tHarness_gamepad_config* c = &harness_game_config.gamepad_config;

    Harness_SetGamepadBinding(eGamepad_action_accelerate, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_steer_left, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_steer_right, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_handbrake, eGamepad_button_a, -1);
    Harness_SetGamepadBinding(eGamepad_action_gear_down, eGamepad_button_right_shoulder, -1);
    Harness_SetGamepadBinding(eGamepad_action_horn, eGamepad_button_left_stick, -1);
    Harness_SetGamepadBinding(eGamepad_action_recovery, eGamepad_button_y, -1);
    Harness_SetGamepadBinding(eGamepad_action_repair, eGamepad_button_x, -1);
    Harness_SetGamepadBinding(eGamepad_action_cockpit, eGamepad_button_back, -1);
    Harness_SetGamepadBinding(eGamepad_action_map, eGamepad_button_b, -1);
    Harness_SetGamepadBinding(eGamepad_action_menu, eGamepad_button_start, -1);
    Harness_SetGamepadBinding(eGamepad_action_look_left, eGamepad_input_right_stick_left, -1);
    Harness_SetGamepadBinding(eGamepad_action_look_forward, eGamepad_input_right_stick_up, -1);
    Harness_SetGamepadBinding(eGamepad_action_look_right, eGamepad_input_right_stick_right, -1);
    Harness_SetGamepadBinding(eGamepad_action_pratcam, eGamepad_button_dpad_left, -1);
    Harness_SetGamepadBinding(eGamepad_action_camera_zoom_in, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_camera_zoom_out, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_camera_left, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_camera_right, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_camera_reset, -1, -1);
    Harness_SetGamepadBinding(eGamepad_action_menu_confirm, eGamepad_button_a, -1);
    Harness_SetGamepadBinding(eGamepad_action_menu_back, eGamepad_button_x, eGamepad_button_start);
    c->steer = eGamepad_axis_left_x;
    c->throttle = eGamepad_axis_right_trigger;
    c->brake = eGamepad_axis_left_trigger;
    c->deadzone = 0.2f;
    c->rumble = 1;
    c->rumble_pedestrian = 0.35f;
    c->rumble_car = 1.0f;
}

static int Harness_GamepadInputFromName(const char* pName) {
    int i;

    for (i = 0; i < eGamepad_input_count; i++) {
        if (strcasecmp(pName, gamepad_input_names[i]) == 0) {
            return i;
        }
    }
    if (strcasecmp(pName, "None") != 0) {
        LOG_WARN2("Unknown gamepad input %s", pName);
    }
    return -1;
}

// [Gamepad] entries: actions (one or two inputs, comma separated), axes and settings
static int Harness_ParseGamepadEntry(const char* pName, const char* pValue) {
    tHarness_gamepad_config* c = &harness_game_config.gamepad_config;
    char value[64];
    char* second;
    size_t i;

    for (i = 0; i < eGamepad_action_count; i++) {
        if (strcasecmp(pName, gamepad_action_names[i]) == 0) {
            safe_strcpy(value, pValue);
            second = strchr(value, ',');
            if (second != NULL) {
                *second++ = '\0';
                while (*second == ' ') {
                    second++;
                }
            }
            c->bindings[i][0] = Harness_GamepadInputFromName(value);
            c->bindings[i][1] = second != NULL ? Harness_GamepadInputFromName(second) : -1;
            return 1;
        }
    }
    if (strcasecmp(pName, "Steer") == 0 || strcasecmp(pName, "Throttle") == 0 || strcasecmp(pName, "Brake") == 0) {
        tHarness_gamepad_axis* axis = strcasecmp(pName, "Steer") == 0 ? &c->steer : (strcasecmp(pName, "Throttle") == 0 ? &c->throttle : &c->brake);
        for (i = 0; i < BR_ASIZE(gamepad_axis_names); i++) {
            if (strcasecmp(pValue, gamepad_axis_names[i]) == 0) {
                *axis = (tHarness_gamepad_axis)i;
                return 1;
            }
        }
        LOG_WARN2("Unknown gamepad axis %s", pValue);
        return 1;
    }
    if (strcasecmp(pName, "Enabled") == 0) {
        harness_game_config.gamepad = (pValue[0] == '1');
    } else if (strcasecmp(pName, "Deadzone") == 0) {
        c->deadzone = atof(pValue);
    } else if (strcasecmp(pName, "Rumble") == 0) {
        c->rumble = (pValue[0] == '1');
    } else if (strcasecmp(pName, "RumblePedestrian") == 0) {
        c->rumble_pedestrian = atof(pValue);
    } else if (strcasecmp(pName, "RumbleCar") == 0) {
        c->rumble_car = atof(pValue);
    } else {
        return 0;
    }
    return 1;
}

static int Harness_Ini_Callback(void* user, const char* section, const char* name, const char* value) {
    int i;
    float f;

#define MATCH(s, n) strcmp(section, s) == 0 && strcmp(name, n) == 0
#define MATCH_NAME(s, n) strcmp(name, s) == 0

    if (strcmp(section, "Games") == 0) {
        safe_strcpy(harness_game_config.game_dirs[harness_game_config.game_dirs_count].name, name);
        safe_strcpy(harness_game_config.game_dirs[harness_game_config.game_dirs_count].directory, value);
        harness_game_config.game_dirs_count++;
    }

    else if (MATCH("General", "CdCheck")) {
        harness_game_config.enable_cd_check = (value[0] == '1');
    } else if (MATCH("General", "GoreCheck")) {
        harness_game_config.gore_check = (value[0] == '1');
    } else if (MATCH("General", "FPSLimit")) {
        i = atoi(value);
        harness_game_config.fps = i;
    } else if (MATCH("General", "DemoTimeout")) {
        i = atoi(value);
        harness_game_config.demo_timeout = i * 1000;
    } else if (MATCH("General", "Windowed")) {
        harness_game_config.start_full_screen = (value[0] == '0');
    } else if (MATCH("General", "Emulate3DFX")) {
        harness_game_config.opengl_3dfx_mode = (value[0] == '1');
    } else if (MATCH("General", "DefaultGame")) {
        safe_strcpy(harness_game_config.default_game, value);
    } else if (MATCH("General", "BoringMode")) {
        gSausage_override = (value[0] == '1');
    } else if (MATCH("General", "Hires")) {
        gGraf_spec_index = (value[0] == '1');
    } else if (MATCH("General", "PhysicsPerFrame")) {
        harness_game_config.physics_per_frame = (value[0] == '1');
    } else if (MATCH("General", "Gamepad")) {
        harness_game_config.gamepad = (value[0] == '1');
    } else if (MATCH("General", "MaxVisiblePedestrians")) {
        i = atoi(value);
        if (i < 100) {
            i = 100;
        } else if (i > 10000) {
            i = 10000;
        }
        harness_game_config.max_visible_pedestrians = i;
    }

    else if (strcmp(section, "Gamepad") == 0) {
        if (!Harness_ParseGamepadEntry(name, value)) {
            LOG_WARN2("Unknown [Gamepad] entry %s", name);
        }
    }

    else if (MATCH("Cheats", "EditMode")) {
        if (value[0] == '1') {
            gI_am_cheating = 0xa11ee75d;
        }
    } else if (MATCH("Cheats", "FreezeTimer")) {
        harness_game_config.freeze_timer = (value[0] == '1');
    } else if (MATCH("Cheats", "GameCompleted")) {
        harness_game_config.game_completed = (value[0] == '1');
    }

    else if (MATCH("Sound", "Enabled")) {
        // gSound_override=1 means sound is disabled
        gSound_override = (value[0] == '0');
    } else if (MATCH("Sound", "SoundOptionsScreen")) {
        harness_game_config.sound_options = (value[0] == '1');
    } else if (MATCH("Sound", "VolumeMultiplier")) {
        f = atof(value);
        harness_game_config.volume_multiplier = f;
    }

    else if (MATCH("Network", "AdapterName")) {
        safe_strcpy(harness_game_config.network_adapter_name, value);
    }

    else if (MATCH("Developers", "Diagnostics")) {
        harness_game_config.enable_diagnostics = (value[0] == '1');
    } else if (MATCH("Developers", "PhysicsStepTime")) {
        // backwards compat, see `PhysicsPerFrame`
        i = atoi(value);
        harness_game_config.physics_per_frame = i < PHYSICS_STEP_TIME;
    } else if (MATCH("Developers", "InstallSignalHandler")) {
        harness_game_config.install_signalhandler = (value[0] == '1');
    }

    else {
        // unknown section/name
    }

    return 1;
}

int Harness_ProcessIniFile(void) {
    int i;
    char path[1024];

    if (OS_GetPrefPath(path, "dethrace")) {
        strcpy(path, "./");
    }
    strcat(path, "dethrace.ini");
    LOG_INFO2("Loading ini file %s", path);

    if (ini_parse(path, Harness_Ini_Callback, NULL) < 0) {
        LOG_DEBUG2("Failed to load config file %s", path);
        return 1;
    }

    // set default game dir
    if (harness_game_config.game_dirs_count > 0) {
        if (strlen(harness_game_config.default_game) > 0) {
            for (i = 0; i < harness_game_config.game_dirs_count; i++) {
                if (strcmp(harness_game_config.game_dirs[i].name, harness_game_config.default_game) == 0) {
                    safe_strcpy(harness_game_config.selected_dir, harness_game_config.game_dirs[i].directory);
                    break;
                }
            }
            // if no default found, and we have some game dirs, default to first one
            if (i == harness_game_config.game_dirs_count) {
                safe_strcpy(harness_game_config.selected_dir, harness_game_config.game_dirs[0].directory);
            }
        }
    }

    return 0;
}

// Filesystem hooks
FILE* Harness_Hook_fopen(const char* pathname, const char* mode) {
    return OS_fopen(pathname, mode);
}

// Localization
int Harness_Hook_isalnum(int c) {
    int i;
    if (harness_game_info.localization == eGameLocalization_polish) {
        // Polish diacritic letters in Windows-1250
        unsigned char letters[] = { 140, 143, 156, 159, 163, 165, 175, 179, 185, 191, 198, 202, 209, 211, 230, 234, 241, 243 };
        for (i = 0; i < (int)sizeof(letters); i++) {
            if ((unsigned char)c == letters[i]) {
                return 1;
            }
        }
    }
    if (harness_game_info.localization == eGameLocalization_french) {
        // French diacritic letters in Windows-1252
        unsigned char letters[] = { 140, 156, 159, 192, 194, 198, 199, 200, 201, 202, 203, 206, 207, 212, 217, 219, 220, 224, 226, 230, 231, 232, 233, 234, 235, 238, 239, 244, 249, 251, 252, 255 };
        for (i = 0; i < (int)sizeof(letters); i++) {
            if ((unsigned char)c == letters[i]) {
                return 1;
            }
        }
    }

    return isalnum(c);
}

// For physics-per-frame. We are calling some functions more often (like SkidNoise), so need to reduce the probability
// that each call does something to end up with visually similar behavior
int Harness_Hook_ScaleProbabilityWithDt(int min_inclusive, int max_inclusive, br_scalar dt_seconds) {
    br_scalar scaled_probability;
    br_scalar step_seconds;
    br_scalar step_ratio;
    int range;

    range = max_inclusive - min_inclusive + 1;
    if (range <= 0) {
        return 0;
    }
    step_seconds = PHYSICS_STEP_TIME / 1000.0f;
    step_ratio = 1.0f;
    if (dt_seconds > 0.0f && dt_seconds < step_seconds) {
        step_ratio = dt_seconds / step_seconds;
    }
    scaled_probability = step_ratio / range;
    return (rand() / (float)RAND_MAX) < scaled_probability;
}

// For physics-per-frame. We are calling some functions more often (like CreateSparks), so need to reduce
// the number of things that each call emits to end up with visually similar behavior
int Harness_Hook_ScaleEmissionCountWithDt(float count, float dt_seconds) {
    float step_ratio;
    float scaled_count;
    float random_unit;
    int emission_count;

    step_ratio = 1.0f;
    if (dt_seconds > 0.0f) {
        step_ratio = dt_seconds / (PHYSICS_STEP_TIME / 1000.0f);
    }
    if (step_ratio < 0.0f) {
        step_ratio = 0.0f;
    } else if (step_ratio > 1.0f) {
        step_ratio = 1.0f;
    }

    scaled_count = count * step_ratio;
    emission_count = (int)scaled_count;
    random_unit = rand() / (float)RAND_MAX;
    if (random_unit < scaled_count - emission_count) {
        emission_count++;
    }
    return emission_count;
}
