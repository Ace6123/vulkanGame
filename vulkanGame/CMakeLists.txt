# sub project file
add_executable (vulkanGame "vulkanGame.cpp" "vulkanGame.h")


if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET vulkanGame PROPERTY CXX_STANDARD 20)
endif()


target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/glm/")
target_include_directories (vulkanGame PUBLIC "${CMAKE_SOURCE_DIR}/res/glfw-3.4/include/")
target_include_directories (vulkanGame PUBLIC "$ENV{VULKAN_SDK}/Include/")
target_link_directories (vulkanGame PRIVATE "$ENV{VULKAN_SDK}/Lib/")
target_link_libraries (vulkanGame PRIVATE "vulkan-1.lib")
target_link_libraries(vulkanGame PRIVATE glfw)

add_custom_command(TARGET vulkanGame POST_BUILD 
	COMMAND ${CMAKE_COMMAND} -E copy
		"${CMAKE_SOURCE_DIR}/shaders/slang.spv"
		"$<TARGET_FILE_DIR:vulkanGame>/shaders/slang.spv"
)
