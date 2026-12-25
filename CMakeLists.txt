cmake_minimum_required(VERSION 3.14)
project(bminor_cc VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_compile_options(-Wall -Wextra -Wpedantic)

include_directories(${CMAKE_CURRENT_SOURCE_DIR}/include)

add_library(bminor_frontend STATIC
    src/Diagnostics.cpp
    src/Token.cpp
    src/Lexer.cpp
    src/AST.cpp
    src/ASTPrinter.cpp
    src/Parser.cpp
    src/SyntaxHighlighter.cpp
    src/ANSIRenderer.cpp
    src/HTMLRenderer.cpp
    src/TypeInfo.cpp
    src/SymbolTable.cpp
    src/SemanticAnalyzer.cpp
    src/IntelliSenseEngine.cpp
)

add_executable(bminor_cc src/main.cpp)
target_link_libraries(bminor_cc PRIVATE bminor_frontend)