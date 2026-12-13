# Install rules and a CMake config package, so that an installed copy can be
# used with
#
#   find_package(myproject CONFIG REQUIRED)
#   target_link_libraries(app PRIVATE myproject::sample_library)
#
#   myproject_package_project(TARGETS <targets...>)
#
# Installs the targets, the headers in include/ and the generated headers
# in <build dir>/include/. Uses only modules that ship with CMake.
function(myproject_package_project)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "" "TARGETS")

  include(GNUInstallDirs)
  include(CMakePackageConfigHelpers)

  set(config_dir "${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}")

  install(
    TARGETS ${arg_TARGETS}
    EXPORT ${PROJECT_NAME}Targets
    RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    LIBRARY DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    ARCHIVE DESTINATION "${CMAKE_INSTALL_LIBDIR}"
    INCLUDES
    DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

  install(DIRECTORY "${PROJECT_SOURCE_DIR}/include/" "${PROJECT_BINARY_DIR}/include/"
          DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}")

  install(
    EXPORT ${PROJECT_NAME}Targets
    NAMESPACE ${PROJECT_NAME}::
    DESTINATION "${config_dir}")

  configure_package_config_file(
    "${PROJECT_SOURCE_DIR}/cmake/Config.cmake.in" "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
    INSTALL_DESTINATION "${config_dir}")

  write_basic_package_version_file(
    "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

  install(FILES "${PROJECT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
                "${PROJECT_BINARY_DIR}/${PROJECT_NAME}ConfigVersion.cmake" DESTINATION "${config_dir}")
endfunction()
