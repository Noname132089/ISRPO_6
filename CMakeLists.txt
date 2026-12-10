cmake_minimum_required(VERSION 3.20)
project(bmp_watermark LANGUAGES CXX)

add_executable(watermark
    src/bmp_image.cpp
    src/main.cpp
    src/watermark.cpp
)
set_target_properties(watermark PROPERTIES
    CXX_STANDARD 17
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO
)

if(MSVC)
    target_compile_options(watermark PRIVATE /W4)
else()
    target_compile_options(watermark PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)
if(BUILD_TESTING)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    add_test(NAME watermark_cli
        COMMAND "${Python3_EXECUTABLE}"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/test_watermark.py"
            "$<TARGET_FILE:watermark>"
    )
endif()
