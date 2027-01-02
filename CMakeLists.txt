cmake_minimum_required(VERSION 3.20)
project(visuald VERSION 0.1.1 LANGUAGES C)
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)
if(MSVC)
  add_compile_options(/W4 /WX /utf-8)
else()
  add_compile_options(-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror)
endif()
option(RL_SANITIZE "ASan and UBSan" OFF)
if(RL_SANITIZE)
  if(MSVC)
    message(FATAL_ERROR "RL_SANITIZE requires ASan and UBSan with a GCC-compatible driver")
  endif()
  add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
  add_link_options(-fsanitize=address,undefined)
endif()

include(GNUInstallDirs)
option(VISUALD_BUILD_REALLIVE "Build the RealLive library and rltool" ON)
option(BUILD_TESTING "Build the tests" ${VISUALD_BUILD_REALLIVE})
include(CTest)

add_library(visuald_core INTERFACE)
add_library(visuald::core ALIAS visuald_core)
set_target_properties(visuald_core PROPERTIES EXPORT_NAME core)
target_compile_features(visuald_core INTERFACE c_std_11)
target_include_directories(visuald_core INTERFACE
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>)
install(TARGETS visuald_core EXPORT visualdTargets)
install(FILES include/visuald/core.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/visuald)

if(BUILD_TESTING)
  add_executable(test_core tests/test_core.c)
  target_link_libraries(test_core PRIVATE visuald::core)
  add_test(NAME core COMMAND test_core)
endif()

set(version_options "")
if(VISUALD_BUILD_REALLIVE)
  include(cmake/reallive.cmake)
else()
  set(version_options ARCH_INDEPENDENT)
endif()

include(CMakePackageConfigHelpers)
set(package_dir "${CMAKE_INSTALL_LIBDIR}/cmake/visuald")
configure_package_config_file(cmake/visualdConfig.cmake.in
  "${CMAKE_CURRENT_BINARY_DIR}/visualdConfig.cmake"
  INSTALL_DESTINATION ${package_dir} NO_SET_AND_CHECK_MACRO)
write_basic_package_version_file("${CMAKE_CURRENT_BINARY_DIR}/visualdConfigVersion.cmake"
  COMPATIBILITY SameMinorVersion ${version_options})
install(EXPORT visualdTargets NAMESPACE visuald:: DESTINATION ${package_dir})
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/visualdConfig.cmake"
  "${CMAKE_CURRENT_BINARY_DIR}/visualdConfigVersion.cmake" DESTINATION ${package_dir})
install(FILES LICENSE CREDITS.md DESTINATION ${CMAKE_INSTALL_DATADIR}/visuald)
