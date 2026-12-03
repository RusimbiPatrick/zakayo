cmake_minimum_required(VERSION 3.20)

project(Zakayo VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(CTest)

find_package(Threads REQUIRED)

add_library(zakayo_engine STATIC
    src/core/cell.cpp
    src/core/column.cpp
    src/core/row.cpp
    src/core/table.cpp
    src/database/database.cpp
    src/database/database_manager.cpp
    src/diagnostics/error.cpp
    src/output/table_printer.cpp
    src/parser/parser.cpp
    src/parser/token.cpp
    src/parser/tokenizer.cpp
    src/query/evaluator.cpp
    src/storage/atomic_file.cpp
)

target_include_directories(zakayo_engine PUBLIC include)
target_compile_features(zakayo_engine PUBLIC cxx_std_20)
target_link_libraries(zakayo_engine PUBLIC Threads::Threads)

add_executable(zakayo src/main.cpp)
target_link_libraries(zakayo PRIVATE zakayo_engine)

function(zakayo_enable_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /permissive-)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()

zakayo_enable_warnings(zakayo_engine)
zakayo_enable_warnings(zakayo)

if(BUILD_TESTING AND UNIX)
    add_test(
        NAME zakayo.integration
        COMMAND sh ${CMAKE_CURRENT_SOURCE_DIR}/tests/run_tests.sh $<TARGET_FILE:zakayo>
    )
endif()
