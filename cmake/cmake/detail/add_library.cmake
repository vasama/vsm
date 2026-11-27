set(vsm_detail_conf_keywords_for_lib

	N-HEADERS
	N-HEADER_DEFINITIONS
	N-HEADER_LINK_LIBRARIES
	N-HEADER_VISUALIZERS

	N-SOURCES
	N-SOURCE_COMPILE_OPTIONS
	N-SOURCE_DEFINITIONS
	N-SOURCE_LINK_LIBRARIES
	N-SOURCE_VISUALIZERS

	N-TEST_SOURCES
	N-TEST_LINK_LIBRARIES
	1-TEST_FRAMEWORK_LIBRARY

	N-INTERNAL_LINK_LIBRARIES

	N-PROPERTIES
)

function(vsm_add_library name)
	set(keywords

		0-INTERNAL
		0-OBJECT_LIBRARY
		0-COMPILED_LIBRARY
		1-OUTPUT_NAME
	)

	vsm_detail_conf_parse(lib "${keywords}" ${ARGN})

	set(is_compiled_library OFF)
	if(DEFINED VSM_OPT_SOURCES OR VSM_OPT_OBJECT_LIBRARY OR VSM_OPT_COMPILED_LIBRARY)
		set(is_compiled_library ON)
	endif()

	set(add_library_args "")
	set(public_keyword PUBLIC)

	if(NOT "${is_compiled_library}")
		list(APPEND add_library_args INTERFACE)
		set(public_keyword INTERFACE)
	endif()

	if(VSM_OPT_OBJECT_LIBRARY)
		list(APPEND add_library_args "OBJECT")
	endif()

	vsm_detail_add_target(add_library lib "${name}" ${add_library_args})
	target_include_directories("${target}" "${public_keyword}" include)

	if("${is_compiled_library}")
		target_include_directories("${target}" PRIVATE source)
		target_link_libraries("${target}" PRIVATE vsm_detail_cxx_options)
	endif()

	if(VSM_OPT_OBJECT_LIBRARY)
		install(TARGETS "${target}" OBJECTS DESTINATION "obj")
	endif()

	if(DEFINED VSM_OPT_OUTPUT_NAME)
		set_target_properties("${target}" PROPERTIES OUTPUT_NAME "${VSM_OPT_OUTPUT_NAME}")
	endif()

	set(vsm_detail_conf_public "${public_keyword}")
	vsm_detail_configure(lib "${name}" "${target}")
endfunction()
