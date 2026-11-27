set(vsm_detail_conf_keywords_for_fuzztest

	N-SOURCES
	N-SOURCE_COMPILE_OPTIONS
	N-SOURCE_DEFINITIONS
	N-SOURCE_LINK_LIBRARIES
	N-SOURCE_VISUALIZERS

	N-PROPERTIES
)

function(vsm_add_fuzz_test subject_keyword subject)
	if(NOT "${subject_keyword}" STREQUAL "SUBJECT")
		message(FATAL_ERROR "The first argument must specify the subject")
	endif()

	set(keywords

		1-DICTIONARY
		N-TEST_INPUTS
	)

	vsm_detail_conf_parse(fuzztest "${keywords}" ${ARGN})

	if(BUILD_FUZZ_TESTING)
		vsm_detail_add_target(add_executable fuzztest "${subject}-fuzz-test")

		target_include_directories("${target}" PRIVATE source)
		target_link_libraries("${target}" PRIVATE vsm_detail_cxx_options)

		set(fuzzer_option "-fsanitize=fuzzer")
		if("${vsm_compiler_frontend}" STREQUAL "MSVC")
			set(fuzzer_option "/fsanitize=fuzzer")
		endif()

		target_compile_options("${target}" PRIVATE "${fuzzer_option}")
		target_link_options("${target}" PRIVATE "${fuzzer_option}")
	endif()

	set(test_name "Fuzz test - ${subject}")
	set(test_options "-runs=0")
	set(test_input_files)

	if(DEFINED VSM_OPT_DICTIONARY)
		if(BUILD_FUZZ_TESTING)
			cmake_path(
				ABSOLUTE_PATH VSM_OPT_DICTIONARY
				NORMALIZE
				OUTPUT_VARIABLE dictionary_path)

			list(APPEND test_options "-dict=${dictionary_path}")
		endif()

		vsm_detail_add_directory_files("ignored" "${VSM_OPT_DICTIONARY}")
	endif()

	if(NOT "${VSM_OPT_TEST_INPUTS}" STREQUAL "")
		foreach(test_input_file ${VSM_OPT_TEST_INPUTS})
			cmake_path(ABSOLUTE_PATH test_input_file NORMALIZE)

			if(EXISTS "${test_input_file}")
				if(IS_DIRECTORY "${test_input_file}")
					message(SEND_ERROR "Fuzz test input is a directory: '${test_input_file}'")
				else()
					list(APPEND test_input_files "${test_input_file}")
				endif()
			else()
				message(SEND_ERROR "Fuzz test input does not exist: '${test_input_file}'")
			endif()
		endforeach()

		vsm_detail_add_directory_files("ignored" "${VSM_OPT_TEST_INPUTS}")
	endif()

	if(BUILD_FUZZ_TESTING)
		add_test(
			NAME "${test_name}"
			COMMAND "${target}" ${test_options} ${test_input_files}
		)

		set_tests_properties("${test_name}" PROPERTIES LABELS "fuzz-test")

		if("${VSM_OPT_TEST_INPUTS}" STREQUAL "")
			set_tests_properties("${test_name}" PROPERTIES DISABLED ON)
		endif()
	endif()

	if(NOT BUILD_FUZZ_TESTING)
		set(vsm_detail_conf_enable OFF)
	endif()

	vsm_detail_configure(fuzztest "" "${target}")
endfunction()
