# Application Template (framework)

A cross-platform 3D application framework with OpenGL rendering, OpenAL audio,
asset management, and a built-in Google Test harness. The engine builds as a
static library target named `framework` and is consumed by applications
through **vcpkg**.

Platforms: Windows (primary), Android, macOS, iOS, and Emscripten/WebGL
(best effort). The [public](https://github.com/shizgnit/public) repository has
example applications, and [DemoCon in shizgnit/private](https://github.com/shizgnit/private)
is a complete working integration of a game built on this framework.

## Repository layout

    src/engine/        engine sources and public headers (installed as <framework>/include/engine)
    src/client/        platform client entry points
      windows-client.Executable/   Win32 main.cpp + resource script (installed for consumers)
      windows-client.Tests/        tests-main.cpp gtest entry point (installed for consumers)
      android-client.NativeActivity/
      macos-client.Executable/
      ios-client.Application/
    deps/              vendored third-party sources (lodepng, pugixml, miniz, gtest, glm, ...)
    packages/          vendored NuGet packages (GLEW, OpenAL Soft, zlib) - headers + .lib files
    tests/data/        test fixtures (installed for consumer test executables)
    cmake/             frameworkConfig.cmake template

Only `deps/emsdk` is a git submodule (needed for Emscripten builds only):

    git submodule update --init deps/emsdk

## Requirements

* CMake 3.16+ and Ninja
* Visual Studio 2022 with "Desktop development with C++" (MSVC v143, Windows 10/11 SDK)
* C++17 (the engine and Google Test both require it)
* [vcpkg](https://vcpkg.io) for dependency-managed consumer builds

## Building the library standalone

    cmake -S . -B build\windows-x64 -G Ninja
    cmake --build build\windows-x64

This builds the static `framework` library. On Windows, when *not* using the
vcpkg toolchain, a `framework-tests` executable is also built (it links the
vendored OpenAL/zlib/GLEW libs from `packages/` directly); run it to execute
the engine unit tests.

To install locally (headers, libs, CMake package files):

    cmake --install build\windows-x64 --prefix C:\path\to\prefix

## Integrating into an application (vcpkg)

Applications consume the framework as a vcpkg package. The `framework` port
lives in a small filesystem registry (kept in the
[shizgnit/private](https://github.com/shizgnit/private) repository under
`vcpkg-registry/`); copy that directory into your application repository.

### 1. Registry files

`vcpkg-configuration.json` at the root of your application repo:

```json
{
  "default-registry": {
    "kind": "git",
    "baseline": "<a microsoft/vcpkg baseline commit>",
    "repository": "https://github.com/microsoft/vcpkg"
  },
  "registries": [
    {
      "kind": "filesystem",
      "path": "vcpkg-registry",
      "packages": ["framework"]
    }
  ]
}
```

`vcpkg-registry/` contains:

* `ports/framework/vcpkg.json` - port manifest (bump `version` to force a rebuild)
* `ports/framework/portfile.cmake` - `vcpkg_from_git` pointing at this repo
  (`REF` must be a full 40-character commit SHA, `HEAD_REF develop`)
* `ports/framework/usage` - usage text shown by vcpkg
* `versions/baseline.json` + `versions/f-/framework.json` - version pins

### 2. Consume the package

In your application's root `CMakeLists.txt`:

```cmake
cmake_minimum_required(VERSION 3.16)
project(myapp)

# The engine headers and Google Test require C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

enable_testing()

find_package(framework CONFIG REQUIRED)

add_executable(myapp src/main.cpp ...)
target_link_libraries(myapp PRIVATE framework::framework)
```

`vcpkg.json` in the application repo (optional but recommended - it pins the
version and triggers automatic installs):

```json
{
  "name": "myapp",
  "dependencies": ["framework"]
}
```

Configure/build with the vcpkg toolchain:

```
cmake -S . -B build\windows-x64 -G Ninja ^
  -DCMAKE_TOOLCHAIN_FILE=<vcpkg root>\scripts\buildsystems\vcpkg.cmake
cmake --build build\windows-x64
```

The package installs both Release (`lib/`) and Debug (`debug/lib/`) static
libraries plus the vendored OpenAL/zlib/GLEW libs; the exported CMake target
links them automatically, so `framework::framework` is the only link line
consumers need.

### 3. Windows executable entry point

The Win32 window bootstrap lives in the package, not in your repo. Add the
installed client sources to your executable target
(`find_package` sets `framework_DIR` to `<prefix>/share/framework`):

```cmake
get_filename_component(FRAMEWORK_PREFIX "${framework_DIR}/../.." ABSOLUTE)
set(WINDOWS_CLIENT_DIR "${FRAMEWORK_PREFIX}/src/client/windows-client.Executable")

add_executable(myapp
    src/main.cpp            # your application sources
    "${WINDOWS_CLIENT_DIR}/main.cpp"
    "${WINDOWS_CLIENT_DIR}/windows-client.Executable.rc"   # required!
)
target_include_directories(myapp PRIVATE "${WINDOWS_CLIENT_DIR}")
set_target_properties(myapp PROPERTIES WIN32_EXECUTABLE TRUE)
```

Notes:

* The `.rc` resource script is **required**: `main.cpp` loads the window class
  and title strings from it, and without it `CreateWindowW` fails and the app
  exits immediately with code 0.
* Copy `OpenAL32.dll` next to the executable (post-build from
  `${FRAMEWORK_PREFIX}/bin`).
* `main.cpp` resolves the asset directory as *two levels up from the
  executable directory* (`getRelativePath`), so arrange your build output (or
  post-build asset copy) to match: if the exe is at
  `<build>/<config>/MyApp/MyApp.exe`, assets belong in `<build>/assets`.
* With command-line arguments, `main.cpp` runs the gtest harness instead of
  opening a window (see below).

### 4. Unit tests in your application

The package installs the engine test sources and fixtures. Build a test
executable from them (this is what the framework itself and DemoCon do):

```cmake
add_executable(framework-tests
    "${FRAMEWORK_PREFIX}/src/tests/tests-main.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_assets.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_entity.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_filesystem.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_format.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_input.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_render.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_spatial.cpp"
    "${FRAMEWORK_PREFIX}/src/tests/engine/test_utilities.cpp"
    "${FRAMEWORK_PREFIX}/include/deps/gtest/gtest-all.cc"
)
target_link_libraries(framework-tests PRIVATE framework::framework)
target_include_directories(framework-tests PRIVATE "${FRAMEWORK_PREFIX}/include/deps")

# copy fixtures next to the test executable and register with CTest
add_custom_command(TARGET framework-tests POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${FRAMEWORK_PREFIX}/tests/data" "${CMAKE_BINARY_DIR}/tests/data")
add_test(NAME framework-tests COMMAND framework-tests)
set_tests_properties(framework-tests PROPERTIES WORKING_DIRECTORY ${CMAKE_BINARY_DIR})
```

Run with `ctest`, or run the test executable directly (its fixtures are
loaded relative to the working directory).

## Releasing a new framework version

1. Commit your changes to `develop` in this repo and note the full 40-char SHA.
2. In each consumer's `vcpkg-registry`, update `portfile.cmake` `REF` to the
   new SHA and bump `version` in `ports/framework/vcpkg.json`,
   `versions/baseline.json`, and `versions/f-/framework.json`. (vcpkg treats
   "already installed" ports as immutable - a version bump is what forces a
   rebuild.)
3. Rebuild the application; vcpkg reinstalls the framework automatically.

## Implementation notes

* `engine.hpp` instantiates the Google Test platform implementation through
  inline factory globals in every translation unit, so the gtest runtime
  (`deps/gtest/gtest-all.cc`) is compiled **into the library**. Consumers
  building additional test executables compile their own copy.
* The library is static. CMake leaks `PRIVATE` link items of static libraries
  into exported interface files, so never link absolute source-tree paths
  (vendored `.lib` files, etc.) into the `framework` target - the vcpkg
  portfile appends the package-installed copies to the exported target
  instead.
* Bitmap fonts are created with the BMFont tool:
  <https://www.angelcode.com/products/bmfont/>

## Recommended references

    https://www.amazon.com/s?k=978-1435458864 - Mathematics for 3D Game Programming and Computer Graphics
    https://www.amazon.com/s?k=978-0321637635 - OpenGL Shading Language

    http://www.songho.ca/opengl/gl_projectionmatrix.html
    https://learnopengl.com/Advanced-Lighting/Shadows/Shadow-Mapping

## Contributing

Gitflow: feature branches off `develop`, PRs back to `develop`.

    git checkout -b feature/<name>
    ... make changes ...
    git pull origin develop
    git push
    ... open a PR to develop ...

Android device installs:

    adb tcpip 5556
    adb connect <device>:5556
    adb install <app>.apk