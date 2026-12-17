#
# App
#

set(SOURCES
src/main.cpp
)

add_executable(App)

target_sources(App PRIVATE ${SOURCES})

add_compile_definitions(
    GLFW_INCLUDE_NONE
)

target_link_libraries(App Core)

target_include_directories(App PRIVATE Source)

# Set working directory for VS debugger
set_target_properties(App PROPERTIES
    VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/App"
)

add_custom_command(TARGET App
	POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/textures"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/vulkanGame/App/textures" "${CMAKE_CURRENT_BINARY_DIR}/textures/"
	COMMENT "Moving textures..."
	VERBATIM
)

add_custom_command(TARGET App
	POST_BUILD
	COMMAND ${CMAKE_COMMAND} -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/shaders"
	COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_SOURCE_DIR}/vulkanGame/App/shaders" "${CMAKE_CURRENT_BINARY_DIR}/shaders/"
	COMMENT "Moving shaders..."
	VERBATIM
)