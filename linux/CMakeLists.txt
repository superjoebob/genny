cmake_minimum_required(VERSION 3.16)
project(GennyLinux C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(VSTGUI ${ROOT}/VSTGui/src/vstgui)
set(VSTSDK ${ROOT}/VSTGui/lib/vstsdk2.4)

# Shared helper for locating the runtime resource folder (used by VSTGUI and core)
add_library(genny-resources STATIC ${CMAKE_CURRENT_SOURCE_DIR}/GennyLinuxResources.cpp)
target_include_directories(genny-resources PUBLIC ${CMAKE_CURRENT_SOURCE_DIR})

find_package(PkgConfig REQUIRED)
pkg_check_modules(PKGS REQUIRED
    cairo pangocairo pango pangofc fontconfig freetype2
    x11 xcb xcb-aux xcb-cursor xcb-util xcb-keysyms xcb-xkb xkbcommon xkbcommon-x11 glib-2.0)

# ---------------------------------------------------------------------------
# VSTGUI 4.10 (Linux X11/Cairo backend, from the vendored copy)
# ---------------------------------------------------------------------------
set(VSTGUI_LINUX_SOURCES
    ${VSTGUI}/lib/platform/linux/cairobitmap.cpp
    ${VSTGUI}/lib/platform/linux/cairocontext.cpp
    ${VSTGUI}/lib/platform/linux/cairofont.cpp
    ${VSTGUI}/lib/platform/linux/cairogradient.cpp
    ${VSTGUI}/lib/platform/linux/cairopath.cpp
    ${VSTGUI}/lib/platform/linux/linuxfactory.cpp
    ${VSTGUI}/lib/platform/linux/linuxstring.cpp
    ${VSTGUI}/lib/platform/linux/x11dragging.cpp
    ${VSTGUI}/lib/platform/linux/x11fileselector.cpp
    ${VSTGUI}/lib/platform/linux/x11frame.cpp
    ${VSTGUI}/lib/platform/linux/x11platform.cpp
    ${VSTGUI}/lib/platform/linux/x11timer.cpp
    ${VSTGUI}/lib/platform/linux/x11utils.cpp
)

add_library(vstgui-linux STATIC
    ${VSTGUI}/vstgui.cpp
    ${VSTGUI}/plugin-bindings/aeffguieditor.cpp
    ${VSTGUI}/plugin-bindings/plugguieditor.cpp
    ${VSTGUI_LINUX_SOURCES}
)
target_include_directories(vstgui-linux PUBLIC
    ${VSTGUI}
    ${VSTSDK}
    ${ROOT}/Genny/src
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${PKGS_INCLUDE_DIRS}
)
target_compile_definitions(vstgui-linux PUBLIC
    LINUX=1
    VSTGUI_OPENGL_SUPPORT=0
    VSTGUI_ENABLE_DEPRECATED_METHODS=1
    __cdecl=
    __stdcall=
)
target_compile_options(vstgui-linux PRIVATE ${PKGS_CFLAGS_OTHER} -include limits -Wno-deprecated-declarations -Wno-unused-parameter -Wno-sign-compare -Wno-narrowing)
target_link_libraries(vstgui-linux PUBLIC genny-resources ${PKGS_LDFLAGS} dl)

# ---------------------------------------------------------------------------
# VST 2.4 SDK
# ---------------------------------------------------------------------------
add_library(vstsdk STATIC
    ${VSTSDK}/public.sdk/source/vst2.x/audioeffect.cpp
    ${VSTSDK}/public.sdk/source/vst2.x/audioeffectx.cpp
)
target_include_directories(vstsdk PUBLIC ${VSTSDK} ${VSTGUI})
target_compile_definitions(vstsdk PUBLIC __cdecl= __stdcall=)

# ---------------------------------------------------------------------------
# Genny sources
# ---------------------------------------------------------------------------
set(GENNY_SRC ${ROOT}/Genny/src)
set(GENNY_SOURCES
    ${GENNY_SRC}/base/VSTBase.cpp
    ${GENNY_SRC}/Genny2612.cpp
    ${GENNY_SRC}/GennyExtParam.cpp
    ${GENNY_SRC}/GennyLoaders.cpp
    ${GENNY_SRC}/GennyVST.cpp
    ${GENNY_SRC}/IndexBaron.cpp
    ${GENNY_SRC}/VST/VirtualInstrument.cpp
    ${GENNY_SRC}/YM2612/blip_buf.cpp
    ${GENNY_SRC}/YM2612/DrumSet.cpp
    ${GENNY_SRC}/YM2612/resampler/filterkit.c
    ${GENNY_SRC}/YM2612/resampler/Fir_Resampler.cpp
    ${GENNY_SRC}/YM2612/resampler/resample.c
    ${GENNY_SRC}/YM2612/resampler/resamplesubs.c
    ${GENNY_SRC}/YM2612/sn76489.cpp
    ${GENNY_SRC}/YM2612/SN76489Chip.cpp
    ${GENNY_SRC}/YM2612/sn76489_plusgx.cpp
    ${GENNY_SRC}/YM2612/VGMLogger.cpp
    ${GENNY_SRC}/YM2612/WaveData.cpp
    ${GENNY_SRC}/YM2612/YM2612.cpp
    ${GENNY_SRC}/YM2612/YM2612Processor.cpp
    ${GENNY_SRC}/YM2612/ym2612_new.cpp
    ${GENNY_SRC}/YM2612/ym3438.c
)
list(APPEND GENNY_SOURCES ${CMAKE_CURRENT_SOURCE_DIR}/GennyUi.cpp)
file(GLOB UI_SOURCES ${GENNY_SRC}/Interface/*.cpp)
file(GLOB GZIP_SOURCES ${GENNY_SRC}/gzip/*.c)
list(APPEND GENNY_SOURCES ${UI_SOURCES} ${GZIP_SOURCES})

add_library(genny-core STATIC ${GENNY_SOURCES})
target_include_directories(genny-core PUBLIC
    ${ROOT}/Genny
    ${GENNY_SRC}
    ${GENNY_SRC}/YM2612
    ${GENNY_SRC}/Interface
    ${GENNY_SRC}/VST
    ${VSTGUI}
    ${VSTSDK}
    ${ROOT}/Genny/src/YM2612/vgm2pre
    ${CMAKE_CURRENT_SOURCE_DIR}/compat
    ${CMAKE_CURRENT_SOURCE_DIR}
)
target_compile_definitions(genny-core PUBLIC
    BUILD_VST=1
    LINUX=1
    VSTGUI_OPENGL_SUPPORT=0
    VSTGUI_ENABLE_DEPRECATED_METHODS=1
    __cdecl=
    __stdcall=
)
target_compile_options(genny-core PRIVATE
    -Wno-deprecated-declarations -Wno-unused-parameter -Wno-sign-compare
    -Wno-narrowing -Wno-write-strings -Wno-unused-variable -Wno-unused-but-set-variable
    -Wno-switch -Wno-reorder -Wno-unknown-pragmas -Wno-format-security -Wno-format
    -Wno-bool-compare -Wno-class-memaccess -Wno-address -Wno-delete-non-virtual-dtor
)
target_compile_options(genny-core PRIVATE -g)
target_link_libraries(genny-core PUBLIC vstgui-linux vstsdk genny-resources)

# ---------------------------------------------------------------------------
# Plugin
# ---------------------------------------------------------------------------
add_library(Genny MODULE
    ${CMAKE_CURRENT_SOURCE_DIR}/vstplug_linux.cpp
)
set_target_properties(Genny PROPERTIES PREFIX "" OUTPUT_NAME "Genny" SUFFIX ".so")
target_link_libraries(Genny PRIVATE genny-core vstgui-linux vstsdk ${PKGS_LDFLAGS} dl pthread)
target_link_options(Genny PRIVATE -Wl,--no-undefined)
