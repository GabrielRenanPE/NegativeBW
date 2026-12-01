# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.25)
project(NegativeBW VERSION 0.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.30 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
include(KDEInstallDirs6)
find_package(Qt6 REQUIRED COMPONENTS DBus Gui Quick Widgets)
find_package(KWin 6.8.3 REQUIRED)

add_library(contrastcursor MODULE contrastcursor.cpp)
target_link_libraries(contrastcursor PRIVATE KWin::kwin)
set_target_properties(contrastcursor PROPERTIES PREFIX "")
set_property(TARGET contrastcursor APPEND PROPERTY AUTOMOC_MACRO_NAMES
    KWIN_EFFECT_FACTORY_SUPPORTED)

install(TARGETS contrastcursor
    LIBRARY DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/kwin/effects/plugins")
