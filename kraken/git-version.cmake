# Modified by Kraken contributors on 2026-12-20 for Arcadia and for Kraken's name.
set(KRAKEN_GIT_VERSION "local_build")
set(KRAKEN_GIT_BRANCH "local_build")
set(KRAKEN_GIT_FULL_BRANCH "local_build")

find_package(Git)
if(GIT_FOUND AND EXISTS "${CMAKE_SOURCE_DIR}/.git/")
	execute_process(COMMAND ${GIT_EXECUTABLE} rev-list HEAD --count
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		RESULT_VARIABLE exit_code
		OUTPUT_VARIABLE KRAKEN_GIT_VERSION)
	if(NOT ${exit_code} EQUAL 0)
		message(WARNING "git rev-list failed, unable to include version.")
	endif()
	execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --short=8 HEAD
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		RESULT_VARIABLE exit_code
		OUTPUT_VARIABLE GIT_VERSION_)
	if(NOT ${exit_code} EQUAL 0)
		message(WARNING "git rev-parse failed, unable to include version.")
	endif()
	execute_process(COMMAND ${GIT_EXECUTABLE} rev-parse --abbrev-ref HEAD
		WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
		RESULT_VARIABLE exit_code
		OUTPUT_VARIABLE KRAKEN_GIT_BRANCH)
	if(NOT ${exit_code} EQUAL 0)
		message(WARNING "git rev-parse failed, unable to include git branch.")
	endif()

	string(STRIP ${KRAKEN_GIT_VERSION} KRAKEN_GIT_VERSION)
	string(STRIP ${GIT_VERSION_} GIT_VERSION_)
	string(STRIP ${KRAKEN_GIT_VERSION}-${GIT_VERSION_} KRAKEN_GIT_VERSION)
	string(STRIP ${KRAKEN_GIT_BRANCH} KRAKEN_GIT_BRANCH)
else()
	message(WARNING "git not found, unable to include version.")
endif()

function(gen_git_version kraken_src_dir)
	set(GIT_VERSION_FILE "${kraken_src_dir}/git-version.h")
	set(GIT_VERSION_UPDATE "1")

	# These environment variables are defined by CI
	# BUILD_REPOSITORY_NAME will look like "Rabiehw1/Kraken"
	# BUILD_SOURCEBRANCHNAME will look like "main"
	if (DEFINED ENV{BUILD_REPOSITORY_NAME} AND NOT "$ENV{BUILD_REPOSITORY_NAME}" STREQUAL "")
		set(KRAKEN_GIT_FULL_BRANCH "$ENV{BUILD_REPOSITORY_NAME}/$ENV{BUILD_SOURCEBRANCHNAME}")
	endif()

	message(STATUS "KRAKEN_GIT_VERSION: " ${KRAKEN_GIT_VERSION})
	message(STATUS "KRAKEN_GIT_BRANCH: " ${KRAKEN_GIT_BRANCH})
	message(STATUS "KRAKEN_GIT_FULL_BRANCH: " ${KRAKEN_GIT_FULL_BRANCH})

	if(EXISTS ${GIT_VERSION_FILE})
		# Don't update if marked not to update.
		file(STRINGS ${GIT_VERSION_FILE} match
			REGEX "KRAKEN_GIT_VERSION_NO_UPDATE 1")
		if(NOT "${match}" STREQUAL "")
			set(GIT_VERSION_UPDATE "0")
		endif()

		# Don't update if it's already the same.
		file(STRINGS ${GIT_VERSION_FILE} match
			REGEX "${KRAKEN_GIT_VERSION}")
		if(NOT "${match}" STREQUAL "")
			set(GIT_VERSION_UPDATE "0")
		endif()
	endif()

	set(code_string "// This is a generated file.\n\n"
		"#define KRAKEN_GIT_VERSION \"${KRAKEN_GIT_VERSION}\"\n"
		"#define KRAKEN_GIT_BRANCH \"${KRAKEN_GIT_BRANCH}\"\n"
		"#define KRAKEN_GIT_FULL_BRANCH \"${KRAKEN_GIT_FULL_BRANCH}\"\n\n"
		"// If you don't want this file to update/recompile, change to 1.\n"
		"#define KRAKEN_GIT_VERSION_NO_UPDATE 0\n")

	if ("${GIT_VERSION_UPDATE}" EQUAL "1")
		file(WRITE ${GIT_VERSION_FILE} ${code_string})
	endif()
endfunction()
