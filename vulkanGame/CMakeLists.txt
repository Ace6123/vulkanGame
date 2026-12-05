# sub project file
add_executable (vulkanGame "core/renderer.cpp" "core/renderer.h" "app/main.cpp")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET vulkanGame PROPERTY CXX_STANDARD 20)
endif()


target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/glm/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/glfw-3.4/include/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/stb-master/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/")
target_include_directories (vulkanGame PUBLIC "$ENV{VULKAN_SDK}/Include/")
target_include_directories (vulkanGame PUBLIC "$ENV{VULKAN_SDK}/include/")
target_link_directories (vulkanGame PRIVATE "$ENV{VULKAN_SDK}/Lib/")
target_link_directories (vulkanGame PRIVATE "/usr/lib/x86_64-linux-gnu/")
target_link_directories (vulkanGame PRIVATE "/usr/lib/aarch64-linux-gnu/")
target_link_directories (vulkanGame PRIVATE "/usr/lib/riscv32-linux-gnu/")
target_link_directories (vulkanGame PRIVATE "/usr/lib/riscv64-linux-gnu/")
if (CMAKE_SYSTEM_NAME STREQUAL "Windows") 
	target_link_libraries (vulkanGame PRIVATE "vulkan-1.lib")
else()
	target_link_libraries (vulkanGame PRIVATE "libvulkan.so")
endif()
target_link_libraries(vulkanGame PRIVATE glfw)


string(TOLOWER "${CMAKE_HOST_SYSTEM_PROCESSOR}" ARCH_LOWER)
message (STATUS "system proseesor: ${CMAKE_HOST_SYSTEM_PROCESSOR}")
if(ARCH_LOWER MATCHES "^(x86_64|amd64|i[3-6]86|x86)$")
    message(STATUS "Building for x86")
    set(IS_X86 TRUE)
elseif(ARCH_LOWER MATCHES "^(arm|aarch64)")
    message(STATUS "Building for ARM")
    set(IS_ARM TRUE)
else()
    message(WARNING "Unknown architecture: ${CMAKE_HOST_SYSTEM_PROCESSOR}")
endif()

set (slang_executable "$ENV{VULKAN_SDK}/Bin/slangc.exe")
set(SHADER_SOURCE "${CMAKE_SOURCE_DIR}/shaders/shader.slang")
set(SHADER_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shaders/slang.spv")
if (CMAKE_SYSTEM_NAME STREQUAL "Linux" AND NOT EXISTS "${CMAKE_SOURCE_DIR}/shader_compiler/bin/slangc")
	if (IS_ARM) 
		file (DOWNLOAD "https://github.com/shader-slang/slang/releases/download/v2026.23/slang-2026.23-linux-aarch64.zip" "${CMAKE_SOURCE_DIR}/downloads/slangc.zip")
	elseif(IS_X86)
		file (DOWNLOAD "https://github.com/shader-slang/slang/releases/download/v2026.23/slang-2026.23-linux-x86_64.zip" "${CMAKE_SOURCE_DIR}/downloads/slangc.zip")
	endif()
	file (ARCHIVE_EXTRACT INPUT "${CMAKE_SOURCE_DIR}/downloads/slangc.zip" DESTINATION "${CMAKE_SOURCE_DIR}/shader_compiler/")
endif()

if (CMAKE_SYSTEM_NAME STREQUAL "Linux")
	set (slang_executable "${CMAKE_SOURCE_DIR}/shader_compiler/bin/slangc")
endif()

set(SHADER_COMMAND "${slang_executable}" "${SHADER_SOURCE}" -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_OUTPUT}")

add_custom_command(
	OUTPUT "${SHADER_OUTPUT}"
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
	COMMAND ${SHADER_COMMAND}
	DEPENDS "${SHADER_SOURCE}"
	COMMENT "Compiling shaders..."
	VERBATIM
)

add_custom_command(TARGET vulkanGame
	POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/textures"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/textures" "${CMAKE_CURRENT_BINARY_DIR}/textures/"
	COMMENT "Moving textures..."
	VERBATIM
)

add_custom_target(shaders ALL DEPENDS "${SHADER_OUTPUT}")
add_custom_target(textures ALL DEPENDS "${textures}")
add_dependencies(vulkanGame shaders)
message(${CMAKE_CURRENT_BINARY_DIR})
