cmake_minimum_required(VERSION 3.20)
project(radiant-imgui LANGUAGES C CXX)

# Editor, modules and plugins. The map compilers in tools/ are out of scope (q3map2 is ported in a separate project).
#
# Configure on macOS (Homebrew):
#   cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=/opt/homebrew/opt/qt@5
#   cmake --build build
# The runnable tree is build/install/ (editor, modules/, plugins/, data files).

# The name of the editor, only here: windows, menus and messages, the macOS application, the folder of the settings.
set(RADIANT_APP_NAME "Radiant")
# After a change of the name: the names before it, the newest first, with commas between. The settings are copied from
# the folder of the first one found.
set(RADIANT_FORMER_APP_NAMES "")
if(NOT RADIANT_APP_NAME MATCHES "^[A-Za-z0-9][A-Za-z0-9 _-]*$")
	message(FATAL_ERROR "RADIANT_APP_NAME is also the name of files: only letters, digits, spaces, _ and -")
endif()
# The version: RADIANT_VERSION and RADIANT_VERSION_NUMBER, from the git tag
include(cmake/git_version.cmake)
set(RADIANT_ABOUTMSG "Custom build" CACHE STRING "Text shown in the About dialog")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "" FORCE)
endif()

set(RADIANT_OUT ${CMAKE_BINARY_DIR}/install)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${RADIANT_OUT})

# ---- dependencies -----------------------------------------------------------

# The Qt editor (radiant) and the Qt dialogs of the plugins. OFF: only the ImGui editor, and Qt is not needed.
option(RADIANT_QT "Build the Qt editor too" ON)
if(RADIANT_QT)
	find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets Svg)
	find_package(glfw3 3.3 QUIET)
else()
	find_package(glfw3 3.3 REQUIRED)
endif()
find_package(OpenGL REQUIRED)
find_package(LibXml2 REQUIRED)
find_package(ZLIB REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(GLIB REQUIRED IMPORTED_TARGET glib-2.0)

# assimp: the in-tree copy (libs/assimp, carries Radiant's fixes) built with ExternalProject_Add,
# or the system one through pkg-config.
option(RADIANT_SYSTEM_ASSIMP "Use the system assimp instead of building libs/assimp" OFF)
if(RADIANT_SYSTEM_ASSIMP)
	pkg_check_modules(ASSIMP REQUIRED IMPORTED_TARGET assimp)
	add_library(radiant_assimp INTERFACE)
	target_link_libraries(radiant_assimp INTERFACE PkgConfig::ASSIMP)
else()
	include(ExternalProject)
	set(ASSIMP_PREFIX ${CMAKE_BINARY_DIR}/assimp)
	set(ASSIMP_LIBRARY ${ASSIMP_PREFIX}/lib/${CMAKE_STATIC_LIBRARY_PREFIX}assimp${CMAKE_STATIC_LIBRARY_SUFFIX})
	ExternalProject_Add(assimp_external
		SOURCE_DIR ${CMAKE_SOURCE_DIR}/libs/assimp
		INSTALL_DIR ${ASSIMP_PREFIX}
		BUILD_ALWAYS ON
		CMAKE_ARGS
			-DCMAKE_INSTALL_PREFIX=<INSTALL_DIR>
			-DCMAKE_BUILD_TYPE=Release
			-DCMAKE_C_COMPILER=${CMAKE_C_COMPILER}
			-DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
			-DCMAKE_OSX_ARCHITECTURES=${CMAKE_OSX_ARCHITECTURES}
			-DCMAKE_POSITION_INDEPENDENT_CODE=ON
			-DCMAKE_POLICY_VERSION_MINIMUM=3.5
			-DBUILD_SHARED_LIBS=OFF
			-DASSIMP_BUILD_ZLIB=OFF
			-DASSIMP_BUILD_MINIZIP=ON
			-DASSIMP_NO_EXPORT=ON
			-DASSIMP_BUILD_ASSIMP_TOOLS=OFF
			-DASSIMP_BUILD_SAMPLES=OFF
			-DASSIMP_BUILD_TESTS=OFF
			-DASSIMP_BUILD_DOCS=OFF
			-DASSIMP_INSTALL_PDB=OFF
			-DASSIMP_INJECT_DEBUG_POSTFIX=OFF
			-DASSIMP_WARNINGS_AS_ERRORS=OFF
			-DASSIMP_IGNORE_GIT_HASH=ON
			-DASSIMP_BUILD_IFC_IMPORTER=OFF
			-DASSIMP_BUILD_C4D_IMPORTER=OFF
		BUILD_BYPRODUCTS ${ASSIMP_LIBRARY})
	file(MAKE_DIRECTORY ${ASSIMP_PREFIX}/include)
	add_library(radiant_assimp INTERFACE)
	add_dependencies(radiant_assimp assimp_external)
	target_include_directories(radiant_assimp INTERFACE ${ASSIMP_PREFIX}/include)
	target_link_libraries(radiant_assimp INTERFACE ${ASSIMP_LIBRARY} ZLIB::ZLIB)
endif()

# ---- common compile settings ------------------------------------------------

add_library(radiant_common INTERFACE)
# version.h: a header and not a definition, as only the files that include it are compiled again after a commit
configure_file(cmake/version.h.in ${CMAKE_BINARY_DIR}/generated/version.h @ONLY)
target_include_directories(radiant_common INTERFACE ${CMAKE_BINARY_DIR}/generated ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/libs)
target_compile_definitions(radiant_common INTERFACE
	$<$<CONFIG:Debug>:_DEBUG>
	$<$<NOT:$<CONFIG:Debug>>:NDEBUG>
	$<$<BOOL:${RADIANT_QT}>:RADIANT_QT>
	$<$<BOOL:${RADIANT_QT}>:QT_NO_KEYWORDS>
	"RADIANT_APP_NAME=\"${RADIANT_APP_NAME}\""
	"RADIANT_FORMER_APP_NAMES=\"${RADIANT_FORMER_APP_NAMES}\""
	"RADIANT_ABOUTMSG=\"${RADIANT_ABOUTMSG}\""
	"RADIANT_EXECUTABLE=\"${CMAKE_SYSTEM_PROCESSOR}\"")
if(WIN32)
	target_compile_definitions(radiant_common INTERFACE WIN32 _WIN32 _inline=inline)
else()
	target_compile_definitions(radiant_common INTERFACE POSIX XWINDOWS)
endif()
target_compile_options(radiant_common INTERFACE
	-W -Wall -Wcast-align -Wcast-qual -Wno-unused-parameter -Wno-unused-function -fno-strict-aliasing
	$<$<COMPILE_LANGUAGE:CXX>:-Wreorder -fno-exceptions -fno-rtti>)

# Static helper library: name, extra link deps after the sources.
function(radiant_static_lib name)
	cmake_parse_arguments(A "" "" "SOURCES;LINK" ${ARGN})
	add_library(${name} STATIC ${A_SOURCES})
	target_link_libraries(${name} PUBLIC radiant_common ${A_LINK})
endfunction()

# Loadable module (modules/ or plugins/): no lib prefix, .dylib on macOS as the loader expects.
function(radiant_module name dir)
	cmake_parse_arguments(A "" "" "SOURCES;LINK" ${ARGN})
	add_library(${name} MODULE ${A_SOURCES})
	set_property(GLOBAL APPEND PROPERTY RADIANT_MODULES ${name}) # for package-macos
	target_link_libraries(${name} PRIVATE radiant_common ${A_LINK})
	set_target_properties(${name} PROPERTIES PREFIX ""
		LIBRARY_OUTPUT_DIRECTORY ${RADIANT_OUT}/${dir})
	if(APPLE)
		set_target_properties(${name} PROPERTIES SUFFIX ".dylib")
	endif()
endfunction()

set(QTW "")
if(RADIANT_QT)
	set(QTW Qt5::Widgets)
endif()

# ---- libs -------------------------------------------------------------------

radiant_static_lib(commandlib SOURCES libs/commandlib.cpp)
radiant_static_lib(filematch SOURCES libs/filematch.c)
radiant_static_lib(quickhull SOURCES libs/quickhull/QuickHull.cpp)
radiant_static_lib(l_net SOURCES libs/l_net/l_net.c libs/l_net/l_net_wins.c)
if(WIN32)
	target_link_libraries(l_net PUBLIC ws2_32) # Windows sockets (the build monitoring)
endif()
radiant_static_lib(crnlib SOURCES libs/crnlib/crnlib.cpp)
radiant_static_lib(ddslib SOURCES libs/ddslib/ddslib.c)
radiant_static_lib(etclib SOURCES libs/etclib.c)
radiant_static_lib(webplib SOURCES libs/webplib/webplib.cpp)
radiant_static_lib(xmllib
	SOURCES libs/xml/ixml.cpp libs/xml/xmlelement.cpp libs/xml/xmlparser.cpp libs/xml/xmltextags.cpp libs/xml/xmlwriter.cpp
	LINK LibXml2::LibXml2 PkgConfig::GLIB)
if(RADIANT_QT)
	radiant_static_lib(qtutil
		SOURCES
			libs/qtutil/accelerator.cpp libs/qtutil/clipboard.cpp libs/qtutil/dialog.cpp libs/qtutil/entry.cpp
			libs/qtutil/filechooser.cpp libs/qtutil/glwidget.cpp libs/qtutil/guisettings.cpp
			libs/qtutil/mainloop_qt.cpp libs/qtutil/image.cpp libs/qtutil/menu.cpp libs/qtutil/messagebox.cpp
			libs/qtutil/nonmodal.cpp libs/qtutil/toolbar.cpp libs/qtutil/widget.cpp
		LINK PkgConfig::GLIB ${QTW})
endif()
# UI helpers without a toolkit (GL text...), shared by the Qt and ImGui editors.
radiant_static_lib(uiutil SOURCES libs/uiutil/glfont.cpp)
# mathlib is only used by bobtoolz.
file(GLOB MATHLIB_SOURCES ${CMAKE_SOURCE_DIR}/libs/mathlib/*.c)
radiant_static_lib(mathlib SOURCES ${MATHLIB_SOURCES})

# ---- editor -----------------------------------------------------------------

# Editor core: scene, brushes, patches, selection, renderer, map, commands, preferences... without a UI
# toolkit. An OBJECT library, not STATIC: several sources register modules from static constructors, which
# a linker would drop from an archive when nothing references them.
set(RADIANTCORE_SOURCES
	autosave brush brush_primit brushmanip brushmodule brushnode brushtokens brushxml build camwindow
	clippertool colors commands console csg drawshape eclass eclass_def eclass_doom3 eclass_fgd eclass_xml editor entity entityinspectorcore
	environment error feedback filetypes filters gamecombo groups layerops glwidget grid help image linkedgroups mainmenu maintoolbar map modelwindow mru nullmodel parse shadersyntax
	patch patchmanip patchmodule plugin pluginapi pluginmanager points preferencedictionary preferences qe3 qgl
	recovery referencecache renderer renderstate trianglestore scenegraph select selection selection_mtor_clip selection_mtor_drag
	selection_mtor_rotate selection_mtor_scale selection_mtor_skew selection_mtor_translate selection_mtor_uv
	server sockets stacktrace startup surfaceinspector terrain terrainimport terrainmesh terrainpicture terrainroad terrainshaders terrainview texmanip textures texwindow tools undo url view watchbsp winding
	windowobservers xmlstuff xywindow)
list(TRANSFORM RADIANTCORE_SOURCES PREPEND radiant/)
list(TRANSFORM RADIANTCORE_SOURCES APPEND .cpp)
add_library(radiantcore OBJECT ${RADIANTCORE_SOURCES})
target_link_libraries(radiantcore PUBLIC radiant_common commandlib uiutil l_net quickhull xmllib
	OpenGL::GL LibXml2::LibXml2 PkgConfig::GLIB ZLIB::ZLIB ${CMAKE_DL_LIBS})

# Qt editor: the core plus the Qt UI (implements the core's "implemented by the UI" hooks).
if(RADIANT_QT)
	set(RADIANT_SOURCES
		builddialog camwidget commandlistdialog consolewidget dialog entityinspector entitylist feedbackdialog
		filterbar findtexturedialog groupdialog qtdialogs qtmisc layerswindow mainframe main modelwidget patchdialog
		pluginmenu plugintoolbar preferencedialog surfacedialog texwidget theme treemodel windowobservers_qt
		xywidget)
	list(TRANSFORM RADIANT_SOURCES PREPEND radiant/)
	list(TRANSFORM RADIANT_SOURCES APPEND .cpp)
	add_executable(radiant ${RADIANT_SOURCES})
	target_link_libraries(radiant PRIVATE radiantcore qtutil ${QTW} Qt5::Svg)
endif()

# ImGui editor: the core plus the ImGui UI (radiant/imgui/). Without Qt: GLFW and Qt cannot share a
# process on macOS. Built when GLFW is found.
if(glfw3_FOUND)
	set(IMGUI_DIR ${CMAKE_SOURCE_DIR}/libs/imgui)
	add_library(imgui STATIC
		${IMGUI_DIR}/imgui.cpp ${IMGUI_DIR}/imgui_draw.cpp ${IMGUI_DIR}/imgui_tables.cpp ${IMGUI_DIR}/imgui_widgets.cpp
		${IMGUI_DIR}/backends/imgui_impl_glfw.cpp ${IMGUI_DIR}/backends/imgui_impl_opengl2.cpp)
	target_include_directories(imgui PUBLIC ${IMGUI_DIR})
	target_compile_definitions(imgui PRIVATE GL_SILENCE_DEPRECATION)
	target_link_libraries(imgui PUBLIC glfw OpenGL::GL)

	add_executable(radiant-imgui radiant/imgui/appicon.cpp radiant/imgui/build.cpp radiant/imgui/commandlist.cpp radiant/imgui/commandpalette.cpp radiant/imgui/completion.cpp radiant/imgui/main.cpp radiant/imgui/entitybrowser.cpp radiant/imgui/entityfigures.cpp radiant/imgui/entityinspector.cpp radiant/imgui/entitylist.cpp radiant/imgui/entitymenu.cpp radiant/imgui/filedialog.cpp radiant/imgui/grouping.cpp radiant/imgui/layers.cpp radiant/imgui/mainwindow.cpp radiant/imgui/menus.cpp radiant/imgui/modelbrowser.cpp radiant/imgui/openfiles.cpp radiant/imgui/patchdialogs.cpp radiant/imgui/plugins.cpp radiant/imgui/preferences.cpp radiant/imgui/problemlist.cpp radiant/imgui/shadereditor.cpp
		radiant/imgui/scenenodes.cpp radiant/imgui/sculpt.cpp radiant/imgui/search.cpp radiant/imgui/shapes.cpp radiant/imgui/shortcuts.cpp radiant/imgui/startupmessage.cpp radiant/imgui/surfaceinspector.cpp radiant/imgui/sweep.cpp radiant/imgui/texteditor.cpp radiant/imgui/theme.cpp radiant/imgui/toolbar.cpp radiant/imgui/tooldialogs.cpp radiant/imgui/texturebrowser.cpp radiant/imgui/texturepictures.cpp radiant/imgui/texturequickbar.cpp radiant/imgui/texturereplace.cpp radiant/imgui/uihooks.cpp radiant/imgui/uveditor.cpp radiant/imgui/viewhints.cpp radiant/imgui/viewports.cpp)
	target_include_directories(radiant-imgui PRIVATE ${CMAKE_SOURCE_DIR}/radiant)
	target_link_libraries(radiant-imgui PRIVATE radiantcore imgui)
	set(RADIANT_ICO ${CMAKE_SOURCE_DIR}/setup/data/tools/bitmaps/radiant.ico)
	if(APPLE)
		# build/install/${RADIANT_APP_NAME}.app: the executable, Info.plist and the icon; the data files stay next to
		# the bundle (the editor's app path is the bundle's folder, see environment.cpp). The bundle's name
		# is the one macOS shows (menu bar, Dock, Finder).
		set(RADIANT_ICNS ${CMAKE_BINARY_DIR}/radiant.icns)
		add_custom_command(OUTPUT ${RADIANT_ICNS}
			COMMAND ${CMAKE_COMMAND} -DICO=${RADIANT_ICO} -DICNS=${RADIANT_ICNS} -DWORK=${CMAKE_BINARY_DIR}/icns
			        -P ${CMAKE_SOURCE_DIR}/setup/macos/icns.cmake
			DEPENDS ${RADIANT_ICO} ${CMAKE_SOURCE_DIR}/setup/macos/icns.cmake
			COMMENT "Making radiant.icns")
		target_sources(radiant-imgui PRIVATE ${RADIANT_ICNS})
		set_source_files_properties(${RADIANT_ICNS} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
		if(CMAKE_OSX_DEPLOYMENT_TARGET)
			set(CMAKE_OSX_DEPLOYMENT_TARGET_OR_DEFAULT ${CMAKE_OSX_DEPLOYMENT_TARGET})
		else()
			set(CMAKE_OSX_DEPLOYMENT_TARGET_OR_DEFAULT 11.0)
		endif()
		configure_file(${CMAKE_SOURCE_DIR}/setup/macos/Info.plist.in ${CMAKE_BINARY_DIR}/radiant-imgui.Info.plist @ONLY)
		target_link_libraries(radiant-imgui PRIVATE objc "-framework CoreFoundation") # startupmessage.cpp; openfiles.cpp: AppKit through the Objective-C runtime
		set_target_properties(radiant-imgui PROPERTIES
			OUTPUT_NAME ${RADIANT_APP_NAME}
			MACOSX_BUNDLE TRUE
			MACOSX_BUNDLE_INFO_PLIST ${CMAKE_BINARY_DIR}/radiant-imgui.Info.plist)
	elseif(WIN32)
		# a Windows (GUI subsystem) program, without a console window, with the icon and the name
		# (radiant-imgui.exe: Radiant.exe would be the Qt editor's radiant.exe on a case-insensitive disk)
		string(REPLACE "." "," RADIANT_VERSION_COMMAS "${RADIANT_VERSION_NUMBER},0")
		configure_file(${CMAKE_SOURCE_DIR}/setup/windows/radiant-imgui.rc.in ${CMAKE_BINARY_DIR}/radiant-imgui.rc @ONLY)
		target_sources(radiant-imgui PRIVATE ${CMAKE_BINARY_DIR}/radiant-imgui.rc)
		set_target_properties(radiant-imgui PROPERTIES WIN32_EXECUTABLE TRUE)
		if(MSVC) # keep main() as the entry point (MinGW's -mwindows does by itself)
			target_link_options(radiant-imgui PRIVATE /ENTRY:mainCRTStartup /MANIFEST:NO) # it is in the .rc file
		endif()
	endif()
else()
	message(STATUS "GLFW not found: radiant-imgui is not built")
endif()

# ---- modules ----------------------------------------------------------------

radiant_module(archivezip modules
	SOURCES plugins/archivezip/archive.cpp plugins/archivezip/pkzip.cpp plugins/archivezip/plugin.cpp plugins/archivezip/zlibstream.cpp
	LINK ZLIB::ZLIB)
radiant_module(archivewad modules SOURCES plugins/archivewad/archive.cpp plugins/archivewad/plugin.cpp plugins/archivewad/wad.cpp)
radiant_module(archivepak modules SOURCES plugins/archivepak/archive.cpp plugins/archivepak/pak.cpp plugins/archivepak/plugin.cpp)
radiant_module(entity modules
	SOURCES
		plugins/entity/angle.cpp plugins/entity/angles.cpp plugins/entity/colour.cpp plugins/entity/doom3group.cpp
		plugins/entity/eclassmodel.cpp plugins/entity/entity.cpp plugins/entity/filters.cpp plugins/entity/generic.cpp
		plugins/entity/group.cpp plugins/entity/light.cpp plugins/entity/miscmodel.cpp plugins/entity/model.cpp
		plugins/entity/modelskinkey.cpp plugins/entity/namedentity.cpp plugins/entity/origin.cpp plugins/entity/plugin.cpp
		plugins/entity/rotation.cpp plugins/entity/scale.cpp plugins/entity/skincache.cpp plugins/entity/targetable.cpp
)
radiant_module(image modules
	SOURCES
		plugins/image/bmp.cpp plugins/image/crn.cpp plugins/image/dds.cpp plugins/image/image.cpp plugins/image/jpeg.cpp
		plugins/image/ktx.cpp plugins/image/pcx.cpp plugins/image/tga.cpp plugins/image/webp.cpp
	LINK crnlib ddslib etclib webplib)
radiant_module(imageq2 modules SOURCES plugins/imageq2/imageq2.cpp plugins/imageq2/wal32.cpp plugins/imageq2/wal.cpp)
radiant_module(imagehl modules SOURCES plugins/imagehl/hlw.cpp plugins/imagehl/imagehl.cpp plugins/imagehl/mip.cpp plugins/imagehl/sprite.cpp)
radiant_module(imagepng modules SOURCES plugins/imagepng/plugin.cpp)
radiant_module(mapq3 modules SOURCES plugins/mapq3/parse.cpp plugins/mapq3/plugin.cpp plugins/mapq3/write.cpp)
radiant_module(mapxml modules
	SOURCES plugins/mapxml/plugin.cpp plugins/mapxml/xmlparse.cpp plugins/mapxml/xmlwrite.cpp
	LINK LibXml2::LibXml2 PkgConfig::GLIB)
radiant_module(assmodel modules
	SOURCES plugins/assmodel/mdlimage.cpp plugins/assmodel/model.cpp plugins/assmodel/plugin.cpp
	LINK radiant_assimp)
radiant_module(shaders modules SOURCES plugins/shaders/plugin.cpp plugins/shaders/shaders.cpp LINK PkgConfig::GLIB commandlib)
radiant_module(vfspk3 modules
	SOURCES plugins/vfspk3/archive.cpp plugins/vfspk3/vfs.cpp plugins/vfspk3/vfspk3.cpp
	LINK PkgConfig::GLIB filematch)

# ---- plugins ----------------------------------------------------------------

set(BOBTOOLZ_SOURCES bobToolz-GTK bsploader DBobView DBrush DEntity DEPair dialogs/dialogs-form dialogs/dialogs-gtk DMap DPatch
	DPlane DPoint DShape DTrainDrawer DTreePlanter DVisDrawer DWinding funchandlers-GTK lists misc ScriptParser shapes visfind)
list(TRANSFORM BOBTOOLZ_SOURCES PREPEND contrib/bobtoolz/)
list(TRANSFORM BOBTOOLZ_SOURCES APPEND .cpp)
radiant_module(bobtoolz plugins SOURCES ${BOBTOOLZ_SOURCES} LINK PkgConfig::GLIB ${QTW} commandlib mathlib)
radiant_module(brushexport plugins
	SOURCES contrib/brushexport/callbacks.cpp contrib/brushexport/export.cpp contrib/brushexport/interface.cpp contrib/brushexport/plugin.cpp
	LINK PkgConfig::GLIB ${QTW})
radiant_module(prtview plugins
	SOURCES contrib/prtview/AboutDialog.cpp contrib/prtview/ConfigDialog.cpp contrib/prtview/LoadPortalFileDialog.cpp
		contrib/prtview/portals.cpp contrib/prtview/prtview.cpp
	LINK PkgConfig::GLIB ${QTW})
radiant_module(shaderplug plugins SOURCES contrib/shaderplug/shaderplug.cpp LINK PkgConfig::GLIB xmllib)
radiant_module(sunplug plugins SOURCES contrib/sunplug/sunplug.cpp LINK PkgConfig::GLIB ${QTW})
radiant_module(ufoaiplug plugins
	SOURCES contrib/ufoaiplug/ufoai_filters.cpp contrib/ufoaiplug/ufoai_gtk.cpp contrib/ufoaiplug/ufoai_level.cpp contrib/ufoaiplug/ufoai.cpp
	LINK PkgConfig::GLIB)
file(GLOB MESHTEX_SOURCES ${CMAKE_SOURCE_DIR}/contrib/meshtex/*.cpp)
radiant_module(meshtex plugins SOURCES ${MESHTEX_SOURCES} LINK PkgConfig::GLIB ${QTW})
radiant_module(terrain_generator plugins
	SOURCES contrib/terrain_generator/terrain_generator.cpp contrib/terrain_generator/noise.cpp
		contrib/terrain_generator/terrain_engine.cpp contrib/terrain_generator/brush_builder.cpp
	LINK PkgConfig::GLIB ${QTW})

# ---- extensions: plugins for the games that name them, extensions="..." in the .game file ---------------------------

radiant_module(etscript extensions
	SOURCES contrib/etscript/etscript.cpp contrib/etscript/mapscript.cpp contrib/etscript/modeltags.cpp
		contrib/etscript/spawncheck.cpp contrib/etscript/splinepath.cpp contrib/etscript/startpositions.cpp contrib/etscript/startview.cpp
	LINK PkgConfig::GLIB)

# ---- runtime data -----------------------------------------------------------

# The map compiler is built elsewhere: -DRADIANT_Q3MAP2=<file> puts a q3map2 next to the data files, under the name
# the build menus use; package-macos takes it along. Without it: Preferences > Build > Map Compiler.
set(RADIANT_Q3MAP2 "" CACHE FILEPATH "q3map2 executable to include (empty: none)")
set(q3map2_copy "")
if(RADIANT_Q3MAP2)
	if(NOT EXISTS ${RADIANT_Q3MAP2} OR IS_DIRECTORY ${RADIANT_Q3MAP2})
		message(FATAL_ERROR "RADIANT_Q3MAP2 is not a file: ${RADIANT_Q3MAP2}")
	endif()
	set(q3map2_copy COMMAND ${CMAKE_COMMAND} -E copy_if_different ${RADIANT_Q3MAP2} ${RADIANT_OUT}/q3map2.${CMAKE_SYSTEM_PROCESSOR})
endif()

# The manual (Help > Manual) is written in Markdown: HTML pages are made from it in the copy.
set(docs_html "")
find_package(Python3 COMPONENTS Interpreter QUIET)
if(Python3_Interpreter_FOUND)
	set(docs_html COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/docs/tools/build_docs.py ${RADIANT_OUT}/docs)
else()
	message(STATUS "Python 3 not found: the manual stays Markdown")
endif()

# Copy the editor's data files next to the binaries so build/install/ runs as is.
add_custom_target(radiant_data ALL
	COMMAND ${CMAKE_COMMAND} -E make_directory ${RADIANT_OUT}/gamepacks/games
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/setup/data/tools ${RADIANT_OUT}
	COMMAND ${CMAKE_COMMAND} -E copy_directory ${CMAKE_SOURCE_DIR}/docs ${RADIANT_OUT}/docs
	${docs_html}
	# Game packs fetched into games/ (PACKFILTER=ETPack BATCH=1 sh download-gamepacks.sh).
	COMMAND sh install-gamepacks.sh ${RADIANT_OUT}/gamepacks
	${q3map2_copy}
	WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
	VERBATIM)
# macOS: a self-contained application (data files, modules, plugins and Homebrew libraries inside) in
# build/package/, made from build/install/ by setup/macos/package.cmake: cmake --build build --target package-macos
if(APPLE AND TARGET radiant-imgui)
	get_property(radiant_modules GLOBAL PROPERTY RADIANT_MODULES)
	add_custom_target(package-macos
		COMMAND ${CMAKE_COMMAND} -DNAME=${RADIANT_APP_NAME} -DINSTALL=${RADIANT_OUT} -DOUT=${CMAKE_BINARY_DIR}/package -P ${CMAKE_SOURCE_DIR}/setup/macos/package.cmake
		COMMENT "Making build/package/${RADIANT_APP_NAME}.app"
		VERBATIM)
	add_dependencies(package-macos radiant-imgui radiant_data ${radiant_modules})
endif()
file(WRITE ${RADIANT_OUT}/RADIANT_VERSION "${RADIANT_VERSION_NUMBER}\n") # the editor compares it with its own
