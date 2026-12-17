# The version comes from the latest git tag named v<year>.<month>.<patch>, like v2026.12.0 (no zero before the month):
#   RADIANT_VERSION_NUMBER  2026.12.0, for macOS and Windows, which want numbers only
#   RADIANT_VERSION         2026.12.0 on the tagged commit, 2026.12.0-<commits after the tag>-g<hash> after it
# Without such a tag the number is 0.0.0.

set(RADIANT_VERSION_NUMBER 0.0.0)
set(RADIANT_VERSION 0.0.0-unknown)

find_package(Git QUIET)
if(GIT_FOUND)
	function(git_output result) # the output of git with the other arguments; empty if it fails
		execute_process(COMMAND ${GIT_EXECUTABLE} ${ARGN} WORKING_DIRECTORY ${CMAKE_CURRENT_LIST_DIR}
			OUTPUT_VARIABLE output RESULT_VARIABLE failed OUTPUT_STRIP_TRAILING_WHITESPACE ERROR_QUIET)
		if(failed)
			set(output "")
		endif()
		set(${result} "${output}" PARENT_SCOPE)
	endfunction()

	git_output(describe describe --tags --long --match "v[0-9]*")
	if(describe MATCHES "^v([0-9]+\\.[0-9]+\\.[0-9]+)(.*)-([0-9]+)-(g[0-9a-f]+)$")
		set(RADIANT_VERSION_NUMBER ${CMAKE_MATCH_1})
		set(RADIANT_VERSION ${CMAKE_MATCH_1}${CMAKE_MATCH_2})
		if(NOT CMAKE_MATCH_3 EQUAL 0)
			string(APPEND RADIANT_VERSION -${CMAKE_MATCH_3}-${CMAKE_MATCH_4})
		endif()
	else()
		message(STATUS "No git tag like v2026.12.0 found: the version is ${RADIANT_VERSION_NUMBER}")
		git_output(hash rev-parse --short HEAD)
		if(hash)
			set(RADIANT_VERSION 0.0.0-g${hash})
		endif()
	endif()

	# configure again after a commit (logs/HEAD), a change of branch or a new tag
	git_output(git_dir rev-parse --absolute-git-dir)
	foreach(file HEAD logs/HEAD packed-refs refs/tags)
		if(git_dir AND EXISTS ${git_dir}/${file})
			set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${git_dir}/${file})
		endif()
	endforeach()
endif()

message(STATUS "Version ${RADIANT_VERSION}")
