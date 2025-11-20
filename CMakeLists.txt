cmake_minimum_required(VERSION 3.15)
project(BroCalendar VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Apple Silicon (M1/M2) Homebrew paths
if(APPLE)
    if(CMAKE_SYSTEM_PROCESSOR MATCHES "arm64")
        set(HOMEBREW_PREFIX "/opt/homebrew")
    else()
        set(HOMEBREW_PREFIX "/usr/local")
    endif()

    message(STATUS "Using Homebrew prefix: ${HOMEBREW_PREFIX}")

    list(APPEND CMAKE_PREFIX_PATH "${HOMEBREW_PREFIX}/opt/postgresql")
    list(APPEND CMAKE_PREFIX_PATH "${HOMEBREW_PREFIX}/opt/libpq")
    
    include_directories("${HOMEBREW_PREFIX}/include")
    include_directories("${HOMEBREW_PREFIX}/opt/postgresql/include")
    include_directories("${HOMEBREW_PREFIX}/opt/libpq/include")
    link_directories("${HOMEBREW_PREFIX}/lib")
    link_directories("${HOMEBREW_PREFIX}/opt/libpq/lib")
endif()

# Find PostgreSQL
find_package(PostgreSQL REQUIRED)

# Find libpqxx
find_library(PQXX_LIB NAMES pqxx libpqxx PATHS 
    "${HOMEBREW_PREFIX}/lib"
    "${HOMEBREW_PREFIX}/opt/libpqxx/lib"
)
if(NOT PQXX_LIB)
    message(FATAL_ERROR "Could not find libpqxx.")
else()
    message(STATUS "Found libpqxx: ${PQXX_LIB}")
endif()

# Find nlohmann_json
find_package(nlohmann_json REQUIRED)

# Find Threads
find_package(Threads REQUIRED)

# Find ASIO
find_path(ASIO_INCLUDE_DIR asio.hpp HINTS "${HOMEBREW_PREFIX}/include")
if(ASIO_INCLUDE_DIR)
    include_directories(${ASIO_INCLUDE_DIR})
endif()

# Download Crow
include(FetchContent)
FetchContent_Declare(
    crow
    GIT_REPOSITORY https://github.com/CrowCpp/Crow.git
    GIT_TAG master
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(crow)

# Source files
file(GLOB_RECURSE SOURCES "src/*.cpp")

# Header files
file(GLOB_RECURSE HEADERS "include/*.h")

# Executable
add_executable(${PROJECT_NAME} ${SOURCES} ${HEADERS})

# Include directories
target_include_directories(${PROJECT_NAME} PRIVATE 
    ${CMAKE_SOURCE_DIR}/include
    ${crow_SOURCE_DIR}/include
)

# Link libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
    ${PQXX_LIB}
    PostgreSQL::PostgreSQL
    nlohmann_json::nlohmann_json
    Threads::Threads
)

# Compiler options
target_compile_options(${PROJECT_NAME} PRIVATE 
    -Wall -Wextra -Wno-unknown-attributes -Wno-deprecated-declarations
)

# Copy static files to build directory after build
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/static
    COMMAND ${CMAKE_COMMAND} -E copy_directory 
        ${CMAKE_SOURCE_DIR}/static 
        ${CMAKE_BINARY_DIR}/static
    COMMENT "Copying static files to build directory"
)



