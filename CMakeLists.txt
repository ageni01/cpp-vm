cmake_minimum_required(VERSION 3.15)
project(mini_lang CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(mini_lang
  src/main.cpp
  src/lexer.cpp
  src/parser.cpp
  src/compiler.cpp
  src/vm.cpp
  src/chunk.cpp
  src/value.cpp
)

target_include_directories(mini_lang PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(MSVC)
  target_compile_options(mini_lang PRIVATE /W4)
else()
  target_compile_options(mini_lang PRIVATE -Wall -Wextra)
endif()
