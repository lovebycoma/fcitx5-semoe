# Only fcitx5's own macros are used, so extra-cmake-modules is optional.
find_package(ECM 1.0.0 QUIET)
if (ECM_FOUND)
    list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
endif()
find_package(Fcitx5Core 5.1.0 REQUIRED)
find_package(Fcitx5Utils REQUIRED)

include("${FCITX_INSTALL_CMAKECONFIG_DIR}/Fcitx5Utils/Fcitx5CompilerSettings.cmake")

if (COMMAND add_fcitx5_addon)
    add_fcitx5_addon(semoe semoeengine.cpp)
else()
    # fcitx5 before 5.1.13 (Ubuntu 24.04, Debian 13, OpenBSD)
    add_library(semoe MODULE semoeengine.cpp)
endif()
target_link_libraries(semoe PRIVATE Fcitx5::Core Fcitx5::Config semoe-core)
target_compile_definitions(semoe PRIVATE FCITX_GETTEXT_DOMAIN="fcitx5-semoe")
fcitx5_add_i18n_definition(TARGETS semoe)

# A per-user install (install.sh) puts the library and the data in the home
# directory. Empty means fcitx5's own directories.
set(SEMOE_ADDON_DIR "" CACHE PATH "Install directory for libsemoe.so")
set(SEMOE_DATA_DIR "" CACHE PATH "fcitx5 data directory to install into")
if (SEMOE_ADDON_DIR)
    set(_addon_dir "${SEMOE_ADDON_DIR}")
    # fcitx5 finds an addon outside its own directory by absolute path.
    set(SEMOE_ADDON_LIBRARY "${SEMOE_ADDON_DIR}/libsemoe")
else()
    set(_addon_dir "${CMAKE_INSTALL_LIBDIR}/fcitx5")
    set(SEMOE_ADDON_LIBRARY "libsemoe")
endif()
if (SEMOE_DATA_DIR)
    set(_data_dir "${SEMOE_DATA_DIR}")
else()
    set(_data_dir "${FCITX_INSTALL_PKGDATADIR}")
endif()
install(TARGETS semoe DESTINATION "${_addon_dir}")

configure_file(semoe-addon.conf.in semoe-addon.conf @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/semoe-addon.conf"
        RENAME semoe.conf DESTINATION "${_data_dir}/addon")
install(FILES semoe-im.conf
        RENAME semoe.conf DESTINATION "${_data_dir}/inputmethod")
install(FILES "${PROJECT_SOURCE_DIR}/data/semoe.layout"
        DESTINATION "${_data_dir}/semoe")

# Tests load the addon from here.
set_target_properties(semoe PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
