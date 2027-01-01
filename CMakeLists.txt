# Rukus: Jolt Physics (Jolt/) and the C interface on it (include/rukus.h,
# src/rukus.cpp), as one static library.
#
#   cmake -S . -B build && cmake --build build && ctest --test-dir build
#
# Jolt's own build (Build/CMakeLists.txt, with its samples and tests) is
# still there and untouched; this one builds only what a game links.

cmake_minimum_required(VERSION 3.16)
project(Rukus VERSION 0.1.0 LANGUAGES C CXX)

option(RUKUS_TESTS "Build Rukus's tests" ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release)
endif()

file(GLOB_RECURSE RUKUS_JOLT_SOURCES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/Jolt/*.cpp)

add_library(rukus STATIC src/rukus.cpp ${RUKUS_JOLT_SOURCES})
target_include_directories(rukus
	PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
	PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
target_compile_definitions(rukus PRIVATE $<$<NOT:$<CONFIG:Debug>>:NDEBUG>)
if(MSVC)
	target_compile_options(rukus PRIVATE /GR- /fp:precise /W3)
	target_compile_definitions(rukus PRIVATE _HAS_EXCEPTIONS=0)
else()
	# (no exceptions or run-time types, as Jolt builds; no fused multiply-add,
	# so a step's results match from one compiler to the next)
	target_compile_options(rukus PRIVATE -fno-rtti -fno-exceptions -ffp-contract=off)
	# (a 32-bit x86 build: Jolt needs SSE2, and its floating point the SSE
	# unit's, not the x87's, as the 64-bit builds have it)
	if(CMAKE_SIZEOF_VOID_P EQUAL 4 AND CMAKE_SYSTEM_PROCESSOR MATCHES "x86|AMD64|amd64|i.86")
		target_compile_options(rukus PRIVATE -msse2 -mfpmath=sse)
	endif()
endif()
find_package(Threads REQUIRED)
target_link_libraries(rukus PUBLIC Threads::Threads)

if(RUKUS_TESTS)
	enable_testing()
	foreach(test smoke joints contacts listeners filter_sleep bodies phantoms queries profiles h2_glitches)
		add_executable(rukus_${test} tests/${test}.c)
		target_link_libraries(rukus_${test} PRIVATE rukus)
		set_target_properties(rukus_${test} PROPERTIES LINKER_LANGUAGE CXX)
		if(NOT MSVC)
			target_link_libraries(rukus_${test} PRIVATE m)
		endif()
		add_test(NAME ${test} COMMAND rukus_${test})
	endforeach()
endif()
