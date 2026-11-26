# SPDX-License-Identifier: LGPL-2.1-or-later
add_executable(lucent_gallery main.cpp)
target_link_libraries(lucent_gallery PRIVATE lucent_core)
set_target_properties(lucent_gallery PROPERTIES AUTOMOC ON)
