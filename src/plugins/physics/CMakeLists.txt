# SPDX-License-Identifier: BSD-2-Clause
add_library(libphysicsforms physicsitem.cpp physicsitem.hpp)
target_link_libraries(libphysicsforms libdrawygui)
generate_export_header(libphysicsforms BASE_NAME libphysicsforms)
set_target_properties(libphysicsforms PROPERTIES OUTPUT_NAME physicsforms VERSION ${DRAWY_LIB_VERSION} SOVERSION ${DRAWY_LIB_SOVERSION})
install(TARGETS libphysicsforms ${KDE_INSTALL_TARGETS_DEFAULT_ARGS} LIBRARY NAMELINK_SKIP)
kcoreaddons_add_plugin(physics_plugin INSTALL_NAMESPACE drawypluginforms)
target_sources(physics_plugin PRIVATE physicsplugin.cpp physicsplugin.hpp)
target_link_libraries(physics_plugin libphysicsforms)
if(BUILD_TESTING)
    ecm_add_test(autotests/physicsitemtest.cpp autotests/physicsitemtest.hpp TEST_NAME physicsitemtest
        LINK_LIBRARIES Qt::Test libphysicsforms)
endif()
