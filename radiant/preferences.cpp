/*
   Copyright (C) 1999-2006 Id Software, Inc. and contributors.
   For a list of contributors, see the accompanying CONTRIBUTORS file.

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

//
// User preferences
//
// Leonardo Zide (leo@lokigames.com)
//

#include "preferences.h"
#include "uidialogs.h"
#include "environment.h"

#include "debugging/debugging.h"

#include "generic/callback.h"
#include "string/string.h"
#include "stream/stringstream.h"
#include "os/file.h"
#include "os/path.h"
#include "os/dir.h"
#include "commandlib.h"

#include "error.h"
#include "xywindow.h"
#include "mainframe.h"
#include "theme.h"



void Global_constructPreferences( PreferencesPage& page ){
}

void Interface_constructPreferences( PreferencesPage& page ){
	page.appendPathEntry( "Shader Editor Command", g_TextEditor_editorCommand, false );
}

/*!
   =========================================================
   Games selection dialog
   =========================================================
 */

inline const char* xmlAttr_getName( xmlAttrPtr attr ){
	return reinterpret_cast<const char*>( attr->name );
}

inline const char* xmlAttr_getValue( xmlAttrPtr attr ){
	return reinterpret_cast<const char*>( attr->children->content );
}

CGameDescription::CGameDescription( xmlDocPtr pDoc, const CopiedString& gameFile ){
	// read the user-friendly game name
	xmlNodePtr pNode = pDoc->children;

	while ( pNode != 0 && strcmp( (const char*)pNode->name, "game" ) )
	{
		pNode = pNode->next;
	}
	if ( !pNode ) {
		Error( "Didn't find 'game' node in the game description file '%s'\n", pDoc->URL );
	}

	for ( xmlAttrPtr attr = pNode->properties; attr != 0; attr = attr->next )
	{
		m_gameDescription.insert( GameDescription::value_type( xmlAttr_getName( attr ), xmlAttr_getValue( attr ) ) );
	}

	mGameToolsPath = StringStream( AppPath_get(), "gamepacks/", gameFile, '/' );

	ASSERT_MESSAGE( file_exists( mGameToolsPath.c_str() ), "game directory not found: " << Quoted( mGameToolsPath ) );

	mGameFile = gameFile;

	{
		GameDescription::iterator i = m_gameDescription.find( "type" );
		if ( i == m_gameDescription.end() ) {
			globalWarningStream() << "Warning, 'type' attribute not found in " << SingleQuoted( reinterpret_cast<const char*>( pDoc->URL ) ) << '\n';
			// default
			mGameType = "q3";
		}
		else
		{
			mGameType = ( *i ).second.c_str();
		}
	}
}

void CGameDescription::Dump(){
	globalOutputStream() << "game description file: " << Quoted( mGameFile ) << '\n';
	for ( const auto& [ key, value ] : m_gameDescription )
	{
		globalOutputStream() << key << " = " << Quoted( value ) << '\n';
	}
}

CGameDescription *g_pGameDescription;


#include "stream/textfilestream.h"
#include "xml/xmlparser.h"
#include "xml/xmlwriter.h"

#include "preferencedictionary.h"
#include "stringio.h"

constexpr const char* PREFERENCES_VERSION = "1.0";

bool Preferences_Load( PreferenceDictionary& preferences, const char* filename, const char *cmdline_prefix ){
	bool ret = false;
	TextFileInputStream file( filename );
	if ( !file.failed() ) {
		XMLStreamParser parser( file );
		XMLPreferenceDictionaryImporter importer( preferences, PREFERENCES_VERSION );
		parser.exportXML( importer );
		ret = true;
	}
	// set config settings from the command line, e.g.   -global-gamefile q4.game   -q4.game-CamHeight 944
	const size_t len = strlen( cmdline_prefix );
	for ( int i = 1; i < g_argc - 1; ++i )
	{
		if ( g_argv[i][0] == '-' ) {
			if ( strncmp( g_argv[i] + 1, cmdline_prefix, len ) == 0 ) {
				if ( g_argv[i][len + 1] == '-' ) {
					preferences.importPref( g_argv[i] + len + 2, g_argv[i + 1] );
				}
			}
			++i;
		}
	}

	return ret;
}

bool Preferences_Save( PreferenceDictionary& preferences, const char* filename ){
	TextFileOutputStream file( filename );
	if ( !file.failed() ) {
		XMLStreamWriter writer( file );
		XMLPreferenceDictionaryExporter exporter( preferences, PREFERENCES_VERSION );
		exporter.exportXML( writer );
		return true;
	}
	return false;
}

bool Preferences_Save_Safe( PreferenceDictionary& preferences, const char* filename ){
	const auto tmpName = StringStream( filename, "TMP" );
	return Preferences_Save( preferences, tmpName ) && file_move( tmpName, filename );
}


void RegisterGlobalPreferences( PreferenceSystem& preferences ){
	preferences.registerPreference( "gamefile", makeCopiedStringStringImportCallback( LatchedAssignCaller( g_GamesDialog.m_sGameFile ) ), CopiedStringExportStringCaller( g_GamesDialog.m_sGameFile.m_latched ) );
	preferences.registerPreference( "gamePrompt", BoolImportStringCaller( g_GamesDialog.m_bGamePrompt ), BoolExportStringCaller( g_GamesDialog.m_bGamePrompt ) );
	theme_registerGlobalPreference( preferences );
}


PreferenceDictionary g_global_preferences;

void GlobalPreferences_Init(){
	RegisterGlobalPreferences( g_global_preferences );
}

constexpr const char* PREFS_GLOBAL_FILENAME = "global.pref";

void CGameDialog::LoadPrefs(){
	// load global .pref file
	const auto strGlobalPref = StringStream( g_Preferences.m_global_rc_path, PREFS_GLOBAL_FILENAME );

	globalOutputStream() << "loading global preferences from " << Quoted( strGlobalPref ) << '\n';

	if ( !Preferences_Load( g_global_preferences, strGlobalPref, "global" ) ) {
		globalOutputStream() << "failed to load global preferences from " << strGlobalPref << '\n';
	}
}

void CGameDialog::SavePrefs(){
	const auto strGlobalPref = StringStream( g_Preferences.m_global_rc_path, PREFS_GLOBAL_FILENAME );

	globalOutputStream() << "saving global preferences to " << strGlobalPref << '\n';

	if ( !Preferences_Save_Safe( g_global_preferences, strGlobalPref ) ) {
		globalOutputStream() << "failed to save global preferences to " << strGlobalPref << '\n';
	}
}

void CGameDialog::DoGameDialog(){
	// show the UI
	GameDialog_run();

	// we save the prefs file
	SavePrefs();
}

CGameDescription* CGameDialog::GameDescriptionForComboItem(){
	return ( m_nComboSelect >= 0 && m_nComboSelect < static_cast<int>( mGames.size() ) )?
	       *std::next( mGames.begin(), m_nComboSelect )
	       : 0; // not found
}

void CGameDialog::GameFileAssign( int value ){
	m_nComboSelect = value;
	// use value to set m_sGameFile
	if( CGameDescription* iGame = GameDescriptionForComboItem() )
		m_sGameFile.assign( iGame->mGameFile );
}

void CGameDialog::GameFileImport( int value ){
	m_nComboSelect = value;
	// use value to set m_sGameFile
	if( CGameDescription* iGame = GameDescriptionForComboItem() )
		m_sGameFile.import( iGame->mGameFile );
}

void CGameDialog::GameFileExport( const IntImportCallback& importCallback ) const {
	// use m_sGameFile to set value
	if( const auto found = std::ranges::find( mGames, m_sGameFile.m_latched, &CGameDescription::mGameFile ); found != mGames.cend() )
		m_nComboSelect = std::distance( mGames.cbegin(), found );
	importCallback( m_nComboSelect );
}

void CGameDialog::CreateGlobalFrame( PreferencesPage& page, bool global ){
	std::vector<const char*> games;
	games.reserve( mGames.size() );
	for ( const auto *game : mGames )
	{
		games.push_back( game->getRequiredKeyValue( "name" ) );
	}
	page.appendCombo(
	    "Select the game",
	    StringArrayRange( games ),
	    global?
	    IntImportCallback( MemberCaller<CGameDialog, void(int), &CGameDialog::GameFileAssign>( *this ) ):
	    IntImportCallback( MemberCaller<CGameDialog, void(int), &CGameDialog::GameFileImport>( *this ) ),
	    ConstMemberCaller<CGameDialog, void(const IntImportCallback&), &CGameDialog::GameFileExport>( *this )
	);
	page.appendCheckBox( "Startup", "Show Global Preferences", m_bGamePrompt );
}

void CGameDialog::ScanForGames(){
	const auto path = StringStream( AppPath_get(), "gamepacks/games/" );

	globalOutputStream() << "Scanning for game description files: " << path << '\n';

	/*!
	   \todo FIXME LINUX:
	   do we put game description files below AppPath, or in ~/.radiant
	   i.e. read only or read/write?
	   my guess .. readonly cause it's an install
	   we will probably want to add ~/.radiant/<version>/games/ scanning on top of that for developers
	   (if that's really needed)
	 */

	Directory_forEach( path, matchFileExtension( "game", [&]( const char *name ){
		const auto strPath = StringStream( path, name );
		globalOutputStream() << strPath << '\n';

		xmlDocPtr pDoc = xmlParseFile( strPath );
		if ( pDoc ) {
			mGames.push_back( new CGameDescription( pDoc, name ) );
			xmlFreeDoc( pDoc );
		}
		else
		{
			globalErrorStream() << "XML parser failed on " << SingleQuoted( strPath ) << '\n';
		}
	}));
}

void CGameDialog::InitGlobalPrefPath(){
	g_Preferences.m_global_rc_path = SettingsPath_get();
}

void CGameDialog::Reset(){
	if ( g_Preferences.m_global_rc_path.empty() ) {
		InitGlobalPrefPath();
	}

	file_remove( StringStream( g_Preferences.m_global_rc_path, PREFS_GLOBAL_FILENAME ) );
}

void CGameDialog::Init(){
	InitGlobalPrefPath();
	LoadPrefs();
	theme_construct(); // after global prefs, b4 any normal windows
	ScanForGames();
	if ( mGames.empty() ) {
		Error( "Didn't find any valid game file descriptions, aborting\n" );
	}
	else
	{
		mGames.sort( []( const CGameDescription* one, const CGameDescription* another ){
			return one->mGameFile < another->mGameFile;
		} );
	}

	CGameDescription* currentGameDescription = 0;

	if ( !m_bGamePrompt ) {
		// search by .game name
		if( auto found = std::ranges::find( mGames, m_sGameFile.m_value, &CGameDescription::mGameFile ); found != mGames.end() )
			currentGameDescription = *found;
	}
	if ( !currentGameDescription ) {
		DoGameDialog();
		// use m_nComboSelect to identify the game to run as and set the globals
		currentGameDescription = GameDescriptionForComboItem();
		ASSERT_NOTNULL( currentGameDescription );
	}
	g_pGameDescription = currentGameDescription;

	g_pGameDescription->Dump();
}

CGameDialog::~CGameDialog(){
	// free all the game descriptions
	for ( auto& game : mGames )
	{
		delete std::exchange( game, nullptr );
	}
}

inline const char* GameDescription_getIdentifier( const CGameDescription& gameDescription ){
	const char* identifier = gameDescription.getKeyValue( "index" );
	if ( string_empty( identifier ) ) {
		identifier = "1";
	}
	return identifier;
}

void CGameDialog::AddPacksURL( StringOutputStream &URL ){
	// add the URLs for the list of game packs installed
	// FIXME: this is kinda hardcoded for now..
	for ( const CGameDescription *iGame : mGames )
	{
		URL << "&Games_dlup%5B%5D=" << GameDescription_getIdentifier( *iGame );
	}
}

CGameDialog g_GamesDialog;


// =============================================================================
// Widget callbacks for PrefsDlg

// =============================================================================
// PrefsDlg class

/*
   ========

   very first prefs init deals with selecting the game and the game tools path
   then we can load .ini stuff

   using prefs / ini settings:
   those are per-game

   look in ~/.radiant/<version>/gamename
   ========
 */

constexpr const char* PREFS_LOCAL_FILENAME = "local.pref";

void PrefsDlg::Init(){
	// m_global_rc_path has been set above
	// m_rc_path is for game specific preferences
	// takes the form: global-pref-path/gamename/prefs-file

	// this is common to win32 and Linux init now
	// game sub-dir
	m_rc_path = StringStream( m_global_rc_path, g_pGameDescription->mGameFile.c_str(), '/' );
	Q_mkdir( m_rc_path.c_str() );

	// then the ini file
	m_inipath = StringStream( m_rc_path, PREFS_LOCAL_FILENAME );
}


typedef std::list<PreferenceGroupCallback> PreferenceGroupCallbacks;

inline void PreferenceGroupCallbacks_constructGroup( const PreferenceGroupCallbacks& callbacks, PreferenceGroup& group ){
	for ( const auto& cb : callbacks )
	{
		cb( group );
	}
}


inline void PreferenceGroupCallbacks_pushBack( PreferenceGroupCallbacks& callbacks, const PreferenceGroupCallback& callback ){
	callbacks.push_back( callback );
}

typedef std::list<PreferencesPageCallback> PreferencesPageCallbacks;

inline void PreferencesPageCallbacks_constructPage( const PreferencesPageCallbacks& callbacks, PreferencesPage& page ){
	for ( const auto& cb : callbacks )
	{
		cb( page );
	}
}

inline void PreferencesPageCallbacks_pushBack( PreferencesPageCallbacks& callbacks, const PreferencesPageCallback& callback ){
	callbacks.push_back( callback );
}

PreferencesPageCallbacks g_gamePreferences;
void PreferencesDialog_addGamePreferences( const PreferencesPageCallback& callback ){
	PreferencesPageCallbacks_pushBack( g_gamePreferences, callback );
}
PreferenceGroupCallbacks g_gameCallbacks;
void PreferencesDialog_addGamePage( const PreferenceGroupCallback& callback ){
	PreferenceGroupCallbacks_pushBack( g_gameCallbacks, callback );
}

PreferencesPageCallbacks g_interfacePreferences;
void PreferencesDialog_addInterfacePreferences( const PreferencesPageCallback& callback ){
	PreferencesPageCallbacks_pushBack( g_interfacePreferences, callback );
}
PreferenceGroupCallbacks g_interfaceCallbacks;
void PreferencesDialog_addInterfacePage( const PreferenceGroupCallback& callback ){
	PreferenceGroupCallbacks_pushBack( g_interfaceCallbacks, callback );
}

PreferencesPageCallbacks g_displayPreferences;
void PreferencesDialog_addDisplayPreferences( const PreferencesPageCallback& callback ){
	PreferencesPageCallbacks_pushBack( g_displayPreferences, callback );
}
PreferenceGroupCallbacks g_displayCallbacks;
void PreferencesDialog_addDisplayPage( const PreferenceGroupCallback& callback ){
	PreferenceGroupCallbacks_pushBack( g_displayCallbacks, callback );
}

PreferencesPageCallbacks g_settingsPreferences;
void PreferencesDialog_addSettingsPreferences( const PreferencesPageCallback& callback ){
	PreferencesPageCallbacks_pushBack( g_settingsPreferences, callback );
}
PreferenceGroupCallbacks g_settingsCallbacks;
void PreferencesDialog_addSettingsPage( const PreferenceGroupCallback& callback ){
	PreferenceGroupCallbacks_pushBack( g_settingsCallbacks, callback );
}

void PreferencesDialog_constructTree( PreferenceTree& tree ){
	{
		PreferencesPage page( tree.createTopPage( "Global", "Global Preferences" ) );
		Global_constructPreferences( page );
	}
	{
		PreferencesPage page( tree.group().createPage( "Game", "Game" ) );
		g_GamesDialog.CreateGlobalFrame( page, false );
	}
	{
		PreferencesPage page( tree.createTopPage( "Game", "Game Settings" ) );
		Game_constructPreferences( page );
		PreferencesPageCallbacks_constructPage( g_gamePreferences, page );
	}
	PreferenceGroupCallbacks_constructGroup( g_gameCallbacks, tree.group() );
	{
		PreferencesPage page( tree.createTopPage( "Interface", "Interface Preferences" ) );
		PreferencesPageCallbacks_constructPage( g_interfacePreferences, page );
		Interface_constructPreferences( page );
	}
	PreferenceGroupCallbacks_constructGroup( g_interfaceCallbacks, tree.group() );
	{
		PreferencesPage page( tree.createTopPage( "Display", "Display Preferences" ) );
		PreferencesPageCallbacks_constructPage( g_displayPreferences, page );
	}
	PreferenceGroupCallbacks_constructGroup( g_displayCallbacks, tree.group() );
	{
		PreferencesPage page( tree.createTopPage( "Settings", "General Settings" ) );
		PreferencesPageCallbacks_constructPage( g_settingsPreferences, page );
	}
	PreferenceGroupCallbacks_constructGroup( g_settingsCallbacks, tree.group() );
}

preferences_globals_t g_preferences_globals;

PrefsDlg g_Preferences;               // global prefs instance


PreferenceDictionary g_preferences;

PreferenceSystem& GetPreferenceSystem(){
	return g_preferences;
}

class PreferenceSystemAPI
{
	PreferenceSystem* m_preferencesystem;
public:
	typedef PreferenceSystem Type;
	STRING_CONSTANT( Name, "*" );

	PreferenceSystemAPI() : m_preferencesystem( &GetPreferenceSystem() ){
	}
	PreferenceSystem* getTable(){
		return m_preferencesystem;
	}
};

#include "modulesystem/singletonmodule.h"
#include "modulesystem/moduleregistry.h"

typedef SingletonModule<PreferenceSystemAPI> PreferenceSystemModule;
typedef Static<PreferenceSystemModule> StaticPreferenceSystemModule;
StaticRegisterModule staticRegisterPreferenceSystem( StaticPreferenceSystemModule::instance() );

void Preferences_Load(){
	g_GamesDialog.LoadPrefs();

	globalOutputStream() << "loading local preferences from " << g_Preferences.m_inipath << '\n';

	if ( !Preferences_Load( g_preferences, g_Preferences.m_inipath.c_str(), g_GamesDialog.m_sGameFile.m_value.c_str() ) ) {
		globalWarningStream() << "failed to load local preferences from " << g_Preferences.m_inipath << '\n';
	}
}

void Preferences_Save(){
	if ( g_preferences_globals.disable_ini ) {
		return;
	}

	g_GamesDialog.SavePrefs();

	globalOutputStream() << "saving local preferences to " << g_Preferences.m_inipath << '\n';

	if ( !Preferences_Save_Safe( g_preferences, g_Preferences.m_inipath.c_str() ) ) {
		globalWarningStream() << "failed to save local preferences to " << g_Preferences.m_inipath << '\n';
	}
}

void Preferences_Reset(){
	file_remove( g_Preferences.m_inipath.c_str() );
}


std::vector<const char*> g_restart_required;

void PreferencesDialog_restartRequired( const char* staticName ){
	g_restart_required.push_back( staticName );
}

void GameName_importString( const char* value ){
	gamename_set( value );
}
typedef FreeCaller<void(const char*), GameName_importString> GameNameImportStringCaller;
void GameName_exportString( const StringImportCallback& importer ){
	importer( gamename_get() );
}
typedef FreeCaller<void(const StringImportCallback&), GameName_exportString> GameNameExportStringCaller;

void GameMode_importString( const char* value ){
	gamemode_set( value );
}
typedef FreeCaller<void(const char*), GameMode_importString> GameModeImportStringCaller;
void GameMode_exportString( const StringImportCallback& importer ){
	importer( gamemode_get() );
}
typedef FreeCaller<void(const StringImportCallback&), GameMode_exportString> GameModeExportStringCaller;


void RegisterPreferences( PreferenceSystem& preferences ){
	preferences.registerPreference( "CustomShaderEditorCommand", CopiedStringImportStringCaller( g_TextEditor_editorCommand ), CopiedStringExportStringCaller( g_TextEditor_editorCommand ) );

	preferences.registerPreference( "GameName", GameNameImportStringCaller(), GameNameExportStringCaller() );
	preferences.registerPreference( "GameMode", GameModeImportStringCaller(), GameModeExportStringCaller() );
}

void Preferences_Init(){
	RegisterPreferences( GetPreferenceSystem() );
}
