/*
   Copyright (C) 2001-2006, William Joseph.
   All Rights Reserved.

   This file is part of GtkRadiant.

   GtkRadiant is free software; you can redistribute it and/or modify
   it under the terms of the GNU General Public License as published by
   the Free Software Foundation; either version 2 of the License, or
   (at your option) any later version.

   GtkRadiant is distributed in the hope that it will be useful,
   but WITHOUT ANY WARRANTY; without even the implied warranty of
   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
   GNU General Public License for more details.

   You should have received a copy of the GNU General Public License
   along with GtkRadiant; if not, write to the Free Software
   Foundation, Inc., 51 Franklin St, Fifth Floor, Boston, MA  02110-1301  USA
 */

#include "build.h"
#include "debugging/debugging.h"

#include <map>
#include <list>
#include "stream/stringstream.h"
#include "versionlib.h"

#include "qe3.h"
#include "mainframe.h"
#include "buildproject.h"
#include "preferences.h"
#include "os/file.h"
#include "uidialogs.h"

Variables g_build_variables;

void build_clear_variables(){
	g_build_variables.clear();
}

void build_set_variable( const char* name, const char* value ){
	g_build_variables[name] = value;
}

const char* build_get_variable( const char* name ){
	Variables::iterator i = g_build_variables.find( name );
	if ( i != g_build_variables.end() ) {
		return ( *i ).second.c_str();
	}
	globalErrorStream() << "undefined build variable: " << Quoted( name ) << '\n';
	return "";
}

Project g_build_project;
bool g_build_changed = false;
Project::const_iterator g_lastExecutedBuild;
Tools g_build_tools;
bool g_tools_changed = false;

void build_error_undefined_tool( const char* build, const char* tool ){
	globalErrorStream() << "build " << Quoted( build ) << " refers to undefined tool " << Quoted( tool ) << '\n';
}

void project_verify( Project& project, Tools& tools ){
#if 0
	for ( Project::iterator i = project.begin(); i != project.end(); ++i )
	{
		Build& build = ( *i ).second;
		for ( Build::iterator j = build.begin(); j != build.end(); ++j )
		{
			Tools::iterator k = tools.find( ( *j ).first );
			if ( k == g_build_tools.end() ) {
				build_error_undefined_tool( ( *i ).first.c_str(), ( *j ).first.c_str() );
			}
		}
	}
#endif
}

void build_init_tools(){
	for ( const auto& [ name, tool ] : g_build_tools )
	{
		build_set_variable( name.c_str(), tool.evaluate().c_str() );
	}
}

CopiedString g_mapCompiler;
bool g_mapCompilerGPU = true;

/// what "[RadiantPath]q3map2.[ExecutableType]" of the build menus stands for
static CopiedString MapCompiler_builtin(){
	return StringStream( AppPath_get(), "q3map2.", RADIANT_EXECUTABLE ).c_str();
}

const char* MapCompiler_path(){
	static CopiedString path;
	path = g_mapCompiler.empty() ? MapCompiler_builtin() : g_mapCompiler;
	return path.c_str();
}

bool MapCompiler_check(){
	if ( file_exists( MapCompiler_path() ) && !file_is_directory( MapCompiler_path() ) )
		return true;
	const auto msg = StringStream( "There is no map compiler (q3map2) at\n", MapCompiler_path(),
	                               "\n\nSet its path in Preferences > Build > Map Compiler." );
	globalErrorStream() << msg << '\n';
	ui_messageBox( msg, "Map compiler", EMessageBoxType::Error );
	return false;
}

/// Commands that run the editor's q3map2 get the chosen compiler, the home path and -gpu: the build menus of the
/// game packs, and the ones users saved from them, know none of these.
static CopiedString build_completeCommand( const char* command ){
	const CopiedString builtin = MapCompiler_builtin();
	const char* found = strstr( command, builtin.c_str() );
	if ( found == nullptr )
		return command;

	const char* rest = found + string_length( builtin.c_str() );
	const bool quoted = found != command && found[-1] == '"' && *rest == '"';
	StringOutputStream out( 512 );
	out << StringRange( command, quoted ? found - 1 : found ) << Quoted( MapCompiler_path() );
	if ( quoted )
		++rest;
	if ( strstr( rest, "-fs_homepath" ) == nullptr )
		out << " -fs_homepath " << Quoted( g_qeglobals.m_userEnginePath );

	constexpr char light[] = " -light";
	if ( g_mapCompilerGPU && strstr( rest, " -gpu" ) == nullptr ) {
		for ( const char* i = rest; ( i = strstr( i, light ) ) != nullptr; )
		{
			i += string_length( light );
			if ( *i == ' ' || *i == '\0' ) { // not -lightmapsize
				out << StringRange( rest, i ) << " -gpu";
				rest = i;
				break;
			}
		}
	}
	out << rest;
	return out.c_str();
}

std::vector<CopiedString> build_construct_commands( size_t buildIdx ){
	build_init_variables();
	build_init_tools();

	std::vector<CopiedString> commands;

	if ( const auto buildIt = Project_find( g_build_project, buildIdx ); buildIt != g_build_project.end() )
	{
		g_lastExecutedBuild = buildIt;
		for ( const auto& command : buildIt->second )
		{
			if ( const StringBuffer output = command.evaluate(); !output.empty() )
				commands.push_back( build_completeCommand( output.c_str() ) );
		}
	}
	else
	{
		globalErrorStream() << "build #" << buildIdx << " not defined";
	}
	build_clear_variables();
	return commands;
}


#include "stream/textfilestream.h"
#include "xml/xmlparser.h"

constexpr char BUILDMENU_VERSION[] = "2.0";

bool build_commands_parse( const char* filename ){
	TextFileInputStream projectFile( filename );
	if ( !projectFile.failed() ) {
		ProjectXMLConstructor projectConstructor( g_build_project, g_build_tools );
		RootXMLConstructor rootConstructor( "project", projectConstructor, BUILDMENU_VERSION );
		XMLParser importer( rootConstructor );
		XMLStreamParser parser( projectFile );
		parser.exportXML( importer );

		if ( rootConstructor.versionCompatible() ) {
			project_verify( g_build_project, g_build_tools );

			return true;
		}
		globalErrorStream() << "failed to parse build menu: " << Quoted( filename ) << '\n';
	}
	return false;
}

void build_commands_clear(){
	g_build_project.clear();
	g_build_tools.clear();
}

class BuildXMLExporter
{
	const Build& m_build;
public:
	BuildXMLExporter( const Build& build ) : m_build( build ){
	}
	void exportXML( XMLImporter& importer ) const {
		importer << '\n';
		for ( const auto& command : m_build )
		{
			StaticElement commandElement( "command" );
			importer.pushElement( commandElement );
			command.exportXML( importer );
			importer.popElement( commandElement.name() );
			importer << '\n';
		}
	}
};

class ProjectXMLExporter
{
	const Project& m_project;
	const Tools& m_tools;
public:
	ProjectXMLExporter( const Project& project, const Tools& tools ) : m_project( project ), m_tools( tools ){
	}
	void exportXML( XMLImporter& importer ) const {
		StaticElement projectElement( "project" );
		projectElement.insertAttribute( "version", BUILDMENU_VERSION );
		importer.pushElement( projectElement );
		importer << '\n';

		for ( const auto& [ name, tool ] : m_tools )
		{
			StaticElement toolElement( "var" );
			toolElement.insertAttribute( "name", name.c_str() );
			importer.pushElement( toolElement );
			tool.exportXML( importer );
			importer.popElement( toolElement.name() );
			importer << '\n';
		}
		for ( const auto& [ name, build ] : m_project )
		{
			if ( is_separator( name, build ) ) {
				StaticElement buildElement( "separator" );
				importer.pushElement( buildElement );
				importer.popElement( buildElement.name() );
				importer << '\n';
			}
			else
			{
				StaticElement buildElement( "build" );
				buildElement.insertAttribute( "name", name.c_str() );
				importer.pushElement( buildElement );
				BuildXMLExporter buildExporter( build );
				buildExporter.exportXML( importer );
				importer.popElement( buildElement.name() );
				importer << '\n';
			}
		}
		importer.popElement( projectElement.name() );
	}
};

#include "xml/xmlwriter.h"

void build_commands_write( const char* filename ){
	TextFileOutputStream projectFile( filename );
	if ( !projectFile.failed() ) {
		XMLStreamWriter writer( projectFile );
		ProjectXMLExporter projectExporter( g_build_project, g_build_tools );
		writer << '\n';
		projectExporter.exportXML( writer );
		writer << '\n';
	}
}


namespace
{
#include "os/path.h"

CopiedString g_buildMenu;

const char* g_buildMenuFullPah(){
	if( path_is_absolute( g_buildMenu.c_str() ) )
		return g_buildMenu.c_str();

	static StringOutputStream buffer( 256 );
	return buffer( SettingsPath_get(), g_pGameDescription->mGameFile, '/', g_buildMenu );
}
}

void LoadBuildMenu(){
	if ( g_buildMenu.empty() || !build_commands_parse( g_buildMenuFullPah() ) ) {
		if( !string_equal_nocase( g_buildMenu.c_str(), "build_menu.xml" ) ){
			g_buildMenu = "build_menu.xml";
			if( build_commands_parse( g_buildMenuFullPah() ) )
				return;
		}
		{
			const auto buffer = StringStream( GameToolsPath_get(), "default_build_menu.xml" );

			const bool success = build_commands_parse( buffer );
			ASSERT_MESSAGE( success, "failed to parse default build commands: " << buffer );
		}
	}
}

void SaveBuildMenu(){
	if ( g_build_changed ) {
		g_build_changed = false;
		build_commands_write( g_buildMenuFullPah() );
	}
}

#include "preferencesystem.h"
#include "stringio.h"

void BuildMenu_Construct(){
	GlobalPreferenceSystem().registerPreference( "BuildMenu", CopiedStringImportStringCaller( g_buildMenu ), CopiedStringExportStringCaller( g_buildMenu ) );
	LoadBuildMenu();
}
void BuildMenu_Destroy(){
	SaveBuildMenu();
}


void Build_runRecentExecutedBuild(){
	if( !g_build_project.empty() )
		RunBSP( Project_find( g_build_project, g_lastExecutedBuild ) );
}


#include "uimenu.h"

void Build_constructMenu( Menu* menu ){
	menu->addDynamic( makeCallbackF( +[]( Menu& section ){
		// a build is passed by index: the items are rebuilt from the project every time
		static std::list<size_t> s_indices; // grows only: the callbacks point into it
		while ( s_indices.size() < g_build_project.size() )
			s_indices.push_back( s_indices.size() );
		auto index = s_indices.cbegin();
		for ( const auto& [ name, commands ] : g_build_project )
		{
			if ( is_separator( name, commands ) ) {
				section.addSeparator();
			}
			else
			{
				section.addCallback( name.c_str(), ConstPointerCaller<size_t, void(), +[]( const size_t* buildIdx ){ RunBSP( *buildIdx ); }>( &*index ) );
				StringOutputStream tooltip( 256 );
				for ( const BuildCommand& cmd : commands )
					tooltip << ( tooltip.empty() ? "" : "\n" ) << cmd.c_str();
				section.setTooltip( tooltip.c_str() );
			}
			++index;
		}
	} ) );
}
