// vim: set colorcolumn=85
// vim: fdm=marker

#define CIMGUI_DEFINE_ENUMS_AND_STRUCTS

// include {{{
#include "koh_lua.h"
#include "koh_stages.h"

#if defined(PLATFORM_WEB)
#include <emscripten/emscripten.h>
#else
#include <signal.h>
#include <unistd.h>
#include <execinfo.h>
#include <dirent.h>
#endif

#include "physfs.h"
#include "cimgui.h"
#include "cimgui_impl.h"
#include "koh.h"
#include "raylib.h"
#include <assert.h>
#include "koh_common.h"
#include <memory.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
// }}}

Color color_background_clear = GRAY;

//#define LAPTOP  1

static double last_time = 0.;

#ifdef LAPTOP
static const int screen_width_desk = 1920 * 1;
static const int screen_height_desk = 1080 * 1;
#else
static const int screen_width_desk = 1920 * 2;
static const int screen_height_desk = 1080 * 2;
#endif

#ifdef PLATFORM_WEB
static const int screen_width_web = 1920;
static const int screen_height_web = 1080;
#endif

static StagesStore *ss = NULL;
static Camera2D cam = {
    .zoom = 1.,
};

static Texture2D tex = {};

static void gui_render() {
    rlImGuiBegin();

    stages_gui_window(ss);
    stage_active_gui_render(ss);

    bool open = false;
    igShowDemoWindow(&open);

    rlImGuiEnd();
}

static void update(void) {
    koh_camera_process_mouse_drag(&(struct CameraProcessDrag) {
        .mouse_btn = MOUSE_BUTTON_RIGHT,
        .cam = &cam,
    });
    koh_camera_process_mouse_scale_wheel(&(struct CameraProcessScale) {
        .dscale_value = 0.1,
        .cam = &cam,
        .modifier_key_down = KEY_LEFT_SHIFT,
    });

    koh_fpsmeter_frame_begin();

    inotifier_update();

    BeginDrawing();
    ClearBackground(color_background_clear);

    DrawTexture(tex, 0, 0, WHITE);

    koh_fpsmeter_draw();

    gui_render();

    EndDrawing();

    koh_fpsmeter_frame_end();
}

#if !defined(PLATFORM_WEB)

void sig_handler(int sig) {
    printf("sig_handler: %d signal catched\n", sig);
    koh_backtrace_print();
    KOH_EXIT(EXIT_FAILURE);
}
#endif

// Возвращает буфер и размер. Буфер нужно free().
// Если хочешь гарантировать C-строку для текста — включи addNullTerminator=1.
void *read_entire_file(const char* vpath, size_t* outSize, bool addNullTerminator) {
    assert(vpath);
    assert(outSize);

    *outSize = 0;

    PHYSFS_File* f = PHYSFS_openRead(vpath);
    if (!f) {
        printf(
            "read_entire_file: could not load '%s' by PHYSFS_openRead()\n",
            vpath
        );
        koh_fatal();
    }

    PHYSFS_sint64 len64 = PHYSFS_fileLength(f);
    if (len64 < 0) {
        PHYSFS_close(f);
        printf("read_entire_file: PHYSFS_fileLength failed");
        koh_fatal();
    }

    // На всякий случай проверим, что влезает в size_t (актуально для 32-бит).
    if ((unsigned long long)len64 > (unsigned long long)(SIZE_MAX - (addNullTerminator ? 1 : 0))) {
        PHYSFS_close(f);
        printf("read_entire_file: file too large: %s\n", vpath);
        return NULL;
    }

    size_t len = (size_t)len64;
    size_t allocSize = len + (addNullTerminator ? 1 : 0);

    void* data = malloc(allocSize);
    if (!data) {
        PHYSFS_close(f);
        printf("read_entire_file: out of memory allocating %zu bytes\n", allocSize);
        return NULL;
    }

    PHYSFS_sint64 got = PHYSFS_readBytes(f, data, (PHYSFS_sint64)len);
    if (got < 0 || (size_t)got != len) {
        //free(data);
        PHYSFS_close(f);
        printf("read_entire_file: PHYSFS_readBytes (whole file) failed\n");
        return NULL;
    }

    if (addNullTerminator) 
        ((char*)data)[len] = 0;

    if (!PHYSFS_close(f)) {
        //free(data);
        printf("read_entire_file: PHYSFS_close failed\n");
    }

    *outSize = len;
    return data;
}

void init() {
    size_t data_sz = 0;
    void *data = read_entire_file("assets/masha1_den.png", &data_sz, false);
    Image img = LoadImageFromMemory(".png", data, data_sz);
    tex = LoadTextureFromImage(img);
    UnloadImage(img);
    if (data)
        free(data);
}

int main(int argc, char **argv) {
#if !defined(PLATFORM_WEB)
    signal(SIGSEGV, sig_handler);
#endif

    SetTraceLogCallback(koh_log_custom);

    koh_hashers_init();
    logger_init();

    const char *wnd_name = "lapsha";

    SetTraceLogLevel(LOG_WARNING);

#ifdef PLATFORM_WEB
    SetConfigFlags(FLAG_MSAA_4X_HINT);  // Set MSAA 4X hint before windows creation
    InitWindow(screenWidth_web, screenHeight_web, wnd_name);
    SetTraceLogLevel(LOG_ALL);
#else
    //SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_FULLSCREEN_MODE);  // Set MSAA 4X hint before windows creation
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_UNDECORATED);  // Set MSAA 4X hint before windows creation
    InitWindow(screen_width_desk, screen_height_desk, wnd_name);
    SetTraceLogLevel(LOG_ALL);
    // FIXME: Работает только на моей конфигурации, сделать опцией
    // К примеру отрабатывать только на флаг -DDEV
#ifndef LAPTOP
    SetWindowPosition(GetMonitorPosition(1).x, 0);
#endif
    //dotool_setup_display(testing_ctx);
#endif

    SetExitKey(KEY_NULL);

    //sc_init();
    inotifier_init();

    PHYSFS_init(argv[0]);
    //PHYSFS_mount("assets", "/", 0);
    PHYSFS_mount("assets", "assets", 0);
    init();

    koh_fpsmeter_init();
    //sc_init_script();
    koh_common_init();

    ss = stage_new(&(struct StageStoreSetup) {
        .stage_store_name = "main",
        //.l = sc_get_state(), // TODO: Зачем передавать Lua состояние?
        .l = NULL,
    }, argc, argv);

    InitAudioDevice();

    sfx_init();
    koh_music_init();
    koh_render_init();

    struct igSetupOptions opts = {
        .dark = false,
        .font_size_pixels = 35,
        .font_path = "assets/DejaVuSansMono.ttf",
        .ranges = (ImWchar[]){
            0x0020, 0x00FF, // Basic Latin + Latin Supplement
            0x0400, 0x044F, // Cyrillic
            // XXX: symbols not displayed
            // media buttons like record/play etc. Used in dotool_gui()
            0x23CF, 0x23F5,
            0,
        },
    };
    rlImGuiSetup(&opts);

    // stage_init(ss);

    last_time = GetTime();

#if defined(PLATFORM_WEB)
    emscripten_set_main_loop(update, 60, 1);
#else
    //dotool_send_signal(testing_ctx);

    SetTargetFPS(120 * 3);
    while (!WindowShouldClose()) {
        update();
    }

#endif

    stage_free(ss);
    koh_music_shutdown();
    koh_fpsmeter_shutdown();
    koh_render_shutdown();
    koh_common_shutdown();
    //sc_shutdown();
    sfx_shutdown();
    inotifier_shutdown();
    rlImGuiShutdown();
    CloseWindow();
    logger_shutdown();

    PHYSFS_deinit();

    return EXIT_SUCCESS;
}
