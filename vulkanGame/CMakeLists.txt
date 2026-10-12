# sub project file
add_executable (vulkanGame "renderer.cpp" "renderer.h" "main.cpp")

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET vulkanGame PROPERTY CXX_STANDARD 20)
endif()


target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/glm/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/glfw-3.4/include/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/stb-master/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/")
target_include_directories (vulkanGame PUBLIC "$ENV{VULKAN_SDK}/Include/")
target_link_directories (vulkanGame PRIVATE "$ENV{VULKAN_SDK}/Lib/")
target_link_libraries (vulkanGame PRIVATE "vulkan-1.lib")
target_link_libraries(vulkanGame PRIVATE glfw)

set(SHADER_SOURCE "${CMAKE_SOURCE_DIR}/shaders/shader.slang")
set(SHADER_OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/shaders/slang.spv")
set(SHADER_COMMAND $ENV{VULKAN_SDK}/Bin/slangc.exe "${SHADER_SOURCE}" -target spirv -profile spirv_1_4 -emit-spirv-directly -fvk-use-entrypoint-name -entry vertMain -entry fragMain -o "${SHADER_OUTPUT}")

file(GLOB textures false "${CMAKE_SOURCE_DIR}/textures/*")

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
	COMMAND ${CMAKE_COMMAND} -E copy ${textures} "${CMAKE_CURRENT_BINARY_DIR}/textures/"
	COMMENT "Moving textures..."
	VERBATIM
)

add_custom_target(shaders ALL DEPENDS "${SHADER_OUTPUT}")
add_custom_target(textures ALL DEPENDS "${textures}")
add_dependencies(vulkanGame shaders)
message(${CMAKE_CURRENT_BINARY_DIR})