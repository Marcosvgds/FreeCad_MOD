# SPDX-License-Identifier: LGPL-2.1-or-later
cmake_minimum_required(VERSION 3.21)
project(LucentUI VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

# Build against the OLDEST Qt 6 you want to support: Qt plugins load into the same
# or a newer Qt 6 minor version, never an older one.
if(MSVC)
    # Qt 6.5 headers vs. recent MSVC: see style/src/msvc_stdext_compat.h
    add_compile_options("/FI${CMAKE_CURRENT_SOURCE_DIR}/style/src/msvc_stdext_compat.h")
endif()

find_package(Qt6 6.4 REQUIRED COMPONENTS Core Gui Widgets)

# The style draws with QPainter only and never calls OpenGL. Qt Gui still lists OpenGL
# in its link interface; drop it: on macOS, Qt 6.5 asks for the AGL framework, which
# current SDKs no longer ship, and on Linux it adds needless libGL dependencies.
if(NOT WIN32 AND TARGET WrapOpenGL::WrapOpenGL)
    set_property(TARGET WrapOpenGL::WrapOpenGL PROPERTY INTERFACE_LINK_LIBRARIES "")
endif()

option(LUCENT_BUILD_GALLERY "Build the widget gallery test application" ON)

add_subdirectory(style)
if(LUCENT_BUILD_GALLERY)
    add_subdirectory(tools/gallery)
endif()

# The FreeCAD addon (Python loader, fonts) is installed next to the plugin.
install(DIRECTORY addon/LucentUI/ DESTINATION "LucentUI"
    PATTERN "__pycache__" EXCLUDE)
