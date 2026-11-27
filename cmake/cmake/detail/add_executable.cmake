set(vsm_detail_conf_keywords_for_exe

	N-SOURCES
	N-SOURCE_COMPILE_OPTIONS
	N-SOURCE_DEFINITIONS
	N-SOURCE_LINK_LIBRARIES
	N-SOURCE_VISUALIZERS

	N-PROPERTIES
)

function(vsm_add_executable name)
	set(keywords

		0-INTERNAL
		1-OUTPUT_NAME
	)

	vsm_detail_conf_parse(exe "${keywords}" ${ARGN})
	vsm_detail_add_target(add_executable exe ${name})

	target_include_directories(${target} PRIVATE source)
	target_link_libraries(${target} PRIVATE vsm_detail_cxx_options)

	set(executable_name "${target}")
	if(DEFINED VSM_OPT_OUTPUT_NAME)
		set(executable_name "${VSM_OPT_OUTPUT_NAME}")
		set_target_properties("${target}" PROPERTIES OUTPUT_NAME "${VSM_OPT_OUTPUT_NAME}")
	endif()

	if(NOT VSM_OPT_INTERNAL)
		vsm_add_cmake_package_setup(
			NAME vsm_import_executables
			INCLUDE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/scripts/import_executable_v1.cmake"
			CONTENT "vsm_detail_import_executable_v1(\"${name}\" \"${executable_name}\")\n"
		)
	endif()

	vsm_detail_configure(exe "${name}" "${target}")
endfunction()
