# SPDX-License-Identifier: GPL-2.0-or-later
cmake_minimum_required(VERSION 3.25)
project(NegativeBW VERSION 0.3.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)

find_package(ECM 6.30 REQUIRED NO_MODULE)
list(APPEND CMAKE_MODULE_PATH "${ECM_MODULE_PATH}")
include(KDEInstallDirs6)
find_package(Qt6 REQUIRED COMPONENTS DBus Gui Quick Widgets)
find_package(KWin 6.8.3 REQUIRED)
find_package(KF6Config REQUIRED)
find_package(KF6KCMUtils REQUIRED)

message(STATUS "NegativeBW will build for KWin ${KWin_VERSION}")

add_library(contrastcursor MODULE contrastcursor.cpp)
target_link_libraries(contrastcursor PRIVATE KWin::kwin KF6::ConfigGui)
target_include_directories(contrastcursor PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
kconfig_add_kcfg_files(contrastcursor contrastcursorconfig.kcfgc)
set_target_properties(contrastcursor PROPERTIES PREFIX "")
set_property(TARGET contrastcursor APPEND PROPERTY AUTOMOC_MACRO_NAMES
    KWIN_EFFECT_FACTORY_SUPPORTED)

add_library(kwin_contrastcursor_config MODULE contrastcursor_kcm.cpp)
target_link_libraries(kwin_contrastcursor_config PRIVATE
    KF6::ConfigGui KF6::CoreAddons KF6::KCMUtils Qt6::DBus Qt6::Widgets)
target_include_directories(kwin_contrastcursor_config PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
kconfig_add_kcfg_files(kwin_contrastcursor_config contrastcursorconfig.kcfgc)
set_target_properties(kwin_contrastcursor_config PROPERTIES PREFIX "")

install(TARGETS contrastcursor
    LIBRARY DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/kwin/effects/plugins")
install(TARGETS kwin_contrastcursor_config
    LIBRARY DESTINATION "${KDE_INSTALL_QTPLUGINDIR}/kwin/effects/configs")
