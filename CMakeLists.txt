cmake_minimum_required(VERSION 3.12)
project(Nova VERSION 2.2.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT MSVC)
    add_compile_options(-Wall -Wextra)
endif()

add_executable(nova
    src/Lexer.cpp
    src/Parser.cpp
    src/Value.cpp
    src/Bytecode/BytecodeCompiler.cpp
    src/Bytecode/Builtins.cpp
    src/Bytecode/NovaVM.cpp
    src/main.cpp
)
target_include_directories(nova PRIVATE src)
install(TARGETS nova DESTINATION bin)

# Every Tests/<name>.nv runs and its stdout must match Tests/expected/<name>.expected.
# REPL.in is fed to the REPL on stdin. ERR* tests must also exit with an error.
enable_testing()
file(GLOB NOVA_TESTS CONFIGURE_DEPENDS CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/Tests/*.nv" "${CMAKE_SOURCE_DIR}/Tests/*.in")
foreach(test_file ${NOVA_TESTS})
    get_filename_component(name ${test_file} NAME_WE)
    add_test(NAME ${name} COMMAND ${CMAKE_COMMAND}
        -DNOVA=$<TARGET_FILE:nova> -DINPUT=${test_file}
        -DEXPECTED=${CMAKE_SOURCE_DIR}/Tests/expected/${name}.expected
        -P ${CMAKE_SOURCE_DIR}/Tests/check.cmake)
endforeach()
