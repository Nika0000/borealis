/*
    Copyright 2021 natinusala

    Licensed under the Apache License, Version 2.0 (the "License");
    you may not use this file except in compliance with the License.
    You may obtain a copy of the License at

        http://www.apache.org/licenses/LICENSE-2.0

    Unless required by applicable law or agreed to in writing, software
    distributed under the License is distributed on an "AS IS" BASIS,
    WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
    See the License for the specific language governing permissions and
    limitations under the License.
*/

#include <borealis/core/application.hpp>
#include <borealis/core/logger.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/platforms/sdl/sdl_video.hpp>

#include <algorithm>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif
#ifdef BOREALIS_USE_OPENGL
#ifdef __PSV__
#include <GLES2/gl2.h>
extern "C"
{
#include <gpu_es4/psp2_pvr_hint.h>
#include <psp2/kernel/modulemgr.h>
}
#define NANOVG_GLES2_IMPLEMENTATION
#elif defined(PS4)
#include <orbis/Pigletv2VSH.h>
#define NANOVG_GLES2_IMPLEMENTATION
#elif defined(__EMSCRIPTEN__)
#include <GLES3/gl3.h>
#define NANOVG_GLES3_IMPLEMENTATION
#else
#include <glad/glad.h>
#ifdef USE_GLES2
#define NANOVG_GLES2_IMPLEMENTATION
#elif USE_GLES3
#define NANOVG_GLES3_IMPLEMENTATION
#else
#define NANOVG_GL3_IMPLEMENTATION
#endif
#endif
#include <nanovg_gl.h>
#elif defined(BOREALIS_USE_METAL)
#include <SDL3/SDL_metal.h>
#include <nanovg_mtl.h>
#elif defined(BOREALIS_USE_D3D11)
#include <nanovg_d3d11.h>

#include <borealis/platforms/driver/d3d11.hpp>
std::unique_ptr<brls::D3D11Context> D3D11_CONTEXT;
#elif defined(BOREALIS_USE_VULKAN)
#define NANOVG_VULKAN_IMPLEMENTATION
#include <borealis/platforms/driver/vulkan.hpp>

std::unique_ptr<brls::VulkanContext> VULKAN_CONTEXT;
#endif

#ifdef __SWITCH__
#include <switch.h>

#include "sdl_video.hpp"

#endif

namespace brls
{

static double scaleFactor = 1.0;

#ifdef BOREALIS_USE_METAL
static SDL_MetalView metalView = nullptr;
#endif

static void sdlWindowFramebufferSizeCallback(SDL_Window* window, int width, int height)
{
    if (!width || !height)
        return;

    int fWidth, fHeight;
#ifdef BOREALIS_USE_OPENGL
    SDL_GetWindowSizeInPixels(window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
#if defined(ANDROID)
    // On Android, doing this is to ensure that glViewport is called from the main thread
    brls::sync([fWidth, fHeight]() { glViewport(0, 0, fWidth, fHeight); });
#else
    glViewport(0, 0, fWidth, fHeight);
#endif
#elif defined(BOREALIS_USE_METAL)
    SDL_GetWindowSizeInPixels(window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
    fWidth      = width;
    fHeight     = height;
#elif defined(BOREALIS_USE_D3D11)
    fWidth      = width;
    fHeight     = height;
    scaleFactor = D3D11_CONTEXT->getScaleFactor();
    D3D11_CONTEXT->onFramebufferSize(fWidth, fHeight);
#elif defined(BOREALIS_USE_VULKAN)
    // Android posts the first surface resize from the UI thread before the render thread has created the context.
    if (!VULKAN_CONTEXT)
        return;
    fWidth      = width;
    fHeight     = height;
    scaleFactor = VULKAN_CONTEXT->getScaleFactor();
    VULKAN_CONTEXT->onFramebufferSize(fWidth, fHeight);
#endif

    Application::onWindowResized(fWidth, fHeight);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::sizeW = width;
        VideoContext::sizeH = height;
    }
}

[[maybe_unused]]
static void sdlRestoreWindowedGeometry(SDL_Window* window)
{
    uint32_t width  = VideoContext::sizeW;
    uint32_t height = VideoContext::sizeH;

    if (width <= 0 || height <= 0)
    {
        width  = Application::ORIGINAL_WINDOW_WIDTH;
        height = Application::ORIGINAL_WINDOW_HEIGHT;
    }

    SDL_SetWindowSize(window, (int) width, (int) height);
    if (!std::isnan(VideoContext::posX) && !std::isnan(VideoContext::posY))
        SDL_SetWindowPosition(window, (int) VideoContext::posX, (int) VideoContext::posY);

    VideoContext::sizeW = width;
    VideoContext::sizeH = height;
}

static void sdlWindowPositionCallback(SDL_Window* window, int windowXPos, int windowYPos)
{
    Application::onWindowReposition(windowXPos, windowYPos);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::posX = (float) windowXPos;
        VideoContext::posY = (float) windowYPos;
    }
}

static void sdlWindowSafeAreaCallback(SDL_Window* window)
{
    SDL_Rect safeArea;
    SDL_GetWindowSafeArea(window, &safeArea);

    int width, height;
    SDL_GetWindowSize(window, &width, &height);

    float wScale   = (float) width / Application::contentWidth;
    float contentW = Application::contentWidth;
    float contentH = (unsigned) roundf((float) (height / wScale));

    float mp = brls::getStyle()["brls/safe_area/multiplier"];

    float safeX = safeArea.x / wScale;
    float safeY = safeArea.y / wScale;
    float safeW = safeArea.w / wScale;
    float safeH = safeArea.h / wScale;

    // Calculate insets
    float left   = safeX * mp;
    float top    = safeY * mp;
    float right  = (contentW - (safeX + safeW)) * mp;
    float bottom = (contentH - (safeY + safeH)) * mp;

    Application::onWindowSafeAreaChanged(
        {
            .top    = roundf(top),
            .bottom = roundf(bottom),
            .left   = roundf(left),
            .right  = roundf(right),
        }
    );
}

static bool sdlWindowEventWatcher(void* data, SDL_Event* event)
{
    if (event->type >= SDL_EVENT_WINDOW_FIRST && event->type <= SDL_EVENT_WINDOW_LAST)
    {
        SDL_Window* eventWindow = SDL_GetWindowFromID(event->window.windowID);
        if (eventWindow != (SDL_Window*) data)
            return true;

        switch (event->type)
        {
            case SDL_EVENT_WINDOW_RESIZED:
                sdlWindowFramebufferSizeCallback(eventWindow, event->window.data1, event->window.data2);
                break;
            case SDL_EVENT_WINDOW_MOVED:
                sdlWindowPositionCallback(eventWindow, event->window.data1, event->window.data2);
                break;
            case SDL_EVENT_WINDOW_SAFE_AREA_CHANGED:
                sdlWindowSafeAreaCallback(eventWindow);
                break;
            case SDL_EVENT_WINDOW_FOCUS_GAINED:
                Application::getWindowFocusChangedEvent()->fire(true);
                break;
            case SDL_EVENT_WINDOW_FOCUS_LOST:
                Application::getWindowFocusChangedEvent()->fire(false);
                break;
            case SDL_EVENT_WINDOW_OCCLUDED:
            case SDL_EVENT_WINDOW_MINIMIZED:
                brls::Application::setForegroundMode(false);
                break;
            case SDL_EVENT_WINDOW_EXPOSED:
            case SDL_EVENT_WINDOW_RESTORED:
            case SDL_EVENT_WINDOW_MAXIMIZED:
                brls::Application::setForegroundMode(true);
                break;
#if defined(__APPLE__) && !defined(IOS) && !defined(TVOS)
            case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
                sdlRestoreWindowedGeometry(eventWindow);
                break;
#endif
        }
    }
    return true;
}

bool SDLVideoContext::initVideo()
{
    SDL_SetHint(SDL_HINT_IME_IMPLEMENTED_UI, "1");
#if defined(__APPLE__) && !defined(IOS)
    // covers the entire screen including the notch.
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_SPACES, "0");
    SDL_SetHint(SDL_HINT_VIDEO_MAC_FULLSCREEN_MENU_VISIBILITY, "0");
#endif

    return SDL_Init(SDL_INIT_VIDEO);
}

bool SDLVideoContext::getPrimaryDisplayBounds(SDL_Rect& bounds, SDL_Rect& usableBounds)
{
    if (!initVideo())
        return false;

    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    return display != 0 && SDL_GetDisplayBounds(display, &bounds) && SDL_GetDisplayUsableBounds(display, &usableBounds);
}

bool SDLVideoContext::getPrimaryDisplayScale(int& longEdge, float& contentScale)
{
    if (!initVideo())
        return false;

    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    SDL_Rect bounds;
    if (display == 0 || !SDL_GetDisplayBounds(display, &bounds))
        return false;

    const float scale = SDL_GetDisplayContentScale(display);
    longEdge          = std::max(bounds.w, bounds.h);
    contentScale      = scale > 0.0f ? scale : 1.0f;
    return longEdge > 0;
}

SDLVideoContext::SDLVideoContext(const std::string& title, uint32_t windowWidth, uint32_t windowHeight, float windowXPos, float windowYPos)
{
#ifdef __PSV__
#define MAX_PATH 256
    /// Huge thanks to SonicMastr for his kindness help and contribution in psv homebrew.

    windowWidth  = 960;
    windowHeight = 544;

    /* Disable Back Touchpad to prevent "misclicks" */
    SDL_setenv("VITA_DISABLE_TOUCH_BACK", "1", 1);

    /* We need to use some custom hints */
    SDL_setenv("VITA_PVR_SKIP_INIT", "yeet", 1);

    PVRSRV_PSP2_APPHINT hint;
    char target_path[MAX_PATH];
    const char* default_path = "app0:module";

    /* Load Modules */
    sceKernelLoadStartModule("vs0:sys/external/libfios2.suprx", 0, NULL, 0, NULL, NULL);
    sceKernelLoadStartModule("vs0:sys/external/libc.suprx", 0, NULL, 0, NULL, NULL);
    snprintf(target_path, MAX_PATH, "%s/%s", default_path, "libgpu_es4_ext.suprx");
    sceKernelLoadStartModule(target_path, 0, NULL, 0, NULL, NULL);
    snprintf(target_path, MAX_PATH, "%s/%s", default_path, "libIMGEGL.suprx");
    sceKernelLoadStartModule(target_path, 0, NULL, 0, NULL, NULL);

    /* Set PVR Hints */
    PVRSRVInitializeAppHint(&hint);
    snprintf(hint.szGLES1, MAX_PATH, "%s/%s", default_path, "libGLESv1_CM.suprx");
    snprintf(hint.szGLES2, MAX_PATH, "%s/%s", default_path, "libGLESv2.suprx");
    snprintf(hint.szWindowSystem, MAX_PATH, "%s/%s", default_path, "libpvrPSP2_WSEGL.suprx");

    hint.ui32SwTexOpCleanupDelay = 32000; // Set to 32 milliseconds to prevent a pool of unfreed memory
    PVRSRVCreateVirtualAppHint(&hint);
#endif

    if (!initVideo())
    {
        Logger::error("sdl: failed to initialize");
        return;
    }

    // Create window
    Uint32 windowFlags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#ifdef BOREALIS_USE_OPENGL
#ifdef __SWITCH__
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
#elif defined(__PSV__)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLEBUFFERS, 1);
    SDL_GL_SetAttribute(SDL_GL_MULTISAMPLESAMPLES, 4);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#elif defined(USE_GLES2)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#elif defined(USE_GLES3)
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_RETAINED_BACKING, 0);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
#else
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 8);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 5);
    SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 6);
    SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 5);
    SDL_GL_SetAttribute(SDL_GL_ALPHA_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_ACCELERATED_VISUAL, 1);
#endif
    windowFlags |= SDL_WINDOW_OPENGL;
#elif defined(BOREALIS_USE_METAL)
    windowFlags |= SDL_WINDOW_METAL;
#elif defined(BOREALIS_USE_VULKAN)
    windowFlags |= SDL_WINDOW_VULKAN;
#endif
    if (VideoContext::FULLSCREEN)
    {
#ifdef __WINRT__
        windowFlags |= SDL_WINDOW_FULLSCREEN;
#else
        windowFlags |= SDL_WINDOW_FULLSCREEN;
#endif
    }

    SDL_PropertiesID props = SDL_CreateProperties();
    SDL_SetStringProperty(props, SDL_PROP_WINDOW_CREATE_TITLE_STRING, title.c_str());
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_WIDTH_NUMBER, windowWidth);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_HEIGHT_NUMBER, windowHeight);
    SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_FLAGS_NUMBER, windowFlags);

    if (std::isnan(windowXPos) || std::isnan(windowYPos))
    {
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, SDL_WINDOWPOS_UNDEFINED);
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, SDL_WINDOWPOS_UNDEFINED);
        m_window = SDL_CreateWindowWithProperties(props);
    }
    else
    {
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_X_NUMBER, windowXPos > 0 ? windowXPos : SDL_WINDOWPOS_UNDEFINED);
        SDL_SetNumberProperty(props, SDL_PROP_WINDOW_CREATE_Y_NUMBER, windowYPos > 0 ? windowYPos : SDL_WINDOWPOS_UNDEFINED);
        m_window = SDL_CreateWindowWithProperties(props);
    }

    SDL_DestroyProperties(props);

    if (!m_window)
    {
        fatal("sdl: failed to create window");
    }

#ifdef BOREALIS_USE_OPENGL
    // Configure window
    SDL_GLContext context = SDL_GL_CreateContext(m_window);
    SDL_GL_MakeCurrent(m_window, context);
#elif defined(BOREALIS_USE_METAL)
    metalView = SDL_Metal_CreateView(m_window);
    if (!metalView)
    {
        fatal("sdl: failed to create metal view");
    }
#endif
    SDL_AddEventWatch(sdlWindowEventWatcher, m_window);
#ifdef BOREALIS_USE_OPENGL
#if !defined(__PSV__) && !defined(PS4) && !defined(__EMSCRIPTEN__)
    // Load OpenGL routines using glad
    gladLoadGLLoader((GLADloadproc) SDL_GL_GetProcAddress);
#endif

    Logger::info("sdl: GL Vendor: {}", (const char*) glGetString(GL_VENDOR));
    Logger::info("sdl: GL Renderer: {}", (const char*) glGetString(GL_RENDERER));
    Logger::info("sdl: GL Version: {}", (const char*) glGetString(GL_VERSION));

    // Initialize nanovg
#ifdef __PSV__
    m_nvgContext = nvgCreateGLES2(0);
#elif PS4
    // Same as GLES2, but with pre-compiled shaders, so the flags must be "NVG_STENCIL_STROKES | NVG_ANTIALIAS" now
    m_nvgContext = nvgCreateGLES2(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif USE_GLES2
    m_nvgContext = nvgCreateGLES2(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif USE_GLES3
    m_nvgContext = nvgCreateGLES3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#else
    m_nvgContext = nvgCreateGL3(NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#endif
#elif defined(BOREALIS_USE_METAL)
    void* metalLayer = SDL_Metal_GetLayer(metalView);
    if (!metalLayer)
    {
        fatal("sdl: failed to get metal layer");
    }
    m_nvgContext = nvgCreateMTL(metalLayer, NVG_STENCIL_STROKES | NVG_ANTIALIAS);
#elif defined(BOREALIS_USE_D3D11)
    Logger::info("sdl: USE_D3D11");
    D3D11_CONTEXT = std::make_unique<D3D11Context>(m_window, windowWidth, windowHeight);
    m_nvgContext  = nvgCreateD3D11(D3D11_CONTEXT->getDevice(), NVG_ANTIALIAS | NVG_STENCIL_STROKES);
#elif defined(BOREALIS_USE_VULKAN)
    Logger::info("sdl: USE_VULKAN");
    VULKAN_CONTEXT = std::make_unique<VulkanContext>(m_window, windowWidth, windowHeight);
    m_nvgContext   = nvgCreateVk(VULKAN_CONTEXT->createVKInfo(), NVG_ANTIALIAS | NVG_STENCIL_STROKES, VULKAN_CONTEXT->getGraphicsQueue());
#endif
    if (!m_nvgContext)
    {
        brls::fatal("sdl: unable to init nanovg");
    }

    setSwapInterval(VideoContext::swapInterval);

    // Setup window state
    int width, height;
    SDL_GetWindowSize(m_window, &width, &height);

    int fWidth, fHeight;
#ifdef BOREALIS_USE_OPENGL
    SDL_GetWindowSizeInPixels(m_window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
    Application::setWindowSize(fWidth, fHeight);
    glViewport(0, 0, fWidth, fHeight);
#elif defined(BOREALIS_USE_METAL)
    SDL_GetWindowSizeInPixels(m_window, &fWidth, &fHeight);
    scaleFactor = fWidth * 1.0 / width;
    Application::setWindowSize(width, height);
#elif defined(BOREALIS_USE_D3D11)
    scaleFactor = D3D11_CONTEXT->getScaleFactor();
    fWidth      = width;
    fHeight     = height;
    Application::setWindowSize(fWidth, fHeight);
    D3D11_CONTEXT->onFramebufferSize(fWidth, fHeight);
#elif defined(BOREALIS_USE_VULKAN)
    scaleFactor = VULKAN_CONTEXT->getScaleFactor();
    fWidth      = width;
    fHeight     = height;
    Application::setWindowSize(fWidth, fHeight);
    VULKAN_CONTEXT->onFramebufferSize(fWidth, fHeight);
#endif

#if defined(__APPLE__) && !defined(IOS)
    // TODO:
    // On macOS with Spaces disabled, calling SDL_SetWindowFullscreen during window
    // construction does not properly hide the dock and menu bar, they remain
    // visible permanently. Deferring the call via brls::sync to the first main
    // loop iteration gives macOS enough time to fully set up the window, after
    // which the fullscreen transition works correctly and the dock/menu bar are hidden.
    brls::sync([this] { fullScreen(VideoContext::FULLSCREEN); });
#endif

    int xPos, yPos;
    SDL_GetWindowPosition(m_window, &xPos, &yPos);
    Application::setWindowPosition(xPos, yPos);

    if (!VideoContext::FULLSCREEN)
    {
        VideoContext::sizeW = width;
        VideoContext::sizeH = height;
        VideoContext::posX  = (float) xPos;
        VideoContext::posY  = (float) yPos;
    }
    sdlWindowSafeAreaCallback(m_window);
}

void SDLVideoContext::beginFrame()
{
#ifdef __SWITCH__ // TODO: Not work, needs to be implemented properly to apply correct screen resolution on Switch (example in GLFW video)
    s32 width = 0, height = 0;
    static s32 oldWidth = 0, oldHeight = 0;
    appletGetDefaultDisplayResolution(&width, &height);

    if (oldWidth != width || oldHeight != height)
    {
        oldWidth  = width;
        oldHeight = height;

        brls::Logger::info("Resolution chaned: {} / {}", oldWidth, oldHeight);

        SDL_SetWindowSize(m_window, width, height);
        Application::setWindowSize(width, height);
    }
#elif defined(BOREALIS_USE_D3D11)
    D3D11_CONTEXT->beginFrame();
#elif defined(BOREALIS_USE_VULKAN)
    VULKAN_CONTEXT->beginFrame();
#endif
}

void SDLVideoContext::endFrame()
{
#ifdef BOREALIS_USE_OPENGL
    SDL_GL_SwapWindow(m_window);
#elif defined(BOREALIS_USE_D3D11)
    D3D11_CONTEXT->endFrame();
#elif defined(BOREALIS_USE_VULKAN)
    VULKAN_CONTEXT->endFrame();
#endif
}

void SDLVideoContext::setSwapInterval(int interval)
{
    VideoContext::swapInterval = interval;
#ifdef BOREALIS_USE_OPENGL
    SDL_GL_SetSwapInterval(interval);
#elif defined(BOREALIS_USE_D3D11)
    D3D11_CONTEXT->setSwapInterval(interval);
#elif defined(BOREALIS_USE_VULKAN)
    VULKAN_CONTEXT->setSwapInterval(interval);
#endif
}

void SDLVideoContext::clear(NVGcolor color)
{
#ifdef BOREALIS_USE_OPENGL
    glClearColor(color.r, color.g, color.b, color.a);

    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
#elif defined(BOREALIS_USE_METAL)
    mnvgClearWithColor(m_nvgContext, color);
#elif defined(BOREALIS_USE_D3D11)
    D3D11_CONTEXT->clear(nvgRGBAf(color.r, color.g, color.b, color.a));
#elif defined(BOREALIS_USE_VULKAN)
    VULKAN_CONTEXT->clear(nvgRGBAf(color.r, color.g, color.b, color.a));
#endif
}

void SDLVideoContext::resetState()
{
#ifdef BOREALIS_USE_OPENGL
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_STENCIL_TEST);
#endif
}

double SDLVideoContext::getScaleFactor() { return scaleFactor; }

SDLVideoContext::~SDLVideoContext()
{
    try
    {
        if (m_nvgContext)
        {
#ifdef BOREALIS_USE_OPENGL
#ifdef USE_GLES2
            nvgDeleteGLES2(m_nvgContext);
#elif USE_GLES3
            nvgDeleteGLES3(m_nvgContext);
#else
            nvgDeleteGL3(m_nvgContext);
#endif
#elif defined(BOREALIS_USE_METAL)
            nvgDeleteMTL(m_nvgContext);
#elif defined(BOREALIS_USE_D3D11)
            nvgDeleteD3D11(m_nvgContext);
            D3D11_CONTEXT = nullptr;
#elif defined(BOREALIS_USE_VULKAN)
            nvgDeleteVk(m_nvgContext);
            VULKAN_CONTEXT = nullptr;
#endif
        }
    }
    catch (...)
    {
        Logger::error("Cannot delete nvg Context");
    }
#ifdef BOREALIS_USE_METAL
    if (metalView)
    {
        SDL_Metal_DestroyView(metalView);
        metalView = nullptr;
    }
#endif
    SDL_DestroyWindow(m_window);
    SDL_Quit();
}

NVGcontext* SDLVideoContext::getNVGContext() { return m_nvgContext; }

SDL_Window* SDLVideoContext::getSDLWindow() { return m_window; }

void SDLVideoContext::hitOcclusion()
{
#ifdef BOREALIS_USE_D3D11
    D3D11_CONTEXT->hitOcclusion();
#endif
}

void SDLVideoContext::fullScreen(bool fs)
{
    SDL_SetWindowFullscreen(m_window, fs);
    VideoContext::FULLSCREEN = fs;
}

} // namespace brls
