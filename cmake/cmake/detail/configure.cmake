# TODO: FOLDER and OUTPUT_NAME are subsumed by PROPERTIES.
#       Get rid of the former two if possible.
#       OUTPUT_NAME is also used for the import_executable_v1 script.


##==----------------------- Default option handlers ------------------------==##

function(vsm_detail_conf_opt_def_HEADERS)
	vsm_detail_add_file_set(
		FILE_SET "HEADERS"
		TYPE "HEADERS"
		BASE_DIR "include"
		FILES ${ARGN}
		#TODO: Revisit this: DESTINATION "${target}" # Install in subdirectory: include/target/...
	)
endfunction()

function(vsm_detail_conf_opt_def_SOURCES)
	if(vsm_detail_conf_enable)
		target_sources(${vsm_detail_conf_target} PRIVATE ${ARGN})
	endif()

	vsm_detail_add_directory_files("sources" "${ARGN}")
endfunction()

function(vsm_detail_conf_opt_def_SOURCE_VISUALIZERS)
	message(SEND_ERROR "Source visualizers are not yet supported")
endfunction()

function(vsm_detail_conf_opt_def_HEADER_VISUALIZERS)
	vsm_detail_add_file_set(
		FILE_SET "visualizers"
		TYPE "HEADERS"
		BASE_DIR "visualizers"
		FILES "${ARGN}"
		CONFIGURE_VAR configure_visualizers
	)

	if(${configure_visualizers}) # Configure visualizer export
		get_property(
			package_name
			DIRECTORY "${PROJECT_SOURCE_DIR}"
			PROPERTY vsm_detail_package_name)

		set(arguments "${ARGN}")
		list(TRANSFORM arguments REPLACE "^visualizers/" "")
		list(PREPEND arguments "${package_name}")
		list(TRANSFORM arguments PREPEND "\"")
		list(TRANSFORM arguments APPEND "\"")
		string(JOIN " " arguments ${arguments})

		if(NOT VSM_OPT_INTERNAL)
			vsm_add_cmake_package_setup(
				NAME vsm_import_visualizers
				INCLUDE "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/scripts/import_visualizers_v1.cmake"
				CONTENT "vsm_detail_import_visualizers_v1(${arguments})\n"
			)
		endif()
	endif()
endfunction()

function(vsm_detail_conf_opt_def_HEADER_LINK_LIBRARIES)
	if(vsm_detail_conf_enable)
		target_link_libraries(${vsm_detail_conf_target} ${vsm_detail_conf_public} ${ARGN})
	endif()
endfunction()

function(vsm_detail_conf_opt_def_SOURCE_LINK_LIBRARIES)
	if(vsm_detail_conf_enable)
		target_link_libraries(${vsm_detail_conf_target} PRIVATE ${ARGN})
	endif()
endfunction()

function(vsm_detail_conf_opt_def_HEADER_DEFINITIONS)
	if(vsm_detail_conf_enable)
		target_compile_definitions(${vsm_detail_conf_target} ${vsm_detail_conf_public} ${ARGN})
	endif()
endfunction()

function(vsm_detail_conf_opt_def_SOURCE_DEFINITIONS)
	if(vsm_detail_conf_enable)
		target_compile_definitions(${vsm_detail_conf_target} PRIVATE ${ARGN})
	endif()
endfunction()

function(vsm_detail_conf_opt_def_SOURCE_COMPILE_OPTIONS)
	if(vsm_detail_conf_enable)
		target_compile_options(${vsm_detail_conf_target} PRIVATE ${ARGN})
	endif()
endfunction()

function(vsm_detail_conf_opt_def_TEST_SOURCES)
	if(vsm_detail_conf_enable)
		get_target_property(test_target ${vsm_detail_conf_target} vsm_detail_test_target)

		if(${test_target} STREQUAL "test_target-NOTFOUND")
			set(test_target ${vsm_detail_conf_target}_test_suite)
			set_property(TARGET ${vsm_detail_conf_target} PROPERTY vsm_detail_test_target ${test_target})

			get_property(
				test_suite_target
				DIRECTORY "${PROJECT_SOURCE_DIR}"
				PROPERTY vsm_detail_test_suite_target
			)

			if("${test_suite_target}" STREQUAL "")
				add_executable(${test_target})
				add_executable(${vsm_detail_conf_name}-test-suite ALIAS ${test_target})
				add_test(${vsm_detail_conf_target} ${test_target})

				set_target_properties(${test_target} PROPERTIES FOLDER "TestSuiteExecutables")
			else()
				add_library(${test_target} OBJECT)
				add_library(${vsm_detail_conf_name}-test-suite ALIAS ${test_target})
				target_link_libraries(${test_suite_target} PRIVATE ${test_target})
				set_target_properties(${test_target} PROPERTIES FOLDER "TestSuiteComponents")
			endif()

			target_include_directories(${test_target} PRIVATE source)
			target_link_libraries(${test_target} PRIVATE ${vsm_detail_conf_target} vsm_detail_cxx_options)
		endif()

		target_sources(${test_target} PRIVATE ${ARGN})
	endif()

	vsm_detail_add_directory_files("sources" "${ARGN}")
endfunction()

function(vsm_detail_conf_opt_def_TEST_LINK_LIBRARIES)
	if(vsm_detail_conf_enable)
		get_target_property(test_target ${vsm_detail_conf_target} vsm_detail_test_target)

		if(NOT ${test_target} STREQUAL "test_target-NOTFOUND")
			target_link_libraries(${test_target} PRIVATE ${ARGN})
		else()
			message(SEND_ERROR "Cannot specify test link libraries for target ${vsm_detail_conf_target} without test sources.")
		endif()
	endif()
endfunction()

function(vsm_detail_conf_opt_def_TEST_FRAMEWORK_LIBRARY)
	if(vsm_detail_conf_enable)
		get_target_property(test_target ${vsm_detail_conf_target} vsm_detail_test_target)

		if(NOT ${test_target} STREQUAL "test_target-NOTFOUND")
			target_link_libraries(${test_target} PRIVATE "${ARGN}")
		else()
			message(SEND_ERROR "Cannot specify test framework library for target ${vsm_detail_conf_target} without test sources.")
		endif()
	endif()
endfunction()

function(vsm_detail_conf_opt_def_INTERNAL_LINK_LIBRARIES)
	if(vsm_detail_conf_enable)
		target_link_libraries(${vsm_detail_conf_target} PRIVATE ${ARGN})

		get_target_property(test_target ${vsm_detail_conf_target} vsm_detail_test_target)
		if(NOT ${test_target} STREQUAL "test_target-NOTFOUND")
			target_link_libraries(${test_target} PRIVATE ${ARGN})
		endif()
	endif()
endfunction()

function(vsm_detail_conf_opt_def_PROPERTIES)
	if(vsm_detail_conf_enable)
		set_target_properties(${vsm_detail_conf_target} PROPERTIES ${ARGN})
	endif()
endfunction()


##==----------------------- Implementation functions -----------------------==##

function(vsm_detail_conf_parse_keywords type user_keywords)
	set(type_keywords "")
	if(DEFINED vsm_detail_conf_keywords_for_${type})
		set(type_keywords ${vsm_detail_conf_keywords_for_${type}})
	endif()

	foreach(keywords_var type_keywords user_keywords)
		foreach(keyword ${${keywords_var}})
			string(REGEX MATCH "([01N])-([_A-Z0-9]+)" match ${keyword})

			if("${match}" STREQUAL "")
				message(FATAL_ERROR "Invalid keyword specification: '${keyword}'")
			endif()

			string(TOLOWER "${CMAKE_MATCH_1}" group)

			list(APPEND "${keywords_var}_x" "${CMAKE_MATCH_2}")
			list(APPEND "${keywords_var}_${group}" "${CMAKE_MATCH_2}")
		endforeach()
	endforeach()

	set(full_keywords_0 "${type_keywords_0}")
	set(full_keywords_1 "${type_keywords_1}")
	set(full_keywords_n "${type_keywords_n}")

	list(APPEND full_keywords_0 ${user_keywords_0})
	list(APPEND full_keywords_1 ${user_keywords_1})
	list(APPEND full_keywords_n ${user_keywords_n})

	set(vsm_detail_conf_keywords   "${type_keywords_x}" PARENT_SCOPE)
	set(vsm_detail_conf_keywords_0 "${full_keywords_0}" PARENT_SCOPE)
	set(vsm_detail_conf_keywords_1 "${full_keywords_1}" PARENT_SCOPE)
	set(vsm_detail_conf_keywords_n "${full_keywords_n}" PARENT_SCOPE)
endfunction()

macro(vsm_detail_conf_parse type user_keywords)
	vsm_detail_conf_parse_keywords("${type}" "${user_keywords}")

	cmake_parse_arguments(
		VSM_OPT
		"${vsm_detail_conf_keywords_0}"
		"${vsm_detail_conf_keywords_1}"
		"${vsm_detail_conf_keywords_n}"
		${ARGN}
	)

	if(DEFINED VSM_OPT_UNPARSED_ARGUMENTS)
		list(TRANSFORM VSM_OPT_UNPARSED_ARGUMENTS PREPEND "  ")
		list(TRANSFORM VSM_OPT_UNPARSED_ARGUMENTS APPEND "\n")
		string(JOIN "" VSM_OPT_UNPARSED_ARGUMENTS ${VSM_OPT_UNPARSED_ARGUMENTS})

		message(SEND_ERROR "vsm_configure: unrecognized arguments:\n${VSM_OPT_UNPARSED_ARGUMENTS}")
	endif()
endmacro()

function(vsm_detail_configure target_type name target)
	set(vsm_detail_conf_name "${name}")
	set(vsm_detail_conf_target "${target}")

	if(NOT DEFINED vsm_detail_conf_enable)
		set(vsm_detail_conf_enable ON)
	endif()

	if(NOT DEFINED vsm_detail_conf_public)
		set(vsm_detail_conf_public PUBLIC)
	endif()

	foreach(keyword ${vsm_detail_conf_keywords})
		if(DEFINED "VSM_OPT_${keyword}")
			set(override "vsm_detail_conf_opt_${target_type}_${keyword}")
			if(COMMAND "${override}")
				cmake_language(CALL "${override}" ${VSM_OPT_${keyword}})
			else()
				cmake_language(CALL "vsm_detail_conf_opt_def_${keyword}" ${VSM_OPT_${keyword}})
			endif()
		endif()
	endforeach()
endfunction()


function(vsm_detail_add_file_set)
	cmake_parse_arguments(
		VSM_OPT2
		""
		"FILE_SET;TYPE;BASE_DIR;DESTINATION;CONFIGURE_VAR"
		"FILES"
		${ARGN}
	)

	set(configure OFF)

	if(vsm_detail_conf_enable)
		target_sources(
			"${target}"
			"${vsm_detail_conf_public}"
			FILE_SET "${VSM_OPT2_FILE_SET}"
			TYPE "${VSM_OPT2_TYPE}"
			BASE_DIRS "${VSM_OPT2_BASE_DIR}"
			FILES "${VSM_OPT2_FILES}"
		)

		get_target_property(
			"install"
			"${target}"
			"vsm_detail_install_${VSM_OPT2_FILE_SET}"
		)

		if("${install}" STREQUAL "install-NOTFOUND")
			set_property(
				TARGET "${target}"
				PROPERTY "vsm_detail_install_${VSM_OPT2_FILE_SET}" ""
			)

			set(destination "${VSM_OPT2_BASE_DIR}")
			if(DEFINED VSM_OPT2_DESTINATION)
				set(destination "${destination}/${VSM_OPT2_DESTINATION}")
			endif()

			install(
				TARGETS "${target}"
				FILE_SET "${VSM_OPT2_FILE_SET}"
				DESTINATION "${destination}"
			)

			set(configure ON)
		endif()
	endif()

	string(TOLOWER "${VSM_OPT2_FILE_SET}" directory_test_file_set)
	vsm_detail_add_directory_files("${directory_test_file_set}" "${VSM_OPT2_FILES}")

	if(DEFINED VSM_OPT2_CONFIGURE_VAR)
		set("${VSM_OPT2_CONFIGURE_VAR}" ${configure} PARENT_SCOPE)
	endif()
endfunction()

function(vsm_detail_sanitize_target_name target out_target)
	string(REPLACE "::" "_" target "${target}")
	string(REPLACE "+" "_" target "${target}")
	string(REPLACE "-" "_" target "${target}")
	string(REPLACE "." "_" target "${target}")
	string(REPLACE " " "_" target "${target}")
	set("${out_target}" "${target}" PARENT_SCOPE)
endfunction()

function(vsm_detail_add_target function type name)
	vsm_detail_add_directory_test()

	vsm_detail_sanitize_target_name("${name}" target)

	cmake_language(CALL ${function} "${target}" ${ARGN})
	set_target_properties("${target}" PROPERTIES vsm_detail_target_type "${type}")

	if(NOT "x${target}" STREQUAL "x${name}")
		cmake_language(CALL ${function} "${name}" ALIAS "${target}")
	endif()

	set(target ${target} PARENT_SCOPE)
endfunction()


##==------------------------------ Public API ------------------------------==##

# Further configure an existingtarget.
# The set of available keywords is dependent on the type of target.
#
# Use PLATFORM Windows|Linux|Darwin|... to set platform constraints.
function(vsm_configure name)
	get_target_property(target_type ${name} vsm_detail_target_type)
	if("${target_type}" STREQUAL "type-NOTFOUND")
		message(SEND_ERROR "Target '${target}' was not defined using vsm_add_xxx")
		return()
	endif()

	set(keywords

		1-PLATFORM
	)

	vsm_detail_conf_parse("${target_type}" "${keywords}" ${ARGN})
	vsm_detail_sanitize_target_name("${name}" target)

	get_target_property(interface_type "${target}" TYPE)
	if(${interface_type} STREQUAL INTERFACE_LIBRARY)
		set(vsm_detail_conf_public INTERFACE)
	endif()

	if(DEFINED VSM_OPT_PLATFORM)
		if(NOT "x${CMAKE_SYSTEM_NAME}" STREQUAL "x${VSM_OPT_PLATFORM}")
			set(vsm_detail_conf_enable OFF)
		endif()
	endif()

	vsm_detail_configure("${target_type}" "${name}" "${target}")
endfunction()
