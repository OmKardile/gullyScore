// gscpp app — Android NativeActivity entry (EGL + ImGui OpenGL ES3).
//
// The same UI/state/engine as the desktop build; loads fonts from the APK
// assets. Mirrors the upstream example_android_opengl3 structure.
#include "platform.h"

#include <imgui.h>
#include <imgui_impl_android.h>
#include <imgui_impl_opengl3.h>

#include <android/log.h>
#include <android_native_app_glue.h>
#include <android/asset_manager.h>

#include <EGL/egl.h>
#include <GLES3/gl3.h>

#include <cstdio>
#include <cstring>
#include <string>

namespace gscpp {
bool load_fonts(ImGuiIO &io);
void install_theme();
void app_frame(GullyApp &app, UiState &ui);
} // namespace gscpp

#define LOG_TAG "GullyScore"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

static EGLDisplay g_EglDisplay = EGL_NO_DISPLAY;
static EGLSurface g_EglSurface = EGL_NO_SURFACE;
static EGLContext g_EglContext = EGL_NO_CONTEXT;
static struct android_app *g_App = nullptr;
static bool g_Initialized = false;
static std::string g_IniFilename = "";

// Font data loaded from APK assets (kept alive for the atlas lifetime).
static std::vector<std::vector<char>> g_FontBuffers;

static char *GetAssetData(const char *filename, size_t *out_size) {
    AAssetManager *mgr = g_App->activity->assetManager;
    AAsset *asset = AAssetManager_open(mgr, filename, AASSET_MODE_BUFFER);
    if (!asset) return nullptr;
    size_t size = (size_t)AAsset_getLength(asset);
    char *data = (char *)malloc(size);
    AAsset_read(asset, data, size);
    AAsset_close(asset);
    *out_size = size;
    return data;
}

static void Init(struct android_app *app) {
    if (g_Initialized) return;

    g_App = app;
    ANativeWindow_acquire(g_App->window);

    // EGL boilerplate (upstream example structure)
    g_EglDisplay = eglGetDisplay(EGL_DEFAULT_DISPLAY);
    if (g_EglDisplay == EGL_NO_DISPLAY) LOGE("eglGetDisplay failed");
    if (eglInitialize(g_EglDisplay, 0, 0) != EGL_TRUE) LOGE("eglInitialize failed");

    const EGLint egl_attributes[] = {EGL_BLUE_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_RED_SIZE, 8,
                                     EGL_DEPTH_SIZE, 24, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
                                     EGL_NONE};
    EGLint num_configs = 0;
    if (eglChooseConfig(g_EglDisplay, egl_attributes, nullptr, 0, &num_configs) != EGL_TRUE)
        LOGE("eglChooseConfig failed");
    if (num_configs == 0) LOGE("eglChooseConfig returned 0 configs");
    EGLConfig egl_config;
    eglChooseConfig(g_EglDisplay, egl_attributes, &egl_config, 1, &num_configs);
    EGLint egl_format;
    eglGetConfigAttrib(g_EglDisplay, egl_config, EGL_NATIVE_VISUAL_ID, &egl_format);
    ANativeWindow_setBuffersGeometry(g_App->window, 0, 0, egl_format);

    const EGLint egl_context_attributes[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
    g_EglContext = eglCreateContext(g_EglDisplay, egl_config, EGL_NO_CONTEXT, egl_context_attributes);
    if (g_EglContext == EGL_NO_CONTEXT) LOGE("eglCreateContext failed");

    g_EglSurface = eglCreateWindowSurface(g_EglDisplay, egl_config, g_App->window, nullptr);
    eglMakeCurrent(g_EglDisplay, g_EglSurface, g_EglSurface, g_EglContext);

    // ImGui context + Night Stadium theme + fonts (from assets/fonts/)
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO &io = ImGui::GetIO();
    g_IniFilename = std::string(app->activity->internalDataPath) + "/imgui.ini";
    io.IniFilename = g_IniFilename.c_str();

    gscpp::install_theme();

    // Fonts: assets/fonts/* — data must outlive the atlas (ownership trap
    // documented in platform.cpp; keep in g_FontBuffers).
    {
        struct FontSpec {
            const char *file;
            float size;
        };
        FontSpec specs[] = {
            {"fonts/display-bold.ttf", 28.0f},
            {"fonts/body-regular.ttf", 16.0f},
            {"fonts/body-bold.ttf", 16.0f},
            {"fonts/mono-regular.ttf", 14.0f},
        };
        ImFontConfig cfg;
        cfg.OversampleH = 2;
        cfg.OversampleV = 2;
        cfg.FontDataOwnedByAtlas = false;
        for (auto &spec : specs) {
            size_t sz = 0;
            char *data = GetAssetData(spec.file, &sz);
            if (!data) {
                LOGE("font asset missing: %s", spec.file);
                continue;
            }
            g_FontBuffers.emplace_back(data, data + sz);
            free(data);
            ImFont *f = io.Fonts->AddFontFromMemoryTTF(g_FontBuffers.back().data(),
                                                        (int)g_FontBuffers.back().size(),
                                                        spec.size, &cfg);
            LOGI("font %s -> %s", spec.file, f ? "ok" : "FAIL");
        }
        gscpp::g_fonts.display = io.Fonts->Fonts.Size > 0 ? io.Fonts->Fonts[0] : nullptr;
        gscpp::g_fonts.body = io.Fonts->Fonts.Size > 1 ? io.Fonts->Fonts[1] : nullptr;
        gscpp::g_fonts.bold = io.Fonts->Fonts.Size > 2 ? io.Fonts->Fonts[2] : nullptr;
        gscpp::g_fonts.mono = io.Fonts->Fonts.Size > 3 ? io.Fonts->Fonts[3] : nullptr;
    }

    // Hi-DPI scale (upstream example: 3.0 for readability; we tune to 2)
    ImGui::GetStyle().ScaleAllSizes(2.0f);

    ImGui_ImplAndroid_Init(g_App->window);
    ImGui_ImplOpenGL3_Init("#version 300 es");

    g_Initialized = true;
    LOGI("initialized");
}

static void Shutdown() {
    if (!g_Initialized) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplAndroid_Shutdown();
    ImGui::DestroyContext();
    if (g_EglDisplay != EGL_NO_DISPLAY) {
        eglMakeCurrent(g_EglDisplay, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        if (g_EglSurface != EGL_NO_SURFACE) {
            eglDestroySurface(g_EglDisplay, g_EglSurface);
            g_EglSurface = EGL_NO_SURFACE;
        }
        if (g_EglContext != EGL_NO_CONTEXT) {
            eglDestroyContext(g_EglDisplay, g_EglContext);
            g_EglContext = EGL_NO_CONTEXT;
        }
        eglTerminate(g_EglDisplay);
        g_EglDisplay = EGL_NO_DISPLAY;
    }
    ANativeWindow_release(g_App->window);
    g_Initialized = false;
    LOGI("shutdown");
}

static void MainLoopStep() {
    ImGuiIO &io = ImGui::GetIO();
    if (g_EglDisplay == EGL_NO_DISPLAY) return;

    // App state lives across frames (single-instance)
    static gscpp::GullyApp app;
    static gscpp::UiState ui;

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplAndroid_NewFrame();
    ImGui::NewFrame();

    gscpp::app_frame(app, ui);

    ImGui::Render();
    glViewport(0, 0, (int)io.DisplaySize.x, (int)io.DisplaySize.y);
    glClearColor(0.039f, 0.055f, 0.094f, 1.00f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    eglSwapBuffers(g_EglDisplay, g_EglSurface);
}

static void handleAppCmd(struct android_app *app, int32_t appCmd) {
    switch (appCmd) {
    case APP_CMD_SAVE_STATE: break;
    case APP_CMD_INIT_WINDOW: Init(app); break;
    case APP_CMD_TERM_WINDOW: Shutdown(); break;
    case APP_CMD_GAINED_FOCUS:
    case APP_CMD_LOST_FOCUS: break;
    }
}

static int32_t handleInputEvent(struct android_app *app, AInputEvent *inputEvent) {
    return ImGui_ImplAndroid_HandleInputEvent(inputEvent);
}

void android_main(struct android_app *app) {
    app->onAppCmd = handleAppCmd;
    app->onInputEvent = handleInputEvent;

    while (true) {
        int out_events;
        struct android_poll_source *out_data;
        while (ALooper_pollOnce(g_Initialized ? 0 : -1, nullptr, &out_events,
                                (void **)&out_data) >= 0) {
            if (out_data != nullptr) out_data->process(app, out_data);
            if (app->destroyRequested != 0) {
                if (!g_Initialized) Shutdown();
                return;
            }
        }
        MainLoopStep();
    }
}
