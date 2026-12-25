
cmake_minimum_required(VERSION 3.16)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

project(framework)

# Always include these directories
file(GLOB_RECURSE ENGINE_SOURCES
    src/engine/platform/interfaces/*.cpp
    src/engine/platform/interfaces/*.h
    src/engine/platform/interfaces/*.hpp
    src/engine/types/**/*.cpp
    src/engine/types/**/*.h
    src/engine/types/**/*.hpp
    src/engine/utilities/*.cpp
    src/engine/utilities/*.h
    src/engine/utilities/*.hpp
)

# Platform-specific sources
set(CLIENT_SOURCES)
set(PLATFORM_SOURCES)
set(DEPENDENCY_SOURCES)
set(TEST_SOURCES)  # Empty for library build

if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    file(GLOB_RECURSE CLIENT_SOURCES
        src/client/windows-client.Executable/*.cpp
        src/client/windows-client.Executable/*.h
        src/client/windows-client.Executable/*.hpp
    )
    # Exclude main.cpp - it will be compiled into the executable instead
    list(REMOVE_ITEM CLIENT_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/src/client/windows-client.Executable/main.cpp)
    file(GLOB PLATFORM_SOURCES
        src/engine/platform/implementations/universal.cpp
        src/engine/platform/implementations/universal.hpp
        src/engine/platform/implementations/opengl.cpp
        src/engine/platform/implementations/opengl.hpp
        src/engine/platform/implementations/openal.cpp
        src/engine/platform/implementations/openal.hpp
        src/engine/platform/implementations/windows.cpp
        src/engine/platform/implementations/windows.hpp
    )
    file(GLOB DEPENDENCY_SOURCES
        deps/lodepng/lodepng.cpp
        deps/lodepng/lodepng.h
        deps/pugixml/src/pugiconfig.cpp
        deps/pugixml/src/pugixml.cpp
        deps/pugixml/src/pugixml.hpp
        deps/miniz-2.2.0/miniz.c
        deps/miniz-2.2.0/miniz.h
    )
    # engine.hpp instantiates the googletest platform implementation through
    # inline factory globals in every translation unit, so the gtest runtime
    # must be part of the library itself for consumers to link. The test
    # sources themselves stay out of the library; test executables compile
    # them (and may compile their own copy of gtest-all.cc instead).
    list(APPEND DEPENDENCY_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/deps/gtest/gtest-all.cc)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    file(GLOB_RECURSE CLIENT_SOURCES
        src/client/macos-client.Executable/*.m
        src/client/macos-client.Executable/*.mm
        src/client/macos-client.Executable/*.h
        src/client/macos-client.Executable/*.hpp
    )
    # Exclude the consumer-side entry point - main.m and AppDelegate.mm
    # import the consumer's application.hpp (which defines the app class),
    # so they are compiled into the consumer executable instead. Same
    # pattern as the Windows main.cpp exclusion above.
    list(REMOVE_ITEM CLIENT_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/client/macos-client.Executable/main.m
        ${CMAKE_CURRENT_SOURCE_DIR}/src/client/macos-client.Executable/AppDelegate.mm
    )
    file(GLOB PLATFORM_SOURCES
        src/engine/platform/implementations/universal.cpp
        src/engine/platform/implementations/universal.hpp
        src/engine/platform/implementations/opengl.cpp
        src/engine/platform/implementations/opengl.hpp
        src/engine/platform/implementations/openal.cpp
        src/engine/platform/implementations/openal.hpp
        src/engine/platform/implementations/posix.cpp
        src/engine/platform/implementations/posix.hpp
        src/engine/platform/implementations/macos.cpp
        src/engine/platform/implementations/macos.hpp
    )
    file(GLOB DEPENDENCY_SOURCES
        deps/lodepng/lodepng.cpp
        deps/lodepng/lodepng.h
        deps/pugixml/src/pugiconfig.cpp
        deps/pugixml/src/pugixml.cpp
        deps/pugixml/src/pugixml.hpp
        deps/miniz-2.2.0/miniz.c
        deps/miniz-2.2.0/miniz.h
    )
    # Google Test and test sources for macOS
    file(GLOB TEST_SOURCES
        deps/gtest/gtest-all.cc
        src/engine/test_assets.cpp
        src/engine/test_entity.cpp
        src/engine/tests/test_filesystem.cpp
        src/engine/tests/test_format.cpp
        src/engine/tests/test_input.cpp
        src/engine/tests/test_render.cpp
        src/engine/tests/test_render_extended.cpp
        src/engine/tests/test_spatial.cpp
        src/engine/tests/test_utilities.cpp
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
    file(GLOB_RECURSE CLIENT_SOURCES
        src/client/android-client.NativeActivity/*.cpp
        src/client/android-client.NativeActivity/*.c
        src/client/android-client.NativeActivity/*.h
        src/client/android-client.NativeActivity/*.hpp
    )
    file(GLOB PLATFORM_SOURCES
        src/engine/platform/implementations/universal.cpp
        src/engine/platform/implementations/universal.hpp
        src/engine/platform/implementations/opengl.cpp
        src/engine/platform/implementations/opengl.hpp
        src/engine/platform/implementations/opensl.cpp
        src/engine/platform/implementations/opensl.hpp
        src/engine/platform/implementations/android.cpp
        src/engine/platform/implementations/android.hpp
    )
    file(GLOB DEPENDENCY_SOURCES
        deps/lodepng/lodepng.cpp
        deps/lodepng/lodepng.h
        deps/pugixml/src/pugiconfig.cpp
        deps/pugixml/src/pugixml.cpp
        deps/pugixml/src/pugixml.hpp
        deps/miniz-2.2.0/miniz.c
        deps/miniz-2.2.0/miniz.h
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    file(GLOB_RECURSE CLIENT_SOURCES
        src/client/ios-client.Application/*.m
        src/client/ios-client.Application/*.mm
        src/client/ios-client.Application/*.h
        src/client/ios-client.Application/*.hpp
    )
    # Exclude the consumer-side app delegate - it imports the consumer's
    # application.hpp (which defines the app class), so it is compiled into
    # the consumer executable instead. Same pattern as the Windows main.cpp
    # exclusion above.
    list(REMOVE_ITEM CLIENT_SOURCES
        ${CMAKE_CURRENT_SOURCE_DIR}/src/client/ios-client.Application/AppDelegate.mm
    )
    file(GLOB PLATFORM_SOURCES
        src/engine/platform/implementations/universal.cpp
        src/engine/platform/implementations/universal.hpp
        src/engine/platform/implementations/opengl.cpp
        src/engine/platform/implementations/opengl.hpp
        src/engine/platform/implementations/openal.cpp
        src/engine/platform/implementations/openal.hpp
        src/engine/platform/implementations/posix.cpp
        src/engine/platform/implementations/posix.hpp
        src/engine/platform/implementations/ios.cpp
        src/engine/platform/implementations/ios.hpp
    )
    file(GLOB DEPENDENCY_SOURCES
        deps/lodepng/lodepng.cpp
        deps/lodepng/lodepng.h
        deps/pugixml/src/pugiconfig.cpp
        deps/pugixml/src/pugixml.cpp
        deps/pugixml/src/pugixml.hpp
        deps/miniz-2.2.0/miniz.c
        deps/miniz-2.2.0/miniz.h
    )
    # Google Test and test sources for iOS
    file(GLOB TEST_SOURCES
        deps/gtest/gtest-all.cc
        src/engine/test_assets.cpp
        src/engine/test_entity.cpp
        src/engine/tests/test_filesystem.cpp
        src/engine/tests/test_format.cpp
        src/engine/tests/test_input.cpp
        src/engine/tests/test_render.cpp
        src/engine/tests/test_render_extended.cpp
        src/engine/tests/test_spatial.cpp
        src/engine/tests/test_utilities.cpp
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    file(GLOB_RECURSE CLIENT_SOURCES
        src/client/emscripten-client.Application/main.cpp
    )
    file(GLOB PLATFORM_SOURCES
        src/engine/platform/implementations/universal.cpp
        src/engine/platform/implementations/universal.hpp
        src/engine/platform/implementations/opengl.cpp
        src/engine/platform/implementations/opengl.hpp
        src/engine/platform/implementations/openal.cpp
        src/engine/platform/implementations/openal.hpp
        src/engine/platform/implementations/posix.cpp
        src/engine/platform/implementations/posix.hpp
        src/engine/platform/implementations/emscripten.cpp
        src/engine/platform/implementations/emscripten.hpp
    )
    file(GLOB DEPENDENCY_SOURCES
        deps/lodepng/lodepng.cpp
        deps/lodepng/lodepng.h
        deps/pugixml/src/pugiconfig.cpp
        deps/pugixml/src/pugixml.cpp
        deps/pugixml/src/pugixml.hpp
        deps/miniz-2.2.0/miniz.c
        deps/miniz-2.2.0/miniz.h
    )
else()
    message(FATAL_ERROR "Unsupported platform: ${CMAKE_SYSTEM_NAME}")
endif()

# Add all sources together
set(FRAMEWORK_SOURCES
    ${ENGINE_SOURCES}
    ${CLIENT_SOURCES}
    ${PLATFORM_SOURCES}
    ${DEPENDENCY_SOURCES}
    ${TEST_SOURCES}
)

add_library(framework STATIC ${FRAMEWORK_SOURCES})

# Add OpenGL include directories (if found). iOS uses OpenGLES or Metal,
# not desktop OpenGL, so skip the desktop OpenGL search there.
if(NOT CMAKE_SYSTEM_NAME STREQUAL "Emscripten" AND NOT CMAKE_SYSTEM_NAME STREQUAL "iOS")
    find_package(OpenGL REQUIRED)
    if(OPENGL_FOUND)
        target_include_directories(framework PRIVATE ${OPENGL_INCLUDE_DIR})
    endif()
endif()

# Platform-specific dependencies and settings
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
    target_compile_definitions(framework PUBLIC
        UNICODE
        _UNICODE
        _CRT_SECURE_NO_WARNINGS
    )
    # Engine public headers include <GL/glew.h> and <AL/*.h>, so these
    # vendored include paths must be exposed to consumers as well.
    target_include_directories(framework PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/packages/GLEW-static.2.1.0.3/build/native/include>
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/packages/OpenAL.Soft.1.19.1/sources>
        $<INSTALL_INTERFACE:include/vendor/GLEW>
        $<INSTALL_INTERFACE:include/vendor/OpenAL>
    )
    target_include_directories(framework PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/packages/zlib_native.1.2.11/build/native/include
        ${CMAKE_CURRENT_SOURCE_DIR}/src/client/windows-client.Executable
    )
    target_link_libraries(framework PUBLIC
        opengl32
        xinput
        ws2_32
        rpcrt4
    )
    # NOTE: do NOT link the vendored .lib files here, even PRIVATEly: for a
    # static library CMake leaks private link items into the exported
    # INTERFACE_LINK_LIBRARIES, and their absolute build-tree paths cannot be
    # exported. Consumers get the package-installed copies instead (the vcpkg
    # portfile appends ${_IMPORT_PREFIX}/lib/*.lib to the exported target;
    # in-repo test executables link them explicitly below).
elseif(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    target_compile_definitions(framework PUBLIC
        GL_SILENCE_DEPRECATION=1
        DEBUG=1
    )
    target_link_libraries(framework PRIVATE
        "-framework Cocoa"
        "-framework OpenGL"
        "-framework OpenAL"
    )
    # Enable Objective-C ARC for .mm files
    set_source_files_properties(${CLIENT_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_include_directories(framework PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/client/macos-client.Executable
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
    target_compile_definitions(framework PUBLIC
        GLES_SILENCE_DEPRECATION=1
        DEBUG=1
    )
    target_link_libraries(framework PRIVATE
        "-framework CoreFoundation"
        "-framework OpenGLES"
        "-framework OpenAL"
        "-framework GLKit"
    )
    # Enable Objective-C ARC for .mm files
    set_source_files_properties(${CLIENT_SOURCES} PROPERTIES COMPILE_FLAGS "-fobjc-arc")
    target_include_directories(framework PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/client/ios-client.Application
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Android")
    target_compile_definitions(framework PUBLIC
        __ANDROID__
        __ANDROID_API__=26
        _FILE_OFFSET_BITS=64
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Emscripten")
    # Emscripten-specific settings are handled in DemoCon/CMakeLists.txt
endif()

# Optionally, set include directories
target_include_directories(framework PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/src/engine>
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/deps>
    $<INSTALL_INTERFACE:include/engine>
    $<INSTALL_INTERFACE:include>
    # deps are installed under include/, so <gtest/gtest.h> etc. resolve
    # from include/deps for consumers building test executables.
    $<INSTALL_INTERFACE:include/deps>
)

set_target_properties(framework PROPERTIES LINKER_LANGUAGE CXX)

if(CMAKE_SYSTEM_NAME STREQUAL "Windows" AND NOT VCPKG_TOOLCHAIN)
    # Google Test and test sources for Windows
    file(GLOB TEST_SOURCES
        deps/gtest/gtest-all.cc
        src/engine/test_assets.cpp
        src/engine/test_entity.cpp
        src/engine/tests/test_filesystem.cpp
        src/engine/tests/test_format.cpp
        src/engine/tests/test_input.cpp
        src/engine/tests/test_render.cpp
        src/engine/tests/test_render_extended.cpp
        src/engine/tests/test_spatial.cpp
        src/engine/tests/test_utilities.cpp
    )
    add_executable(framework-tests
        src/client/windows-client.Tests/tests-main.cpp
        ${TEST_SOURCES}
    )
    target_link_libraries(framework-tests PRIVATE
        framework
        # Vendored static libs the engine needs at link time (Release builds
        # of these link cleanly into both Debug and Release executables).
        ${CMAKE_CURRENT_SOURCE_DIR}/packages/OpenAL.Soft.1.19.1/runtimes/win-x64/native/OpenAL32.lib
        ${CMAKE_CURRENT_SOURCE_DIR}/packages/zlib_native.1.2.11/build/native/lib/x64/Release/zlib.lib
        ${CMAKE_CURRENT_SOURCE_DIR}/packages/GLEW-static.2.1.0.3/build/native/lib/x64/Release/glew32s.lib
    )
    target_include_directories(framework-tests PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src/engine
        ${CMAKE_CURRENT_SOURCE_DIR}/deps
    )
    
    # Copy test data to build directory
    add_custom_command(TARGET framework-tests POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_BINARY_DIR}/framework/tests/data"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/data"
            "${CMAKE_BINARY_DIR}/framework/tests/data"
    )
endif()

# Install rules for library distribution
install(TARGETS framework
    EXPORT frameworkTargets
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
)

install(DIRECTORY src/engine/ DESTINATION include/engine)
install(DIRECTORY deps/ DESTINATION include/deps
    PATTERN "emsdk" EXCLUDE
    PATTERN ".git" EXCLUDE
)

# Apple client entry-point sources for consumers building executables.
# The excluded entry points (macOS main.m/AppDelegate.mm, iOS AppDelegate.mm)
# import the consumer's application.hpp, so consumers need the sources plus
# their sibling headers.
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
  install(DIRECTORY src/client/macos-client.Executable/
      DESTINATION src/client/macos-client.Executable
  )
elseif(CMAKE_SYSTEM_NAME STREQUAL "iOS")
  install(DIRECTORY src/client/ios-client.Application/
      DESTINATION src/client/ios-client.Application
  )
endif()

# Install test sources for consumers to build their own test executables
if(CMAKE_SYSTEM_NAME STREQUAL "Windows")
  # Vendored dependency headers (needed by engine public headers)
  install(DIRECTORY packages/GLEW-static.2.1.0.3/build/native/include/
      DESTINATION include/vendor/GLEW
  )
  install(DIRECTORY packages/OpenAL.Soft.1.19.1/sources/
      DESTINATION include/vendor/OpenAL
  )
  # Vendored static/import libraries (framework is a static lib, so
  # consumers must link these too) plus the OpenAL runtime DLL.
  install(FILES
      packages/OpenAL.Soft.1.19.1/runtimes/win-x64/native/OpenAL32.lib
      packages/zlib_native.1.2.11/build/native/lib/x64/Release/zlib.lib
      packages/GLEW-static.2.1.0.3/build/native/lib/x64/Release/glew32s.lib
      DESTINATION lib
  )
  install(FILES
      packages/OpenAL.Soft.1.19.1/runtimes/win-x64/native/OpenAL32.dll
      DESTINATION bin
  )
  # Windows client entry point sources for consumers building executables
  install(DIRECTORY src/client/windows-client.Executable/
      DESTINATION src/client/windows-client.Executable
      PATTERN "*.vcxproj*" EXCLUDE
      PATTERN "packages.config" EXCLUDE
  )
    install(FILES 
        src/client/windows-client.Tests/tests-main.cpp
        DESTINATION src/tests
    )
    install(DIRECTORY src/engine/tests/ DESTINATION src/tests/engine)
    install(FILES
        src/engine/test_assets.cpp
        src/engine/test_entity.cpp
        DESTINATION src/tests/engine
    )
    install(DIRECTORY tests/data/ DESTINATION tests/data)
endif()

# Export CMake config for find_package()
include(CMakePackageConfigHelpers)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfigVersion.cmake"
    VERSION 1.0.0
    COMPATIBILITY SameMajorVersion
)

install(EXPORT frameworkTargets
    FILE frameworkTargets.cmake
    NAMESPACE framework::
    DESTINATION lib/cmake/framework
)

configure_package_config_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/cmake/frameworkConfig.cmake.in"
    "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfig.cmake"
    INSTALL_DESTINATION lib/cmake/framework
)

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/frameworkConfigVersion.cmake"
    DESTINATION lib/cmake/framework
)





