cmake_minimum_required(VERSION 3.16)
project(fastidx VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(FASTIDX_WERROR "Treat compiler warnings as errors" OFF)
option(FASTIDX_ENABLE_SANITIZERS "Enable ASan and UBSan (GCC/Clang)" OFF)
option(FASTIDX_BUILD_TESTS "Build unit and CLI tests" ON)

add_library(fastidx_core STATIC
    src/tokenizer.cpp
    src/query.cpp
    src/index.cpp
    src/bench.cpp
)
target_include_directories(fastidx_core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(MSVC)
    target_compile_options(fastidx_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(fastidx_core PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(FASTIDX_WERROR)
        target_compile_options(fastidx_core PRIVATE -Werror)
    endif()
    if(FASTIDX_ENABLE_SANITIZERS)
        target_compile_options(fastidx_core PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
        target_link_options(fastidx_core PUBLIC -fsanitize=address,undefined)
    endif()
endif()

add_executable(fastidx src/main.cpp)
target_link_libraries(fastidx PRIVATE fastidx_core)
if(NOT MSVC)
    target_compile_options(fastidx PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wconversion)
    if(FASTIDX_WERROR)
        target_compile_options(fastidx PRIVATE -Werror)
    endif()
endif()

install(TARGETS fastidx RUNTIME DESTINATION bin)
install(DIRECTORY include/fastidx DESTINATION include)

if(FASTIDX_BUILD_TESTS)
    include(CTest)
    enable_testing()

    add_executable(test_fastidx tests/test_fastidx.cpp)
    target_link_libraries(test_fastidx PRIVATE fastidx_core)
    if(NOT MSVC)
        target_compile_options(test_fastidx PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    add_test(NAME unit_tests COMMAND test_fastidx)
    add_test(NAME cli_version COMMAND fastidx --version)
    add_test(NAME cli_bench COMMAND fastidx --bench --docs 60 --iterations 30 --json)
    add_test(NAME cli_index_docs COMMAND fastidx index ${CMAKE_CURRENT_SOURCE_DIR}/examples/docs -o ${CMAKE_CURRENT_BINARY_DIR}/smoke.idx)
    add_test(NAME cli_search_docs COMMAND fastidx search ${CMAKE_CURRENT_BINARY_DIR}/smoke.idx "\"inverted index\"" --no-color)
    set_tests_properties(cli_search_docs PROPERTIES DEPENDS cli_index_docs)
    add_test(NAME cli_info_docs COMMAND fastidx info ${CMAKE_CURRENT_BINARY_DIR}/smoke.idx --json)
    set_tests_properties(cli_info_docs PROPERTIES DEPENDS cli_index_docs)
    add_test(NAME cli_missing_index_exit_2 COMMAND fastidx info ${CMAKE_CURRENT_BINARY_DIR}/missing.idx)
    set_tests_properties(cli_missing_index_exit_2 PROPERTIES WILL_FAIL TRUE)
endif()
