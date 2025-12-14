cmake_minimum_required(VERSION 3.10)
project(ocr_uploader)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Find required packages
find_package(Boost 1.70 REQUIRED COMPONENTS system)
find_package(OpenSSL REQUIRED)
find_package(nlohmann_json REQUIRED)

# Create executable
add_executable(ocr_uploader src/main.cpp)

# Link libraries
target_link_libraries(ocr_uploader
    Boost::system
    OpenSSL::SSL
    OpenSSL::Crypto
    nlohmann_json::nlohmann_json
)

# Include directories
target_include_directories(ocr_uploader PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})

# Compiler-specific options
if(MSVC)
    target_compile_options(ocr_uploader PRIVATE /W4)
else()
    target_compile_options(ocr_uploader PRIVATE -Wall -Wextra -Wpedantic)
endif()

# Install target
install(TARGETS ocr_uploader DESTINATION bin)
