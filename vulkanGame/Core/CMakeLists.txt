#cmake_minimum_required (VERSION 3.10)
#project (renderer CXX_EXTENSIONS)
#
#target_link_directories (renderer PRIVATE "$ENV{VULKAN_SDK}/Lib/")
#target_link_directories (renderer PRIVATE "/usr/lib/x86_64-linux-gnu/")
#target_link_directories (renderer PRIVATE "/usr/lib/aarch64-linux-gnu/")
#target_link_directories (renderer PRIVATE "/usr/lib/riscv32-linux-gnu/")
#target_link_directories (renderer PRIVATE "/usr/lib/riscv64-linux-gnu/")
#if (CMAKE_SYSTEM_NAME STREQUAL "Windows") 
#	target_link_libraries (renderer PRIVATE "vulkan-1.lib")
#else()
#	target_link_libraries (renderer PRIVATE "libvulkan.so")
#endif()

#
# Core
#

set(SOURCES
src/Core/renderer.h
src/Core/renderer.cpp
)

add_library(Core STATIC)

target_sources(Core PRIVATE ${SOURCES})

# Match VS filters to directory structure on disk
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES})

add_compile_definitions(
    GLFW_INCLUDE_NONE
    GLFW_INCLUDE_VULKAN
    VULKAN_HPP_NO_STRUCT_CONSTRUCTORS
    VULKAN_HPP_HANDLE_ERROR_OUT_OF_DATE_AS_SUCCESS
)

target_link_libraries(Core glfw)
target_link_libraries(Core glm)

target_include_directories(Core PUBLIC "src" "res/stb")
target_include_directories(Core PUBLIC "src" "res/tinyobjloader")
target_include_directories(Core PUBLIC "src" "$ENV{VULKAN_SDK}/include")