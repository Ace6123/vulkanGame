# CMakeList.txt : Top-level CMake project file, do global configuration
# and include sub-projects here.

cmake_minimum_required (VERSION 3.10)

# Enable Hot Reload for MSVC compilers if supported.
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

if (NOT EXISTS "${CMAKE_SOURCE_DIR}/res/glm") 
	file (DOWNLOAD  "https://github.com/g-truc/glm/releases/download/1.0.3/glm-1.0.3.zip" "${CMAKE_SOURCE_DIR}/downloads/glm.zip")
	file (ARCHIVE_EXTRACT INPUT "${CMAKE_SOURCE_DIR}/downloads/glm.zip" DESTINATION "${CMAKE_SOURCE_DIR}/res/")
endif()

if (NOT EXISTS "${CMAKE_SOURCE_DIR}/res/glfw-3.4/")

	file (DOWNLOAD "https://github.com/glfw/glfw/releases/download/3.4/glfw-3.4.zip" "${CMAKE_SOURCE_DIR}/downloads/glfw-3.4.zip")
	file (ARCHIVE_EXTRACT INPUT "${CMAKE_SOURCE_DIR}/downloads/glfw-3.4.zip" DESTINATION "${CMAKE_SOURCE_DIR}/res/")
			
endif()

if (NOT EXISTS "${CMAKE_SOURCE_DIR}/res/stb-master/")
	file (DOWNLOAD "https://github.com/nothings/stb/archive/refs/heads/master.zip" "${CMAKE_SOURCE_DIR}/downloads/stb-master.zip")
	file (ARCHIVE_EXTRACT INPUT "${CMAKE_SOURCE_DIR}/downloads/stb-master.zip" DESTINATION "${CMAKE_SOURCE_DIR}/res/")
endif()

project ("vulkanGame" CXX)

add_subdirectory ("res/glm/")
add_subdirectory ("res/glfw-3.4/")
add_subdirectory ("vulkanGame")

file(REMOVE_RECURSE "downloads/")

