cmake_minimum_required(VERSION 3.18)

project(
    ethercat_diag_lesson11
    VERSION 0.1
    LANGUAGES CXX
)

set(CMAKE_CXX_EXTENSIONS OFF)

add_library(
    ethercat_diag_core
    STATIC
    src/command_runner.cpp
    src/master_parser.cpp
    src/slave_parser.cpp
    src/ethercat_reader.cpp
    src/monitor.cpp
    src/event_detector.cpp
    src/blackbox.cpp
    src/blackbox_filename.cpp
    src/boundary_locator.cpp
)

target_include_directories(
    ethercat_diag_core
    PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(
    ethercat_diag_core
    PUBLIC
    cxx_std_17
)

target_compile_options(
    ethercat_diag_core
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_executable(
    ethercat_diag_demo
    src/main.cpp
)

target_link_libraries(
    ethercat_diag_demo
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    ethercat_diag_demo
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

enable_testing()

add_executable(
    test_master_parser
    tests/test_master_parser.cpp
)

target_link_libraries(
    test_master_parser
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_master_parser
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME master_parser
    COMMAND test_master_parser
)

add_executable(
    test_slave_parser
    tests/test_slave_parser.cpp
)

target_link_libraries(
    test_slave_parser
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_slave_parser
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME slave_parser
    COMMAND test_slave_parser
)

add_executable(
    test_ethercat_reader
    tests/test_ethercat_reader.cpp
)

target_link_libraries(
    test_ethercat_reader
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_ethercat_reader
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME ethercat_reader
    COMMAND test_ethercat_reader
)

add_executable(
    test_monitor
    tests/test_monitor.cpp
)

target_link_libraries(
    test_monitor
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_monitor
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME monitor
    COMMAND test_monitor
)

add_executable(
    test_event_detector
    tests/test_event_detector.cpp
)

target_link_libraries(
    test_event_detector
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_event_detector
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME event_detector
    COMMAND test_event_detector
)

add_executable(
    test_blackbox
    tests/test_blackbox.cpp
)

target_link_libraries(
    test_blackbox
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_blackbox
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME blackbox
    COMMAND test_blackbox
)

add_executable(
    test_blackbox_filename
    tests/test_blackbox_filename.cpp
)

target_link_libraries(
    test_blackbox_filename
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_blackbox_filename
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME blackbox_filename
    COMMAND test_blackbox_filename
)

add_executable(
    test_boundary_locator
    tests/test_boundary_locator.cpp
)

target_link_libraries(
    test_boundary_locator
    PRIVATE
    ethercat_diag_core
)

target_compile_options(
    test_boundary_locator
    PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)

add_test(
    NAME boundary_locator
    COMMAND test_boundary_locator
)
