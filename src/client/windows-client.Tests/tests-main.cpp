// tests-main.cpp : Standalone test runner with headless OpenGL context for render testing.

#include "engine.hpp"

#if defined __PLATFORM_SUPPORTS_GOOGLETEST

#include <windows.h>
#include <GL/glew.h>

// Create a hidden window and OpenGL context for off screen rendering tests.
static HWND _test_hwnd = NULL;
static HDC _test_hdc = NULL;
static HGLRC _test_hglrc = NULL;

static bool init_headless_context(int width, int height) {
    // Register a window class
    WNDCLASSEXW wc = { sizeof(WNDCLASSEXW) };
    wc.lpfnWndProc = DefWindowProcW;
    wc.hInstance = GetModuleHandle(NULL);
    wc.lpszClassName = L"PandemosTests";
    if (!RegisterClassExW(&wc)) {
        return false;
    }

    // Create a hidden window with the requested size
    _test_hwnd = CreateWindowExW(
        0,
        L"PandemosTests",
        L"Pandemos Tests",
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        width, height,
        NULL, NULL,
        wc.hInstance,
        NULL
    );
    if (!_test_hwnd) {
        return false;
    }

    // Get the device context and set up the pixel format
    _test_hdc = GetDC(_test_hwnd);
    if (!_test_hdc) {
        return false;
    }

    PIXELFORMATDESCRIPTOR pfd = { sizeof(PIXELFORMATDESCRIPTOR) };
    pfd.nVersion = 1;
    pfd.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
    pfd.iPixelType = PFD_TYPE_RGBA;
    pfd.cColorBits = 32;
    pfd.cDepthBits = 24;

    int pf = ChoosePixelFormat(_test_hdc, &pfd);
    if (pf == 0 || SetPixelFormat(_test_hdc, pf, &pfd) == FALSE) {
        return false;
    }

    // Create the OpenGL context
    _test_hglrc = wglCreateContext(_test_hdc);
    if (!_test_hglrc || wglMakeCurrent(_test_hdc, _test_hglrc) == FALSE) {
        return false;
    }

    // Initialize GLEW
    if (glewInit() != GLEW_OK) {
        return false;
    }

    return true;
}

static void cleanup_headless_context() {
    if (_test_hglrc) {
        wglMakeCurrent(NULL, NULL);
        wglDeleteContext(_test_hglrc);
        _test_hglrc = NULL;
    }
    if (_test_hdc) {
        ReleaseDC(_test_hwnd, _test_hdc);
        _test_hdc = NULL;
    }
    if (_test_hwnd) {
        DestroyWindow(_test_hwnd);
        _test_hwnd = NULL;
    }
}

int main(int argc, char* argv[]) {
    // Initialize a headless OpenGL context for render tests
    const int test_width = 512;
    const int test_height = 512;

    if (!init_headless_context(test_width, test_height)) {
        fprintf(stderr, "Failed to initialize headless OpenGL context\n");
        return 1;
    }

    // Set up the asset paths (relative to the executable)
    char executablePath[MAX_PATH];
    GetModuleFileNameA(NULL, executablePath, MAX_PATH);
    std::string exeDir = filesystem->dirname(executablePath);
    // Executable is in build\windows-x86_64-debug\framework\
    // Assets are in build\assets (2 levels up)
    // Test data is in build\windows-x86_64-debug\framework\tests\data (same level)
    std::string assetsPath = exeDir + "\\..\\..\\assets";
    std::string testDataPath = exeDir + "\\tests\\data\\";

    assets->init((void*)assetsPath.c_str());
    assets->set("shader.path", std::string("shaders-win11x86"));
    test->setTestDataPath(testDataPath);

    // Initialize the graphics system and set dimensions
    graphics->init();
    graphics->dimensions(test_width, test_height);

    // Run the tests
    test->init(argc, argv);
    int result = test->run();

    // Clean up
    cleanup_headless_context();

    return result;
}

#else

int main(int, char**) {
    fprintf(stderr, "Google Test support not compiled in for this platform\n");
    return 1;
}

#endif