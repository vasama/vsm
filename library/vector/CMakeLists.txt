cmake_minimum_required(VERSION 3.24)
project(vsm_vector)

find_package(vsm.cmake REQUIRED)
vsm_define_package(vsm.vector)

vsm_add_library(
	vsm::vector

	HEADERS
		include/vsm/vector.hpp

	HEADER_VISUALIZERS
		visualizers/vsm/vector.natvis

	HEADER_LINK_LIBRARIES
		vsm::algorithm
		vsm::core

	TEST_FRAMEWORK_LIBRARY
		Catch2::Catch2WithMain

	TEST_SOURCES
		source/vsm/test/vector.cpp

	TEST_LINK_LIBRARIES
		vsm::testing::allocator
		vsm::testing::core
)
