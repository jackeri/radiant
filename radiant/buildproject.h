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


#pragma once

/// \file
/// The build menu's project (build_menu.xml): builds made of commands with variables, and tools. Shared
/// by the core (build.cpp) and the menu editors of the UIs.

#include <map>
#include <list>
#include "string/string.h"
#include "stream/stringstream.h"
#include "debugging/debugging.h"
#include "build.h"
#include "versionlib.h"

typedef std::map<CopiedString, CopiedString> Variables;
extern Variables g_build_variables;
void build_clear_variables();
const char* build_get_variable( const char* name );

#include "xml/ixml.h"
#include "xml/xmlelement.h"

class Evaluatable
{
public:
	virtual Evaluatable* clone() const = 0;
	virtual StringBuffer evaluate() const = 0;
	virtual void exportXML( XMLImporter& importer ) const = 0;
};

class VariableString final : public Evaluatable
{
	CopiedString m_string;
public:
	VariableString() = default;
	VariableString( const char* string ) : m_string( string ){
	}
	Evaluatable* clone() const override {
		return new VariableString( *this );
	}
	const char* c_str() const {
		return m_string.c_str();
	}
	void setString( const char* string ){
		m_string = string;
	}
	StringBuffer evaluate() const override {
		StringBuffer variable( 32 ), output( 256 );
		bool in_variable = false;
		for ( const char* i = m_string.c_str(); *i != '\0'; ++i )
		{
			if ( !in_variable ) {
				switch ( *i )
				{
				case '[':
					in_variable = true;
					break;
				default:
					output.push_back( *i );
					break;
				}
			}
			else
			{
				switch ( *i )
				{
				case ']':
					in_variable = false;
					output.push_string( build_get_variable( variable.c_str() ) );
					variable.clear();
					break;
				default:
					variable.push_back( *i );
					break;
				}
			}
		}
		return output;
	}
	void exportXML( XMLImporter& importer ) const override {
		importer << c_str();
	}
};

class Conditional final : public Evaluatable
{
	VariableString m_test;
public:
	VariableString m_result;
	Conditional( VariableString&& test ) : m_test( std::move( test ) ){
	}
	Evaluatable* clone() const override {
		return new Conditional( *this );
	}
	StringBuffer evaluate() const override {
		if ( !m_test.evaluate().empty() ) {
			return m_result.evaluate();
		}
		return {};
	}
	void exportXML( XMLImporter& importer ) const override {
		StaticElement conditionElement( "cond" );
		conditionElement.insertAttribute( "value", m_test.c_str() );
		importer.pushElement( conditionElement );
		m_result.exportXML( importer );
		importer.popElement( conditionElement.name() );
	}
};

typedef std::vector<std::unique_ptr<Evaluatable>> Evaluatables;

class Tool
{
	Evaluatables m_evaluatables;
public:
	Tool() = default;
	Tool( const Tool& other ){
		m_evaluatables.reserve( other.m_evaluatables.size() );
		for ( const auto& e : other.m_evaluatables )
			push_back( e->clone() );
	}
	Tool( Tool&& other ) noexcept = default;
	Tool& operator=( Tool&& other ) noexcept = default;
	void push_back( Evaluatable* evaluatable ){
		m_evaluatables.emplace_back( evaluatable );
	}
	StringBuffer evaluate() const {
		StringBuffer output( 256 );
		for ( const auto& e : m_evaluatables )
			output.push_string( e->evaluate().c_str() );
		return output;
	}
	void exportXML( XMLImporter& importer ) const {
		for ( const auto& e : m_evaluatables )
			e->exportXML( importer );
	}
};


class XMLElementParser : public TextOutputStream
{
public:
	virtual XMLElementParser& pushElement( const XMLElement& element ) = 0;
	virtual void popElement( const char* name ) = 0;
};

class VariableStringXMLConstructor final : public XMLElementParser
{
	StringBuffer m_buffer{ 256 };
	VariableString& m_variableString;
public:
	VariableStringXMLConstructor( VariableString& variableString ) : m_variableString( variableString ){
	}
	~VariableStringXMLConstructor(){
		m_variableString.setString( m_buffer.c_str() );
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		m_buffer.push_range( buffer, buffer + length );
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		ERROR_MESSAGE( "parse error: invalid element " << Quoted( element.name() ) );
		return *this;
	}
	void popElement( const char* name ) override {
	}
};

class ConditionalXMLConstructor final : public XMLElementParser
{
	StringBuffer m_buffer{ 256 };
	Conditional& m_conditional;
public:
	ConditionalXMLConstructor( Conditional& conditional ) : m_conditional( conditional ){
	}
	~ConditionalXMLConstructor(){
		m_conditional.m_result.setString( m_buffer.c_str() );
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		m_buffer.push_range( buffer, buffer + length );
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		ERROR_MESSAGE( "parse error: invalid element " << Quoted( element.name() ) );
		return *this;
	}
	void popElement( const char* name ) override {
	}
};

class ToolXMLConstructor final : public XMLElementParser
{
	StringBuffer m_buffer{ 256 };
	Tool& m_tool;
	ConditionalXMLConstructor* m_conditional;
public:
	ToolXMLConstructor( Tool& tool ) : m_tool( tool ){
	}
	~ToolXMLConstructor(){
		flush();
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		m_buffer.push_range( buffer, buffer + length );
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		if ( string_equal( element.name(), "cond" ) ) {
			flush();
			auto *conditional = new Conditional( VariableString( element.attribute( "value" ) ) );
			m_tool.push_back( conditional );
			m_conditional = new ConditionalXMLConstructor( *conditional );
			return *m_conditional;
		}
		else
		{
			ERROR_MESSAGE( "parse error: invalid element " << Quoted( element.name() ) );
			return *this;
		}
	}
	void popElement( const char* name ) override {
		if ( string_equal( name, "cond" ) ) {
			delete m_conditional;
		}
	}

	void flush(){
		if ( !m_buffer.empty() ) {
			m_tool.push_back( new VariableString( m_buffer.c_str() ) );
			// q3map2 ExtraResourcePaths hack
			if( strstr( m_buffer.c_str(), "[RadiantPath]q3map2.[ExecutableType]" ) != nullptr // is q3map2
			 && strstr( m_buffer.c_str(), "[ExtraResourcePaths]" ) == nullptr ){ // has no extra path right away (could have been added by this before)
				m_tool.push_back( new VariableString( "[ExtraResourcePaths]" ) );
			}
			m_buffer.clear();
		}
	}
};

typedef VariableString BuildCommand;
typedef std::list<BuildCommand> Build;

class BuildXMLConstructor final : public XMLElementParser
{
	VariableStringXMLConstructor* m_variableString;
	Build& m_build;
public:
	BuildXMLConstructor( Build& build ) : m_build( build ){
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		if ( string_equal( element.name(), "command" ) ) {
			m_build.push_back( BuildCommand() );
			m_variableString = new VariableStringXMLConstructor( m_build.back() );
			return *m_variableString;
		}
		else
		{
			ERROR_MESSAGE( "parse error: invalid element" );
			return *this;
		}
	}
	void popElement( const char* name ) override {
		delete m_variableString;
	}
};

typedef std::pair<CopiedString, Build> BuildPair;
constexpr char SEPARATOR_STRING[] = "-";
inline bool is_separator( const CopiedString& name, const Build& commands ){
	return string_equal( name.c_str(), SEPARATOR_STRING )
		&& std::ranges::all_of( commands, string_empty, &BuildCommand::c_str ); // true for empty range
}


typedef std::list<BuildPair> Project;

inline Project::iterator Project_find( Project& project, std::size_t index ){
	return index < project.size()
	       ? std::next( project.begin(), index )
	       : project.end();
}
// returns either found index or fallback to 0
inline size_t Project_find( const Project& project, const Project::const_iterator iterator ){
	size_t idx = 0;
	for( auto i = project.cbegin(); i != project.cend(); ++i, ++idx )
		if( i == iterator )
			return idx;
	return 0;
}

inline Build::iterator Build_find( Build& build, std::size_t index ){
	Build::iterator i = build.begin();
	while ( index-- != 0 && i != build.end() )
	{
		++i;
	}
	return i;
}

typedef std::map<CopiedString, Tool> Tools;

class ProjectXMLConstructor : public XMLElementParser
{
	ToolXMLConstructor* m_tool;
	BuildXMLConstructor* m_build;
	Project& m_project;
	Tools& m_tools;
public:
	ProjectXMLConstructor( Project& project, Tools& tools ) : m_project( project ), m_tools( tools ){
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		if ( string_equal( element.name(), "var" ) ) {
			Tools::iterator i = m_tools.insert( Tools::value_type( element.attribute( "name" ), Tool() ) ).first;
			m_tool = new ToolXMLConstructor( ( *i ).second );
			return *m_tool;
		}
		else if ( string_equal( element.name(), "build" ) ) {
			m_project.push_back( Project::value_type( element.attribute( "name" ), Build() ) );
			m_build = new BuildXMLConstructor( m_project.back().second );
			return *m_build;
		}
		else if ( string_equal( element.name(), "separator" ) ) {
			m_project.push_back( Project::value_type( SEPARATOR_STRING, Build() ) );
			return *this;
		}
		else
		{
			ERROR_MESSAGE( "parse error: invalid element" );
			return *this;
		}
	}
	void popElement( const char* name ) override {
		if ( string_equal( name, "var" ) ) {
			delete m_tool;
		}
		else if ( string_equal( name, "build" ) ) {
			delete m_build;
		}
	}
};

class SkipAllParser : public XMLElementParser
{
public:
	std::size_t write( const char* buffer, std::size_t length ) override {
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		return *this;
	}
	void popElement( const char* name ) override {
	}
};

class RootXMLConstructor : public XMLElementParser
{
	CopiedString m_elementName;
	XMLElementParser& m_parser;
	SkipAllParser m_skip;
	Version m_version;
	bool m_compatible;
public:
	RootXMLConstructor( const char* elementName, XMLElementParser& parser, const char* version ) :
		m_elementName( elementName ),
		m_parser( parser ),
		m_version( version_parse( version ) ),
		m_compatible( false ){
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		return length;
	}
	XMLElementParser& pushElement( const XMLElement& element ) override {
		if ( string_equal( element.name(), m_elementName.c_str() ) ) {
			Version dataVersion( version_parse( element.attribute( "version" ) ) );
			if ( version_compatible( m_version, dataVersion ) ) {
				m_compatible = true;
				return m_parser;
			}
			else
			{
				return m_skip;
			}
		}
		else
		{
			//ERROR_MESSAGE( "parse error: invalid element " << Quoted( element.name() ) );
			return *this;
		}
	}
	void popElement( const char* name ) override {
	}

	bool versionCompatible() const {
		return m_compatible;
	}
};

typedef std::vector<XMLElementParser*> XMLElementStack;

class XMLParser : public XMLImporter
{
	XMLElementStack m_stack;
public:
	XMLParser( XMLElementParser& parser ){
		m_stack.push_back( &parser );
	}
	std::size_t write( const char* buffer, std::size_t length ) override {
		return m_stack.back()->write( buffer, length );
	}
	void pushElement( const XMLElement& element ) override {
		m_stack.push_back( &m_stack.back()->pushElement( element ) );
	}
	void popElement( const char* name ) override {
		m_stack.pop_back();
		m_stack.back()->popElement( name );
	}
};


extern Project g_build_project;
extern bool g_build_changed;
extern Project::const_iterator g_lastExecutedBuild;
extern Tools g_build_tools;
extern bool g_tools_changed;

void build_init_tools();
void build_commands_clear();
/// loads the build menu file of the preferences, else the default one
void LoadBuildMenu();
