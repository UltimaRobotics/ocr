cmake_minimum_required(VERSION 3.10)
project(ocr_engine)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(Boost 1.70 REQUIRED COMPONENTS system)
find_package(OpenSSL REQUIRED)
find_package(nlohmann_json REQUIRED)
find_package(CURL REQUIRED)
find_package(Threads REQUIRED)

# Add the uploader subdirectory
add_subdirectory(uploader)

# Add include directory
include_directories(include)

# Create executable
add_executable(ocr_server 
    src/main.cpp
    src/config_parser.cpp
    src/websocket_server.cpp
    src/http_server.cpp
    src/image_processor.cpp
    src/logger.cpp
)

# Link libraries
if(nlohmann_json_FOUND)
    set(JSON_LIB nlohmann_json::nlohmann_json)
else()
    set(JSON_LIB nlohmann_json)
endif()

target_link_libraries(ocr_server 
    Threads::Threads
    ${JSON_LIB}
    Boost::system
    OpenSSL::SSL
    OpenSSL::Crypto
)

# Include directories
target_include_directories(ocr_server PRIVATE include)

# Compiler-specific options
if(MSVC)
    target_compile_options(ocr_server PRIVATE /W4)
else()
    target_compile_options(ocr_server PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install target
install(TARGETS ocr_server DESTINATION bin)
