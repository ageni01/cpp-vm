cmake_minimum_required(VERSION 3.15)
project(mini_lang CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(mini_lang
  src/main.cpp
  src/minilang.cpp
  src/lexer.cpp
  src/parser.cpp
  src/compiler.cpp
  src/vm.cpp
  src/chunk.cpp
  src/value.cpp
)

target_include_directories(mini_lang PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

if(MSVC)
  # 源文件含中文注释时，避免 C4819（源码页与 UTF-8 不一致）
  target_compile_options(mini_lang PRIVATE /W4 /utf-8)
else()
  target_compile_options(mini_lang PRIVATE -Wall -Wextra)
endif()
