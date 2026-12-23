cmake_minimum_required(VERSION 3.13)
project(weather_frame LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

find_package(PNG 1.6 REQUIRED)

add_library(weather_render src/canvas.cpp src/scene.cpp)
target_include_directories(weather_render PUBLIC src)
target_link_libraries(weather_render PUBLIC PNG::PNG)

add_library(weather_panel src/panel.cpp src/raspberry_pi.cpp)
target_include_directories(weather_panel PUBLIC src)

add_executable(weather-frame src/main.cpp)
target_link_libraries(weather-frame PRIVATE weather_render weather_panel)

function(enable_warnings target)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

enable_warnings(weather_render)
enable_warnings(weather_panel)
enable_warnings(weather-frame)

include(CTest)
if(BUILD_TESTING)
    add_executable(test_render tests/test_render.cpp)
    target_link_libraries(test_render PRIVATE weather_render)
    enable_warnings(test_render)
    add_test(NAME render COMMAND test_render)

    add_executable(test_panel tests/test_panel.cpp)
    target_link_libraries(test_panel PRIVATE weather_panel)
    enable_warnings(test_panel)
    add_test(NAME panel_protocol COMMAND test_panel)

    add_test(NAME cli_preview COMMAND weather-frame preview
             --output "${CMAKE_CURRENT_BINARY_DIR}/weather-preview.png")

    add_test(NAME cli_invalid_gpiochip COMMAND weather-frame display --gpiochip -1)
    set_tests_properties(cli_invalid_gpiochip PROPERTIES WILL_FAIL TRUE)

    if(NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
        add_test(NAME cli_refuses_display_on_host COMMAND weather-frame clear)
        set_tests_properties(cli_refuses_display_on_host PROPERTIES WILL_FAIL TRUE)
    endif()
endif()
