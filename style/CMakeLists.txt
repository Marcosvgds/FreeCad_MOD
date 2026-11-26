# SPDX-License-Identifier: LGPL-2.1-or-later
set(LUCENT_SOURCES
    src/LucentTheme.cpp
    src/LucentAnimator.cpp
    src/LucentStyle.cpp
)

# Static core, shared by the plugin and the gallery test app.
add_library(lucent_core STATIC ${LUCENT_SOURCES})
target_include_directories(lucent_core PUBLIC src)
target_link_libraries(lucent_core PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets)
set_target_properties(lucent_core PROPERTIES POSITION_INDEPENDENT_CODE ON AUTOMOC ON)

# The Qt style plugin. Qt looks for style plugins in "<plugin path>/styles".
add_library(lucentstyle MODULE src/LucentPlugin.cpp)
target_link_libraries(lucentstyle PRIVATE lucent_core)
set_target_properties(lucentstyle PROPERTIES
    AUTOMOC ON
    PREFIX ""
    LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/styles"
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins/styles")

install(TARGETS lucentstyle
    LIBRARY DESTINATION "LucentUI/plugins/styles"
    RUNTIME DESTINATION "LucentUI/plugins/styles")
