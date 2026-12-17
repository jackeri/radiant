# Makes a self-contained application from build/install/ (the target package-macos runs it):
#   Contents/MacOS/Radiant         the ImGui editor
#   Contents/Resources/            the data files, modules/, plugins/, gamepacks/ (the editor's app path)
#   Contents/Frameworks/           the libraries they use that are not part of macOS (Homebrew's)
# The libraries' load paths are changed to @executable_path/../Frameworks/ (install_name_tool) and every
# binary is signed again, ad hoc (codesign -s -: changing a binary breaks its signature, and Apple
# silicon runs only signed code). The Qt editor and its files are left out.
#
# cmake -DNAME=<of the application> -DINSTALL=<build/install> -DOUT=<folder for it> -P package.cmake

cmake_minimum_required(VERSION 3.20)

set(SOURCE_APP ${INSTALL}/${NAME}.app)
set(APP ${OUT}/${NAME}.app)
if(NOT EXISTS ${SOURCE_APP}/Contents/MacOS/${NAME})
	message(FATAL_ERROR "${SOURCE_APP} is missing: build radiant-imgui first")
endif()

file(REMOVE_RECURSE ${APP})
file(MAKE_DIRECTORY ${APP}/Contents/Frameworks)
file(COPY ${SOURCE_APP}/Contents DESTINATION ${APP})

# the data files, modules and plugins: build/install without the Qt editor and the app bundle
file(GLOB items RELATIVE ${INSTALL} ${INSTALL}/*)
list(REMOVE_ITEM items "${NAME}.app" radiant qt.conf themes settings)
foreach(item ${items})
	file(COPY ${INSTALL}/${item} DESTINATION ${APP}/Contents/Resources)
endforeach()

# ---- libraries --------------------------------------------------------------

function(macho_dependencies file result) # the libraries \p file loads that are not part of macOS
	execute_process(COMMAND otool -L ${file} OUTPUT_VARIABLE text COMMAND_ERROR_IS_FATAL ANY)
	string(REPLACE "\n" ";" lines "${text}")
	list(REMOVE_AT lines 0) # the file's name
	set(list "")
	foreach(line ${lines})
		string(STRIP "${line}" line)
		string(REGEX REPLACE " \\(compatibility.*" "" path "${line}")
		if(path AND NOT path MATCHES "^(/usr/lib/|/System/|@executable_path/)")
			list(APPEND list ${path})
		endif()
	endforeach()
	set(${result} ${list} PARENT_SCOPE)
endfunction()

file(GLOB_RECURSE binaries ${APP}/Contents/Resources/*.dylib)
list(APPEND binaries ${APP}/Contents/MacOS/${NAME})
file(GLOB compilers ${APP}/Contents/Resources/q3map2.*) # the map compiler, if RADIANT_Q3MAP2 gave one
list(APPEND binaries ${compilers})

# copy every library needed, and the ones they need
set(todo ${binaries})
set(libraries "")
while(todo)
	list(POP_FRONT todo file)
	macho_dependencies(${file} dependencies)
	foreach(dependency ${dependencies})
		if(dependency MATCHES "^@")
			message(FATAL_ERROR "${file} loads ${dependency}: relative load paths are not handled")
		endif()
		get_filename_component(name ${dependency} NAME)
		if(NOT EXISTS ${APP}/Contents/Frameworks/${name})
			file(REAL_PATH ${dependency} real)
			file(COPY_FILE ${real} ${APP}/Contents/Frameworks/${name})
			file(CHMOD ${APP}/Contents/Frameworks/${name} PERMISSIONS OWNER_READ OWNER_WRITE OWNER_EXECUTE GROUP_READ GROUP_EXECUTE WORLD_READ WORLD_EXECUTE)
			list(APPEND libraries ${APP}/Contents/Frameworks/${name})
			list(APPEND todo ${APP}/Contents/Frameworks/${name})
		endif()
	endforeach()
endwhile()

# point every binary at the copies, then sign it
foreach(file ${binaries} ${libraries})
	macho_dependencies(${file} dependencies)
	set(changes "")
	foreach(dependency ${dependencies})
		get_filename_component(name ${dependency} NAME)
		list(APPEND changes -change ${dependency} @executable_path/../Frameworks/${name})
	endforeach()
	if(file IN_LIST libraries)
		get_filename_component(name ${file} NAME)
		list(APPEND changes -id @executable_path/../Frameworks/${name})
	endif()
	if(changes)
		execute_process(COMMAND install_name_tool ${changes} ${file} ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)
	endif()
	execute_process(COMMAND codesign --force --sign - ${file} OUTPUT_QUIET ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)
endforeach()
execute_process(COMMAND codesign --force --sign - ${APP} OUTPUT_QUIET ERROR_QUIET COMMAND_ERROR_IS_FATAL ANY)

list(LENGTH libraries count)
message(STATUS "Made ${APP} (${count} libraries in Contents/Frameworks)")
