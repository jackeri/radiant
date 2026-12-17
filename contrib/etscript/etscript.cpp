/*
   Extension for Wolfenstein: Enemy Territory: shows where the map script puts things when the map starts, and adds a
   check of the spawns to the Problems window.
   It is loaded for games with extensions="etscript" in their .game file.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "spawncheck.h"
#include "startview.h"

#include "debugging/debugging.h"
#include "ibrush.h"
#include "ientity.h"
#include "ifilesystem.h"
#include "igl.h"
#include "iglrender.h"
#include "iplugin.h"
#include "irender.h"
#include "iscenegraph.h"
#include "iundo.h"
#include "preferencesystem.h"
#include "qerplugin.h"

#include "generic/callback.h"
#include "modulesystem/singletonmodule.h"
#include "os/file.h"
#include "os/path.h"
#include "scenelib.h"
#include "signal/isignal.h"
#include "stream/stringstream.h"
#include "stream/textfilestream.h"
#include "string/string.h"
#include "stringio.h"

#include <optional>

namespace
{
constexpr const char* c_commandShow = "Show Start Positions";
constexpr const char* c_commandRead = "Read Script Again";

class EtScript final : public UndoTracker
{
	StartView m_view;
	MapScript m_script;
	SpawnCheck m_spawnCheck{ m_script };
	ModelTags m_tags;
	std::string m_mapName;
	std::optional<std::string> m_text; ///< of the script, if there is one
	std::set<std::string> m_printed;
	bool m_changed = true;
	SignalHandlerId m_sceneChanged, m_mapOpenChanged, m_editorActivated;

	static EtScript* s_instance;

	static std::string scriptName( const char* mapName ){
		return std::string( StringStream( PathExtensionless( mapName ), ".script" ).c_str() );
	}
	/// \returns the script next to the map, else the one in the files of the game
	/// \param path is set to where it is
	static std::optional<std::string> readScript( const std::string& mapName, std::string& path ){
		path = scriptName( mapName.c_str() );
		if ( file_exists( path.c_str() ) ) {
			TextFileInputStream file( path.c_str() );
			if ( !file.failed() ) {
				std::string text;
				char buffer[4096];
				while ( const std::size_t size = file.read( buffer, sizeof( buffer ) ) )
					text.append( buffer, size );
				return text;
			}
		}
		const std::string name = std::string( "maps/" ) + path_get_filename_start( path.c_str() );
		void* buffer = nullptr;
		const std::size_t size = GlobalFileSystem().loadFile( name.c_str(), &buffer );
		if ( buffer == nullptr )
			return std::nullopt;
		path = name + " of the game";
		std::string text( static_cast<const char*>( buffer ), size );
		GlobalFileSystem().freeFile( buffer );
		return text;
	}
	/// \returns true if the script is another than before
	bool read( bool always ){
		m_mapName = GlobalRadiant().getMapName();
		std::string path;
		std::optional<std::string> text = readScript( m_mapName, path );
		if ( text == m_text && !always )
			return false;
		m_text = std::move( text );
		m_tags.clear();
		m_printed.clear();
		m_script.parse( m_text.has_value() ? *m_text : std::string() );
		if ( m_text.has_value() ) {
			globalOutputStream() << "ET script: read " << path << '\n';
			if ( !m_script.error().empty() )
				globalWarningStream() << "ET script: " << m_script.error() << ". The game stops here with an error\n";
		}
		m_changed = true;
		return true;
	}

	void changed(){
		m_changed = true;
	}
	typedef MemberCaller<EtScript, void(), &EtScript::changed> ChangedCaller;

	void mapOpenChanged(){
		m_view.set( {} ); // the entities are gone or will be
		if ( GlobalRadiant().isMapOpen() )
			read( true );
		else
			m_script.parse( "" );
		m_changed = true;
	}
	typedef MemberCaller<EtScript, void(), &EtScript::mapOpenChanged> MapOpenChangedCaller;

	void editorActivated(){
		if ( GlobalRadiant().isMapOpen() && read( false ) )
			SceneChangeNotify();
	}
	typedef MemberCaller<EtScript, void(), &EtScript::editorActivated> EditorActivatedCaller;

	void update(){
		if ( !m_changed )
			return;
		m_changed = false;
		if ( !GlobalRadiant().isMapOpen() )
			return m_view.set( {} );
		if ( m_mapName != GlobalRadiant().getMapName() ) // saved under another name
			read( false );
		if ( !show || m_script.empty() )
			return m_view.set( {} );
		std::set<std::string> messages;
		m_view.set( StartPositions_find( m_script, m_tags, messages ) );
		for ( const std::string& message : messages )
			if ( m_printed.insert( message ).second )
				globalWarningStream() << "ET script: " << message << '\n';
	}
public:
	static bool show;

	EtScript(){
		s_instance = this;
		m_view.update = [](){ s_instance->update(); };
		m_sceneChanged = GlobalSceneGraph().addSceneChangedCallback( SignalHandler( ChangedCaller( *this ) ) );
		m_mapOpenChanged = GlobalRadiant().mapOpenChanged_connect( SignalHandler( MapOpenChangedCaller( *this ) ) );
		m_editorActivated = GlobalRadiant().editorActivated_connect( SignalHandler( EditorActivatedCaller( *this ) ) );
		GlobalUndoSystem().trackerAttach( *this );
		if ( GlobalRadiant().mapCheck_add != nullptr )
			GlobalRadiant().mapCheck_add( m_spawnCheck );
	}
	~EtScript(){
		if ( GlobalRadiant().mapCheck_remove != nullptr )
			GlobalRadiant().mapCheck_remove( m_spawnCheck );
		GlobalUndoSystem().trackerDetach( *this );
		GlobalRadiant().editorActivated_disconnect( m_editorActivated );
		GlobalRadiant().mapOpenChanged_disconnect( m_mapOpenChanged );
		GlobalSceneGraph().removeSceneChangedCallback( m_sceneChanged );
		s_instance = nullptr;
	}

	// keys without an effect on the picture of the entity do not change the scene
	void clear() override {
		changed();
	}
	void begin() override {
		changed();
	}
	void undo() override {
		changed();
	}
	void redo() override {
		changed();
	}

	void toggle(){
		show = !show;
		globalOutputStream() << "ET script: start positions are " << ( show ? "shown\n" : "hidden\n" );
		changed();
		SceneChangeNotify();
	}
	void readAgain(){
		read( true );
		if ( !m_text.has_value() )
			globalWarningStream() << "ET script: there is no " << scriptName( m_mapName.c_str() ) << '\n';
		update();
		m_view.print();
		SceneChangeNotify();
	}
};

EtScript* EtScript::s_instance;
bool EtScript::show = true;

EtScript* g_etScript;

const char* init( void*, void* ){
	return "";
}
const char* getName(){
	return "ETScript";
}
const char* getCommandList(){
	return "Show Start Positions;Read Script Again";
}
const char* getCommandTitleList(){
	return "";
}
const bool* getCommandState( const char* command ){
	return string_equal( command, c_commandShow ) ? &EtScript::show : nullptr;
}
void dispatch( const char* command, float*, float*, bool ){
	if ( string_equal( command, c_commandShow ) )
		g_etScript->toggle();
	else if ( string_equal( command, c_commandRead ) )
		g_etScript->readAgain();
}

class EtScriptDependencies :
	public GlobalRadiantModuleRef,
	public GlobalFileSystemModuleRef,
	public GlobalSceneGraphModuleRef,
	public GlobalEntityModuleRef,
	public GlobalBrushModuleRef,
	public GlobalShaderCacheModuleRef,
	public GlobalOpenGLModuleRef,
	public GlobalOpenGLStateLibraryModuleRef,
	public GlobalUndoModuleRef,
	public GlobalPreferenceSystemModuleRef
{
public:
	EtScriptDependencies() :
		GlobalEntityModuleRef( GlobalRadiant().getRequiredGameDescriptionKeyValue( "entities" ) ),
		GlobalBrushModuleRef( GlobalRadiant().getRequiredGameDescriptionKeyValue( "brushtypes" ) ){
	}
};

class EtScriptModule
{
	_QERPluginTable m_plugin;
	EtScript m_script;
public:
	typedef _QERPluginTable Type;
	STRING_CONSTANT( Name, "ETScript" );

	EtScriptModule(){
		m_plugin.m_pfnQERPlug_Init = init;
		m_plugin.m_pfnQERPlug_GetName = getName;
		m_plugin.m_pfnQERPlug_GetCommandList = getCommandList;
		m_plugin.m_pfnQERPlug_GetCommandTitleList = getCommandTitleList;
		m_plugin.m_pfnQERPlug_Dispatch = dispatch;
		m_plugin.m_pfnQERPlug_GetCommandState = getCommandState;
		g_etScript = &m_script;
		GlobalPreferenceSystem().registerPreference( "ETScriptShowStart", BoolImportStringCaller( EtScript::show ), BoolExportStringCaller( EtScript::show ) );
	}
	_QERPluginTable* getTable(){
		return &m_plugin;
	}
};

typedef SingletonModule<EtScriptModule, EtScriptDependencies> SingletonEtScriptModule;

SingletonEtScriptModule g_etScriptModule;
}

extern "C" void RADIANT_DLLEXPORT Radiant_RegisterModules( ModuleServer& server ){
	initialiseModule( server );
	g_etScriptModule.selfRegister();
}
