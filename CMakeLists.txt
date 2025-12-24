cmake_minimum_required(VERSION 3.10)
project(kvstore-cpp VERSION 1.0)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Compiler warnings
if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -pedantic)
endif()

# Source files
add_executable(kvstore
    src/server.cpp
)

# WAL reader utility
add_executable(wal_reader
    src/wal_reader.cpp
)

# Link threading library
find_package(Threads REQUIRED)
target_link_libraries(kvstore PRIVATE Threads::Threads)

# Include directory
target_include_directories(kvstore PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)

# Installation
install(TARGETS kvstore wal_reader DESTINATION bin)
