cmake_minimum_required(VERSION 3.10)
set(CMAKE_MODULE_PATH ${CMAKE_MODULE_PATH} "${CMAKE_CURRENT_SOURCE_DIR}/cmake/")
set(BOREALIS_PATH ${CMAKE_CURRENT_SOURCE_DIR})
set(BOREALIS_SOURCE)
set(BOREALIS_SRC)
set(BOREALIS_INCLUDE)
set(BRLS_PLATFORM_LIBS)
set(BRLS_PLATFORM_OPTION)
if (NOT BRLS_RESOURCES_DIR)
    set(BRLS_RESOURCES_DIR ".")
endif ()

# fmt
if (USE_SYSTEM_FMT)
  find_package(fmt REQUIRED)
else()
  add_subdirectory(${BOREALIS_PATH}/lib/extern/fmt EXCLUDE_FROM_ALL)
endif()

# tweeny
if (USE_SYSTEM_TWEENY)
  find_package(Tweeny REQUIRED)
else()
  add_subdirectory(${BOREALIS_PATH}/lib/extern/tweeny EXCLUDE_FROM_ALL)
endif()

# yoga
add_subdirectory(${BOREALIS_PATH}/lib/extern/yoga/yoga EXCLUDE_FROM_ALL)
target_compile_options(yogacore PRIVATE -fvisibility=default -Wno-error)
if (NOT MSVC)
    target_compile_options(yogacore PRIVATE -frtti)
endif()

# opencc
if (BRLS_USE_OPENCC)
    list(APPEND BRLS_PLATFORM_LIBS libopencc)
    list(APPEND BOREALIS_INCLUDE ${BRLS_OPENCC_INCLUDE})
    list(APPEND BRLS_PLATFORM_OPTION -DOPENCC)
endif ()

# boost::filesystem
if (USE_BOOST_FILESYSTEM)
    find_package(Boost 1.44 REQUIRED COMPONENTS filesystem)
    if(Boost_FOUND)
        list(APPEND BRLS_PLATFORM_LIBS Boost::filesystem)
        list(APPEND BRLS_PLATFORM_OPTION -DUSE_BOOST_FILESYSTEM)
    endif()
elseif ((CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_LESS 9.1) OR
    (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND NOT WIN32) AND NOT PLATFORM_ANDROID AND NOT PLATFORM_PS4 AND NOT PLATFORM_WASM AND NOT EMSCRIPTEN)
    list(APPEND BRLS_PLATFORM_LIBS stdc++fs)
endif ()

# libromfs
if(USE_LIBROMFS)
    add_subdirectory(${BOREALIS_PATH}/lib/extern/libromfs EXCLUDE_FROM_ALL)
    list(APPEND BRLS_PLATFORM_LIBS ${LIBROMFS_LIBRARY})
endif()

# tinyxml2
if (USE_SYSTEM_TINYXML2)
    find_package(tinyxml2 REQUIRED COMPONENTS shared)

    list(APPEND BOREALIS_INCLUDE ${tinyxml2_INCLUDE_DIRS})
    list(APPEND BRLS_PLATFORM_LIBS tinyxml2::tinyxml2)
else()
    add_library(tinyxml2 ${BOREALIS_PATH}/lib/extern/tinyxml2/tinyxml2.cpp)
    target_include_directories(tinyxml2 PUBLIC ${BOREALIS_PATH}/include/borealis/extern/tinyxml2)
    list(APPEND BRLS_PLATFORM_LIBS tinyxml2)
endif()

# dbus
if (UNIX AND NOT APPLE AND NOT ANDROID AND NOT PLATFORM_WASM)
    find_package(DBus)
    list(APPEND BOREALIS_INCLUDE ${DBUS_INCLUDE_DIRS})
    list(APPEND BRLS_PLATFORM_LIBS ${DBUS_LIBRARIES})
endif ()

if(USE_SDL3)
    set(SDL_TEST_LIBRARY CACHE STRING "Build the SDL3_test library" OFF)
endif()

if (PLATFORM_DESKTOP)
    if (USE_SDL3)
        if (USE_SYSTEM_SDL3)
            find_package(SDL3 REQUIRED)
            message(STATUS "Find SDL3: ${SDL3_INCLUDE_DIR}, ${SDL3_LIBRARIES}")
            list(APPEND BRLS_PLATFORM_LIBS ${SDL3_LIBRARIES})
            list(APPEND BOREALIS_INCLUDE ${SDL3_INCLUDE_DIRS})
        else ()
            set(BUILD_SHARED_LIBS OFF)
            add_subdirectory(${BOREALIS_PATH}/lib/extern/SDL EXCLUDE_FROM_ALL)
            list(APPEND BRLS_PLATFORM_LIBS SDL3::SDL3-static)
        endif ()
        list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__)
        list(APPEND BOREALIS_SOURCE ${BOREALIS_PATH}/lib/platforms/sdl)
    else ()
        if (USE_SYSTEM_GLFW)
            find_package(glfw3 REQUIRED)
        else ()
            set(GLFW_BUILD_DOCS OFF)
            add_subdirectory(${BOREALIS_PATH}/lib/extern/glfw EXCLUDE_FROM_ALL)
        endif ()
        list(APPEND BRLS_PLATFORM_LIBS glfw)
        list(APPEND BRLS_PLATFORM_OPTION -D__GLFW__)
        list(APPEND BOREALIS_SOURCE ${BOREALIS_PATH}/lib/platforms/glfw)
    endif ()
    if (WIN32)
        if (BOREALIS_USE_D3D11)
            list(APPEND BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/driver/d3d11.cpp)
            list(APPEND BRLS_PLATFORM_LIBS d3d11)
            list(APPEND BRLS_PLATFORM_OPTION -D__ALLOW_TEARING__=1)
        endif ()
        if (MINGW)
            list(APPEND BRLS_PLATFORM_OPTION -DWINVER=0x0605)
        endif ()
        list(APPEND BRLS_PLATFORM_LIBS wlanapi iphlpapi ws2_32 winmm)
    elseif (APPLE)
        list(APPEND BRLS_PLATFORM_LIBS "-framework CoreWLAN" "-framework SystemConfiguration" "-framework Cocoa")
        list(APPEND BRLS_PLATFORM_LIBS "-framework IOKit" "-framework CoreFoundation" "-framework CoreGraphics")
        list(APPEND BRLS_PLATFORM_LIBS "-framework AppKit" "-framework Foundation" "-framework CoreServices" "-lobjc")
        if (BOREALIS_USE_METAL)
            list(APPEND BRLS_PLATFORM_LIBS "-framework Metal" "-framework QuartzCore")
        endif()
        list(APPEND BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/desktop/desktop_darwin.mm)
    endif ()
    list(APPEND BOREALIS_SOURCE ${BOREALIS_PATH}/lib/platforms/desktop)
    set(BRLS_PLATFORM_RESOURCES_PATH "\"${BRLS_RESOURCES_DIR}/resources/\"")
elseif (PLATFORM_PSV)
    if (USE_SYSTEM_SDL3)
        find_package(SDL3 REQUIRED)
    else ()
        set(BUILD_SHARED_LIBS OFF)
        set(VIDEO_VITA_PVR ON CACHE BOOL "")
        add_subdirectory(${BOREALIS_PATH}/lib/extern/SDL EXCLUDE_FROM_ALL)
    endif ()
    list(APPEND BOREALIS_SOURCE
            ${BOREALIS_PATH}/lib/platforms/psv
            ${BOREALIS_PATH}/lib/platforms/sdl
            ${BOREALIS_PATH}/lib/platforms/desktop)
    list(APPEND BRLS_PLATFORM_LIBS
            SDL3::SDL3-static
            libgpu_es4_ext_stub_weak
            libIMGEGL_stub_weak
            libGLESv2_stub_weak
            SceAVConfig_stub
            SceRegistryMgr_stub
            -Wl,--whole-archive -lpthread -Wl,--no-whole-archive
            )
    list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__ -D__PSV__ -DUSE_GLES2)
    set(BRLS_PLATFORM_RESOURCES_PATH "\"app0:resources/\"")
    set_target_properties(yogacore PROPERTIES POSITION_INDEPENDENT_CODE OFF)
elseif(PLATFORM_PS4)
    find_package(SDL3 REQUIRED)
    list(APPEND BOREALIS_SOURCE
            ${BOREALIS_PATH}/lib/platforms/sdl
            ${BOREALIS_PATH}/lib/platforms/desktop)
    file(GLOB_RECURSE PS4_PLATFORM_SRC "${BOREALIS_PATH}/lib/platforms/ps4/*.cpp")
    list(APPEND BOREALIS_SRC ${PS4_PLATFORM_SRC})
    list(APPEND BOREALIS_INCLUDE /opt/OpenOrbis-PS4-Toolchain/include)
    list(APPEND BRLS_PLATFORM_LIBS SDL3::SDL3-static SceNetCtl SceImeDialog SceCommonDialog)
    list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__ -DPS4 -DUSE_GLES2)
    if (LIBJBC)
        list(APPEND BRLS_PLATFORM_LIBS jbc)
        list(APPEND BRLS_PLATFORM_OPTION -DUSE_JBC)
        set(BRLS_PLATFORM_RESOURCES_PATH "\"/mnt/sandbox/${PSN_TITLE_ID}_000/app0/resources/\"")
    else ()
        set(BRLS_PLATFORM_RESOURCES_PATH "\"/app0/resources/\"")
    endif ()
elseif(PLATFORM_ANDROID)
    find_library(SDL3 NAMES SDL3-shared)
    list(APPEND BOREALIS_SOURCE
            ${BOREALIS_PATH}/lib/platforms/sdl
            ${BOREALIS_PATH}/lib/platforms/desktop
            ${BOREALIS_PATH}/lib/platforms/android)
    list(APPEND BRLS_PLATFORM_LIBS SDL3-shared android)
    list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__ -DANDROID)
elseif(PLATFORM_IOS OR PLATFORM_TVOS)
    set(BUILD_SHARED_LIBS OFF)
    add_subdirectory(${BOREALIS_PATH}/lib/extern/SDL)
    find_library(SDL3 NAMES SDL3-static)
    list(APPEND BOREALIS_SOURCE
            ${BOREALIS_PATH}/lib/platforms/sdl
            ${BOREALIS_PATH}/lib/platforms/desktop)
    list(APPEND BRLS_PLATFORM_LIBS SDL3-static)
    list(APPEND BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/desktop/ios_darwin.mm)

    if(PLATFORM_IOS)
        list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__ -DIOS -DUSE_GLES3)
        target_include_directories(SDL3-static PRIVATE ${BOREALIS_PATH}/lib/extern/angle/ios/MetalANGLE.framework/Headers)
    elseif(PLATFORM_TVOS)
        list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__ -DTVOS -DUSE_GLES3)
        target_include_directories(SDL3-static PRIVATE ${BOREALIS_PATH}/lib/extern/angle/tvos/MetalANGLE.framework/Headers)
    endif()
elseif(PLATFORM_WASM)
    # Build SDL3 from source for Emscripten
    set(BUILD_SHARED_LIBS OFF)
    set(SDL_SHARED OFF CACHE BOOL "" FORCE)
    set(SDL_STATIC ON CACHE BOOL "" FORCE)
    add_subdirectory(${BOREALIS_PATH}/lib/extern/SDL EXCLUDE_FROM_ALL)
    list(APPEND BOREALIS_SOURCE
            ${BOREALIS_PATH}/lib/platforms/sdl
            ${BOREALIS_PATH}/lib/platforms/desktop)
    list(APPEND BRLS_PLATFORM_LIBS SDL3::SDL3-static)
    list(APPEND BRLS_PLATFORM_OPTION -D__SDL3__ -DUSE_GLES3 -D__EMSCRIPTEN__)
    set(BRLS_PLATFORM_RESOURCES_PATH "\"/resources/\"")
elseif(PLATFORM_SWITCH)
    list(APPEND BOREALIS_SOURCE
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/archive
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/bfgrp
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/bfsar
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/bfwar
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/bfwav
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/bfwsd
            ${BOREALIS_PATH}/lib/extern/switch-libpulsar/src/player
            )
    file(GLOB_RECURSE SWITCH_PLATFORM_SRC "${BOREALIS_PATH}/lib/platforms/switch/*.cpp")
    list(APPEND BOREALIS_SRC ${SWITCH_PLATFORM_SRC})
    list(APPEND BOREALIS_INCLUDE ${BOREALIS_PATH}/lib/extern/switch-libpulsar/include)
    list(APPEND BRLS_PLATFORM_OPTION $<$<COMPILE_LANGUAGE:CXX>:-Wno-volatile> -DHAVE_LIBNX -DSWITCH -D__SWITCH__ -DSTBI_NO_THREAD_LOCALS)
    find_package(PkgConfig REQUIRED)

    if (BOREALIS_USE_DEKO3D)
        list(APPEND BRLS_PLATFORM_LIBS deko3d nx m)
    elseif (USE_SDL3)
        find_package(SDL3 REQUIRED)
        list(REMOVE_ITEM BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/switch/switch_video.cpp)
        list(APPEND BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/sdl/sdl_video.cpp)
        list(APPEND BRLS_PLATFORM_LIBS ${SDL3_LIBRARIES} EGL glapi drm_nouveau nx m)
    else ()
        list(REMOVE_ITEM BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/switch/switch_video.cpp)
        list(APPEND BOREALIS_SRC ${BOREALIS_PATH}/lib/platforms/glfw/glfw_video.cpp)
        list(APPEND BRLS_PLATFORM_LIBS glfw3 EGL glapi drm_nouveau nx m)
    endif ()
    set(BRLS_PLATFORM_RESOURCES_PATH "\"romfs:/\"")
else ()
    message(FATAL_ERROR "Please set build target. Example: -DPLATFORM_DESKTOP=ON or -DPLATFORM_SWITCH=ON")
endif ()

# vulkan (volk meta-loader)
if (BOREALIS_USE_VULKAN)
    set(VOLK_PULL_IN_VULKAN OFF CACHE BOOL "" FORCE)
    if (PLATFORM_ANDROID)
        set(VOLK_STATIC_DEFINES VK_USE_PLATFORM_ANDROID_KHR CACHE STRING "" FORCE)
    endif ()
    set(VOLK_INSTALL OFF CACHE BOOL "" FORCE)
    add_subdirectory(${BOREALIS_PATH}/lib/extern/volk EXCLUDE_FROM_ALL)
    target_include_directories(volk PUBLIC ${BOREALIS_PATH}/lib/extern/Vulkan-Headers/include)
    list(APPEND BOREALIS_SRC
        ${BOREALIS_PATH}/lib/platforms/driver/vulkan.cpp)
    list(APPEND BOREALIS_INCLUDE
        ${BOREALIS_PATH}/lib/extern/Vulkan-Headers/include
        ${BOREALIS_PATH}/lib/extern/nanovg/shaders/vulkan)
    list(APPEND BRLS_PLATFORM_LIBS volk::volk)
endif ()

# borealis c/cpp source
list(APPEND BOREALIS_INCLUDE
        ${BOREALIS_PATH}/include
        ${BOREALIS_PATH}/include/borealis/extern
        )
list(APPEND BOREALIS_SOURCE
        ${BOREALIS_PATH}/lib/core
        ${BOREALIS_PATH}/lib/core/touch
        ${BOREALIS_PATH}/lib/views
        ${BOREALIS_PATH}/lib/views/cells
        ${BOREALIS_PATH}/lib/views/widgets
        ${BOREALIS_PATH}/lib/extern/glad
        ${BOREALIS_PATH}/lib/extern/libretro-common/compat
        ${BOREALIS_PATH}/lib/extern/libretro-common/encodings
        ${BOREALIS_PATH}/lib/extern/libretro-common/features
        )
if (PLATFORM_PSV OR PLATFORM_PS4 OR PLATFORM_WASM OR BOREALIS_USE_VULKAN)
        list(REMOVE_ITEM BOREALIS_SOURCE ${BOREALIS_PATH}/lib/extern/glad)
endif ()

# nanovg — use upstream CMakeLists with backend-specific options
set(NANOVG_FONTSTASH_STREAM ${BRLS_FONTSTASH_STREAM} CACHE BOOL "" FORCE)
if (PLATFORM_SWITCH AND BOREALIS_USE_DEKO3D)
    set(NANOVG_PLATFORM_DEKO3D ON CACHE BOOL "" FORCE)
endif ()
if (BOREALIS_USE_METAL)
    set(NANOVG_PLATFORM_METAL ON CACHE BOOL "" FORCE)
endif ()
if (PLATFORM_PS4)
    set(NANOVG_PLATFORM_PS4 ON CACHE BOOL "" FORCE)
endif ()
add_subdirectory(${BOREALIS_PATH}/lib/extern/nanovg EXCLUDE_FROM_ALL)
add_subdirectory(${BOREALIS_PATH}/lib/extern/nanosvg EXCLUDE_FROM_ALL)
target_include_directories(nanosvg PUBLIC $<BUILD_INTERFACE:${BOREALIS_PATH}/lib/extern/nanosvg/src>)
target_include_directories(nanosvgrast PUBLIC $<BUILD_INTERFACE:${BOREALIS_PATH}/lib/extern/nanosvg/src>)
if(BRLS_FONTSTASH_STREAM)
    message(STATUS "borealis fontstash use stream")
endif()
message(STATUS "BOREALIS_SOURCE: ${BOREALIS_SOURCE}")

foreach (lib ${BOREALIS_SOURCE})
    file(GLOB_RECURSE TEMP_SRC "${lib}/*.cpp" "${lib}/*.c")
    list(APPEND BOREALIS_SRC ${TEMP_SRC})
endforeach (lib)

if (PLATFORM_IOS OR PLATFORM_TVOS)
    list(REMOVE_ITEM BOREALIS_SRC
        ${BOREALIS_PATH}/lib/platforms/desktop/desktop_winrt.cpp
        ${BOREALIS_PATH}/lib/platforms/desktop/steam_deck.cpp)
endif ()

# borealis 图形 driver
set(BOREALIS_DRIVER BOREALIS_USE_OPENGL)
if (BOREALIS_USE_METAL)
    set(BOREALIS_DRIVER BOREALIS_USE_METAL)
elseif (BOREALIS_USE_D3D11)
    set(BOREALIS_DRIVER BOREALIS_USE_D3D11)
elseif (BOREALIS_USE_VULKAN)
    set(BOREALIS_DRIVER BOREALIS_USE_VULKAN)
elseif (BOREALIS_USE_DEKO3D)
    set(BOREALIS_DRIVER BOREALIS_USE_DEKO3D)
endif ()
list(APPEND BRLS_PLATFORM_OPTION -D${BOREALIS_DRIVER})
message(STATUS "borealis driver ${BOREALIS_DRIVER}")

# borealis Library
add_library(borealis STATIC ${BOREALIS_SRC})
set_target_properties(borealis PROPERTIES
        CXX_STANDARD 20
        UNITY_BUILD ${BRLS_UNITY_BUILD}
)
set_source_files_properties(${BOREALIS_PATH}/lib/platforms/desktop/desktop_darwin.mm PROPERTIES
        SKIP_UNITY_BUILD_INCLUSION ON)
target_include_directories(borealis PUBLIC ${BOREALIS_INCLUDE})
target_link_libraries(borealis fmt tweeny yogacore nanovg nanosvg nanosvgrast ${BRLS_PLATFORM_LIBS})
target_compile_options(borealis PUBLIC
        -DBRLS_RESOURCES=${BRLS_PLATFORM_RESOURCES_PATH}
        -ffunction-sections
        -fdata-sections
        ${BRLS_PLATFORM_OPTION}
        )
