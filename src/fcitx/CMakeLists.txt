find_package(ECM REQUIRED 1.0.0)
list(APPEND CMAKE_MODULE_PATH ${ECM_MODULE_PATH})
find_package(Fcitx5Core 5.1.0 REQUIRED)
find_package(Fcitx5Utils REQUIRED)

include("${FCITX_INSTALL_CMAKECONFIG_DIR}/Fcitx5Utils/Fcitx5CompilerSettings.cmake")

add_fcitx5_addon(semoe semoeengine.cpp)
target_link_libraries(semoe PRIVATE Fcitx5::Core Fcitx5::Config semoe-core)
target_compile_definitions(semoe PRIVATE FCITX_GETTEXT_DOMAIN="fcitx5-hangul-semoe")
fcitx5_add_i18n_definition(TARGETS semoe)
install(TARGETS semoe DESTINATION "${CMAKE_INSTALL_LIBDIR}/fcitx5")

configure_file(semoe-addon.conf.in semoe-addon.conf @ONLY)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/semoe-addon.conf"
        RENAME semoe.conf DESTINATION "${FCITX_INSTALL_PKGDATADIR}/addon")
install(FILES semoe-im.conf
        RENAME semoe.conf DESTINATION "${FCITX_INSTALL_PKGDATADIR}/inputmethod")
install(FILES "${PROJECT_SOURCE_DIR}/data/semoe.layout"
        DESTINATION "${FCITX_INSTALL_PKGDATADIR}/semoe")

# Tests load the addon from here.
set_target_properties(semoe PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${PROJECT_BINARY_DIR}/bin")
