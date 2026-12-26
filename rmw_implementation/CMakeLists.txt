cmake_minimum_required(VERSION 3.20)

project(rmw_implementation)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

find_package(ament_cmake REQUIRED)
find_package(ament_cmake_ros_core REQUIRED)
find_package(rmw REQUIRED)
find_package(rmw_implementation_cmake REQUIRED)

if(BUILD_TESTING)
  find_package(ament_lint_auto REQUIRED)
  ament_lint_auto_find_test_dependencies()
endif()

get_default_rmw_implementation(RMW_IMPLEMENTATION)

message(STATUS "")
message(STATUS "Default rmw implementation: '${RMW_IMPLEMENTATION}'")
message(STATUS "")

get_available_rmw_implementations(available_rmw_implementations)
list(LENGTH available_rmw_implementations count_available_rmw_implementations)
if(count_available_rmw_implementations EQUAL 1)
  set(rmw_implementation_disable_runtime_selection_default ON)
else()
  set(rmw_implementation_disable_runtime_selection_default OFF)
endif()

option(RMW_IMPLEMENTATION_DISABLE_RUNTIME_SELECTION "\
  Use only the RMW implementation specified at build time via the \
  'RMW_IMPLEMENTATION' environment variable and the 'RMW_IMPLEMENTATION' \
  CMake option, ignoring the runtime value of the 'RMW_IMPLEMENTATION' \
  environment variable"
  ${rmw_implementation_disable_runtime_selection_default})

if(RMW_IMPLEMENTATION_DISABLE_RUNTIME_SELECTION)
  message(STATUS "Runtime selection of RMW disabled; Only using "
    "'${RMW_IMPLEMENTATION}'")
else()
  message(STATUS "Runtime selection of RMW enabled")

  find_package(ament_index_cpp REQUIRED)
  find_package(rcpputils REQUIRED)
  find_package(rcutils REQUIRED)
  find_package(rmw REQUIRED)

  add_library(${PROJECT_NAME} SHARED
    src/functions.cpp)
  target_link_libraries(${PROJECT_NAME} PUBLIC
    rmw::rmw)
  target_link_libraries(${PROJECT_NAME} PRIVATE
    ament_cmake_ros_core::ament_ros_defaults
    ament_index_cpp::ament_index_cpp
    rcpputils::rcpputils
    rcutils::rcutils)
  target_compile_definitions(${PROJECT_NAME}
    PUBLIC "DEFAULT_RMW_IMPLEMENTATION=${RMW_IMPLEMENTATION}")

  # Causes the visibility macros to use dllexport rather than dllimport,
  # which is appropriate when building the dll but not consuming it.
  target_compile_definitions(${PROJECT_NAME} PRIVATE "RMW_IMPLEMENTATION_BUILDING_DLL")

  if(BUILD_TESTING)
    # Causes symbols to be exposed for tests to use.
    target_compile_definitions(${PROJECT_NAME} PRIVATE
      "RMW_IMPLEMENTATION_DEFAULT_VISIBILITY=RMW_IMPLEMENTATION_PUBLIC")
  endif()

  configure_rmw_library(${PROJECT_NAME})

  ament_export_targets(export_${PROJECT_NAME})
  ament_export_dependencies(ament_index_cpp rcpputils rcutils)

  if(BUILD_TESTING)
    find_package(ament_cmake_gtest REQUIRED)
    # An RMW library exporting almost none of the API, for the prefetch test.
    add_library(test_partial_rmw SHARED test/partial_rmw.cpp)
    ament_add_gtest(test_functions test/test_functions.cpp
      APPEND_LIBRARY_DIRS "$<TARGET_FILE_DIR:test_partial_rmw>")
    add_dependencies(test_functions test_partial_rmw)
    target_link_libraries(test_functions
      ${PROJECT_NAME}
      ament_cmake_ros_core::ament_ros_defaults
      rcpputils::rcpputils
      rcutils::rcutils
      rmw::rmw
    )

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
      # An RMW implementation that ends the process with an error if an exit handler unloads it.
      add_library(fake_rmw_implementation SHARED test/fake_rmw_implementation.c)
      target_link_libraries(fake_rmw_implementation PRIVATE
        ament_cmake_ros_core::ament_ros_defaults
        rmw::rmw
      )

      # The test loads rmw_implementation at runtime, so it does not link it.
      ament_add_gtest(test_unload_at_exit test/test_unload_at_exit.cpp
        APPEND_LIBRARY_DIRS "${CMAKE_CURRENT_BINARY_DIR}"
        ENV RMW_IMPLEMENTATION=fake_rmw_implementation)
      if(TARGET test_unload_at_exit)
        add_dependencies(test_unload_at_exit ${PROJECT_NAME} fake_rmw_implementation)
        target_compile_definitions(test_unload_at_exit PRIVATE
          "RMW_IMPLEMENTATION_LIBRARY=\"$<TARGET_FILE:${PROJECT_NAME}>\"")
        target_link_libraries(test_unload_at_exit
          ament_cmake_ros_core::ament_ros_defaults
          rmw::rmw
          ${CMAKE_DL_LIBS}
        )
      endif()
    endif()

    find_package(performance_test_fixture REQUIRED)

    macro(benchmark_rmws)
      find_package(${rmw_implementation} REQUIRED)
      message(STATUS "Creating API tests for '${rmw_implementation}'")
      set(rmw_implementation_env_var RMW_IMPLEMENTATION=${rmw_implementation})

      add_performance_test(benchmark_symbols${target_suffix} test/benchmark/benchmark_symbols.cpp
        ENV ${rmw_implementation_env_var})
      if(TARGET benchmark_symbols${target_suffix})
        target_link_libraries(benchmark_symbols${target_suffix}
          ${PROJECT_NAME}
          ament_cmake_ros_core::ament_ros_defaults
          ament_index_cpp::ament_index_cpp
          rcpputils::rcpputils
          rcutils::rcutils)
      endif()
    endmacro()
    call_for_each_rmw_implementation(benchmark_rmws)
  endif()

  install(
    TARGETS ${PROJECT_NAME} EXPORT export_${PROJECT_NAME}
    ARCHIVE DESTINATION lib
    LIBRARY DESTINATION lib
    RUNTIME DESTINATION bin
  )
endif()

# Listing rosidl_typesupport_{c,cpp} here doesn't make sense, since they're just base language
# typesupport packages. However, rclpy doesn't get built if C typesupport doesn't exist. It uses
# get_rmw_typesupport() to get the C typesupport packages for rmw_implementation, which doesn't
# differentiate between an empty list and no list, so we need to provide at least one package here.
register_rmw_implementation(
  "c:rosidl_typesupport_c"
  "cpp:rosidl_typesupport_cpp"
)

ament_package(
  CONFIG_EXTRAS "rmw_implementation-extras.cmake.in"
)
