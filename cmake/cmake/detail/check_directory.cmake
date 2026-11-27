function(vsm_detail_check_directory root_dir source_dir binary_dir)
	set(DIRTEST_ROOT_DIR "${root_dir}")
	set(DIRTEST_SOURCE_DIR "${source_dir}")
	set(DIRTEST_BINARY_DIR "${binary_dir}")
	include("${CMAKE_CURRENT_FUNCTION_LIST_DIR}/scripts/check_directory.cmake")
endfunction()

function(vsm_detail_add_directory_test)
	get_property(directory_test_set DIRECTORY PROPERTY "vsm_detail_check_directory" SET)

	if(NOT ${directory_test_set})
		file(REMOVE_RECURSE "${CMAKE_CURRENT_BINARY_DIR}/vsm_detail_check_directory")
		set_property(DIRECTORY PROPERTY "vsm_detail_check_directory" ON)

		cmake_language(
			EVAL CODE
			"
			cmake_language(
				DEFER DIRECTORY \"${CMAKE_SOURCE_DIR}\"
				CALL
				vsm_detail_check_directory
					\"${CMAKE_SOURCE_DIR}\"
					\"${CMAKE_CURRENT_SOURCE_DIR}\"
					\"${CMAKE_CURRENT_BINARY_DIR}\"
			)
			"
		)
	endif()
endfunction()

function(vsm_detail_add_directory_files file_set files)
	vsm_detail_add_directory_test()

	list(JOIN files "\n" lines)
	file(APPEND "${CMAKE_CURRENT_BINARY_DIR}/vsm_detail_check_directory/${file_set}.txt" "${lines}\n")
endfunction()

function(vsm_ignore_files)
	vsm_detail_add_directory_files("ignored" "${ARGN}")
endfunction()
