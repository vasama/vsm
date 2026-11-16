cmake_minimum_required(VERSION 3.24)
project(vsm_hash)

find_package(vsm.cmake REQUIRED)
vsm_define_package(vsm.hash)

vsm_add_library(
	vsm::hash

	HEADERS
		include/vsm/default_hash.hpp
		include/vsm/xxhash.hpp

	HEADER_LINK_LIBRARIES
		vsm::core
		xxHash::xxhash

	TEST_FRAMEWORK_LIBRARY
		Catch2::Catch2WithMain

	TEST_SOURCES
		source/vsm/test/hash_append.cpp
		source/vsm/test/policy.cpp
		source/vsm/test/xxhash.cpp
)
