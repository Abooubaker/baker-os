cmake_minimum_required(VERSION 3.21)
project(bakercalc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick QuickControls2 DBus Test)

# Everything but main.cpp, shared by the app and the tests, so each source
# compiles once and a new file in src/ needs no line here.
file(GLOB bakercalc_sources CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM bakercalc_sources ${CMAKE_SOURCE_DIR}/src/main.cpp)
add_library(bakercalc_core STATIC ${bakercalc_sources})
target_include_directories(bakercalc_core PUBLIC src)
target_link_libraries(bakercalc_core PUBLIC
  Qt6::Core Qt6::Gui Qt6::Network Qt6::Qml Qt6::Quick Qt6::QuickControls2 Qt6::DBus)
target_compile_options(bakercalc_core PUBLIC -Wall -Wextra)

add_executable(bakercalc src/main.cpp src/resources.qrc)
target_link_libraries(bakercalc PRIVATE bakercalc_core)

# The tests load the real Main.qml, so they carry the resources too.
enable_testing()
add_executable(bakercalc_tests tests/bakercalc_tests.cpp src/resources.qrc)
target_link_libraries(bakercalc_tests PRIVATE bakercalc_core Qt6::Test)
add_test(NAME bakercalc_tests COMMAND bakercalc_tests)
set_tests_properties(bakercalc_tests PROPERTIES ENVIRONMENT QT_QPA_PLATFORM=offscreen)

# `cmake --install build --prefix ~/.local` puts the app in the launcher
# before it is packaged; a package installs the same files under /usr.
include(GNUInstallDirs)
install(TARGETS bakercalc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES share/bakercalc.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES share/bakercalc.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps)
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATADIR}/licenses/bakercalc)
install(FILES engine.cjs package.json package-lock.json DESTINATION lib/bakercalc)
# Ship the upstream standalone builds instead of thousands of development files.
install(FILES node_modules/mathjs/lib/browser/math.js
        DESTINATION lib/bakercalc/node_modules/mathjs RENAME index.js)
install(FILES node_modules/jstat/dist/jstat.min.js
        DESTINATION lib/bakercalc/node_modules/jstat RENAME index.js)
file(GLOB dependency_notices node_modules/*/LICENSE* node_modules/*/LICENCE* node_modules/*/NOTICE*)
foreach(notice IN LISTS dependency_notices)
  get_filename_component(folder "${notice}" DIRECTORY)
  get_filename_component(dependency "${folder}" NAME)
  install(FILES "${notice}" DESTINATION share/licenses/bakercalc/${dependency})
endforeach()
install(FILES node_modules/mathjs/lib/browser/math.js.LICENSE.txt DESTINATION share/licenses/bakercalc/mathjs)
