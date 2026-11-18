cmake_minimum_required(VERSION 3.24)
project(vsm_intrusive)

find_package(vsm.cmake REQUIRED)
vsm_define_package(vsm.intrusive)

vsm_add_library(
	vsm::intrusive

	HEADERS
		include/vsm/intrusive/avl_tree.hpp
		include/vsm/intrusive/forward_list.hpp
		include/vsm/intrusive/heap.hpp
		include/vsm/intrusive/link.hpp
		include/vsm/intrusive/list.hpp
		include/vsm/intrusive/mpsc_queue.hpp
		include/vsm/intrusive/rb_tree.hpp
		include/vsm/intrusive/wb_tree.hpp

	SOURCES
		source/vsm/intrusive/impl/avl_tree.cpp
		source/vsm/intrusive/impl/forward_list.cpp
		source/vsm/intrusive/impl/heap.cpp
		source/vsm/intrusive/impl/list.cpp
		source/vsm/intrusive/impl/mpsc_queue.cpp
		source/vsm/intrusive/impl/rb_tree.cpp
		source/vsm/intrusive/impl/wb_tree.cpp

	HEADER_LINK_LIBRARIES
		vsm::core
		vsm::container_core
		vsm::pointer_tagging

	TEST_FRAMEWORK_LIBRARY
		Catch2::Catch2WithMain

	TEST_SOURCES
		source/vsm/intrusive/test/elements.hpp
		source/vsm/intrusive/test/tree.hpp

		source/vsm/intrusive/test/avl_tree.cpp
		source/vsm/intrusive/test/forward_list.cpp
		source/vsm/intrusive/test/heap.cpp
		source/vsm/intrusive/test/list.cpp
		source/vsm/intrusive/test/mpsc_queue.cpp
		source/vsm/intrusive/test/rb_tree.cpp
		source/vsm/intrusive/test/wb_tree.cpp
)
