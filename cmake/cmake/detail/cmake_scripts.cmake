function(vsm_add_cmake)
	cmake_parse_arguments(
		VSM_OPT
		""
		"FORCE_INCLUDE;PLATFORM"
		""
		${ARGN}
	)

	set(script_files "${VSM_OPT_UNPARSED_ARGUMENTS}")
	if(DEFINED VSM_OPT_FORCE_INCLUDE)
		list(APPEND script_files "${VSM_OPT_FORCE_INCLUDE}")
	endif()

	vsm_detail_add_directory_files(cmake_scripts "${script_files}")

	if(DEFINED VSM_OPT_PLATFORM)
		if(NOT "x${CMAKE_SYSTEM_NAME}" STREQUAL "x${VSM_OPT_PLATFORM}")
			return()
		endif()
	endif()

	install(FILES ${script_files} DESTINATION "cmake")
	if(DEFINED VSM_OPT_FORCE_INCLUDE)
		include("${CMAKE_CURRENT_SOURCE_DIR}/${VSM_OPT_FORCE_INCLUDE}")
	endif()
endfunction()
