cmake_minimum_required(VERSION 3.16)
project(obj-parser VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE OBJ_PARSER_SOURCES
	"${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp"
)

add_library(obj-parser STATIC ${OBJ_PARSER_SOURCES})

# no dependency: usable from any C++17 project
target_compile_features(obj-parser PUBLIC cxx_std_17)

target_include_directories(obj-parser
	PUBLIC
		$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
		$<INSTALL_INTERFACE:include>
	PRIVATE
		${CMAKE_CURRENT_SOURCE_DIR}/src
		${CMAKE_CURRENT_SOURCE_DIR}/third_party
)

set_target_properties(obj-parser PROPERTIES OUTPUT_NAME "obj-parser")

include(GNUInstallDirs)
install(TARGETS obj-parser
	ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
	INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}/include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR})
