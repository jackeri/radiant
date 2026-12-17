/*
   Preferences dialog and game selection of the ImGui editor (Qt: preferencedialog.cpp and the game page
   of qtdialogs.cpp). The core describes the pages (PreferencesDialog_constructTree); the builder here
   records their controls once. Each time the dialog opens, the controls read the current values; OK
   applies all of them, saves the preferences and asks for a restart if a change needs one.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"

#include "preferences.h"
#include "gamecombo.h"
#include "mainframe.h"
#include "uidialogs.h"
#include "stringio.h"
#include "os/path.h"
#include "stream/stringstream.h"

#include "imgui.h"

#include <filesystem>
#include <memory>
#include <vector>

namespace
{

/// a control of a preferences page with the value it shows
struct Item
{
	enum class Kind { check, combo, slider, radio, entry, path, spinner, custom } kind;
	CopiedString name, flag;
	std::vector<CopiedString> values;                 ///< combo and radio choices
	Callback<StringArrayRange()> deferredValues;      ///< combo choices known once OpenGL runs
	bool deferred = false;
	bool isFloat = false;
	bool directory = false;                           ///< a path entry browses for a folder
	double lower = 0, upper = 0;
	int decimals = 2;

	bool b = false;
	int i = 0;
	float f = 0;
	char text[1024] = "";

	BoolImportCallback boolImport;     BoolExportCallback boolExport;
	IntImportCallback intImport;       IntExportCallback intExport;
	FloatImportCallback floatImport;   FloatExportCallback floatExport;
	StringImportCallback stringImport; StringExportCallback stringExport;

	/// custom controls (the game page): read, draw and apply
	std::function<void()> customRead, customDraw, customApply;

	Item* toggle = nullptr; ///< enabled only while this check box is checked and enabled

	Item( Kind kind, const char* name ) : kind( kind ), name( name ){
	}
	bool enabled() const {
		return toggle == nullptr || ( toggle->b && toggle->enabled() );
	}
	void read(){
		switch ( kind )
		{
		case Kind::check: boolExport( BoolImportCaller( b ) ); break;
		case Kind::entry:
		case Kind::path: {
			CopiedString s;
			stringExport( StringImportCaller( s ) );
			strncpy( text, s.c_str(), sizeof( text ) - 1 );
			break;
		}
		case Kind::custom: customRead(); break;
		default:
			if ( isFloat )
				floatExport( FloatImportCaller( f ) );
			else
				intExport( IntImportCaller( i ) );
			break;
		}
	}
	void apply(){
		switch ( kind )
		{
		case Kind::check: boolImport( b ); break;
		case Kind::entry:
		case Kind::path: stringImport( text ); break;
		case Kind::custom: customApply(); break;
		default:
			if ( isFloat )
				floatImport( f );
			else
				intImport( i );
			break;
		}
	}
};

struct Page
{
	CopiedString treeName, frameName;
	int parent; ///< page index; -1 at the top
	std::vector<std::unique_ptr<Item>> items;
};

std::vector<Page> g_pages;
int g_currentPage = 0;

Page* g_buildingPage = nullptr;    ///< the page the builder appends to (Game_constructPreferences)

PreferenceItem* handle( Item* item ){
	return reinterpret_cast<PreferenceItem*>( item );
}

class Builder : public PreferencesPageBuilder
{
	int m_page;
	Page& page(){ return g_pages[m_page]; }
	Item* add( Item::Kind kind, const char* name ){
		g_buildingPage = &page();
		page().items.push_back( std::make_unique<Item>( kind, name ) );
		return page().items.back().get();
	}
	static void copyValues( Item* item, StringArrayRange values ){
		for ( const char* v : values )
			item->values.emplace_back( v );
	}
public:
	explicit Builder( int page ) : m_page( page ){
		g_buildingPage = &this->page();
	}
	PreferenceItem* appendCheckBox( const char* name, const char* flag, const BoolImportCallback& importCallback, const BoolExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::check, name );
		item->flag = flag;
		item->boolImport = importCallback;
		item->boolExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendCombo( const char* name, StringArrayRange values, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::combo, name );
		copyValues( item, values );
		item->intImport = importCallback;
		item->intExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendDeferredCombo( const char* name, const Callback<StringArrayRange()>& values, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::combo, name );
		item->deferredValues = values;
		item->deferred = true;
		item->intImport = importCallback;
		item->intExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendSlider( const char* name, int lower, int upper, int, int, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::slider, name );
		item->lower = lower;
		item->upper = upper;
		item->intImport = importCallback;
		item->intExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendSlider( const char* name, double lower, double upper, double, double, const FloatImportCallback& importCallback, const FloatExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::slider, name );
		item->isFloat = true;
		item->lower = lower;
		item->upper = upper;
		item->floatImport = importCallback;
		item->floatExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendRadio( const char* name, StringArrayRange names, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::radio, name );
		copyValues( item, names );
		item->intImport = importCallback;
		item->intExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendRadioIcons( const char* name, StringArrayRange icons, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::radio, name );
		for ( const char* icon : icons ) // the icon's name without its extension
			item->values.emplace_back( StringStream<64>( PathExtensionless( icon ) ) );
		item->intImport = importCallback;
		item->intExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendEntry( const char* name, const StringImportCallback& importCallback, const StringExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::entry, name );
		item->stringImport = importCallback;
		item->stringExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendPathEntry( const char* name, bool browse_directory, const StringImportCallback& importCallback, const StringExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::path, name );
		item->directory = browse_directory;
		item->stringImport = importCallback;
		item->stringExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendSpinner( const char* name, int lower, int upper, const IntImportCallback& importCallback, const IntExportCallback& exportCallback ) override {
		Item* item = add( Item::Kind::spinner, name );
		item->lower = lower;
		item->upper = upper;
		item->intImport = importCallback;
		item->intExport = exportCallback;
		return handle( item );
	}
	PreferenceItem* appendSpinner( const char* name, double lower, double upper, const FloatImportCallback& importCallback, const FloatExportCallback& exportCallback, int decimals ) override {
		Item* item = add( Item::Kind::spinner, name );
		item->isFloat = true;
		item->lower = lower;
		item->upper = upper;
		item->decimals = decimals;
		item->floatImport = importCallback;
		item->floatExport = exportCallback;
		return handle( item );
	}
	void connectToggleDependency( PreferenceItem* dependent, PreferenceItem* toggle ) override {
		if ( dependent != nullptr )
			reinterpret_cast<Item*>( dependent )->toggle = reinterpret_cast<Item*>( toggle );
	}
};

PreferencesPage newPage( const char* treeName, const char* frameName, int parent ){
	g_pages.push_back( Page{ treeName, frameName, parent, {} } );
	return PreferencesPage( std::make_shared<Builder>( int( g_pages.size() ) - 1 ) );
}

class Group : public PreferenceGroup
{
public:
	int m_parent = -1;
	PreferencesPage createPage( const char* treeName, const char* frameName ) override {
		return newPage( treeName, frameName, m_parent );
	}
};

class Tree : public PreferenceTree
{
	Group m_group;
public:
	PreferencesPage createTopPage( const char* treeName, const char* frameName ) override {
		m_group.m_parent = int( g_pages.size() );
		return newPage( treeName, frameName, -1 );
	}
	PreferenceGroup& group() override {
		return m_group;
	}
};

// ---- drawing -------------------------------------------------------------------------------------------

void drawItem( Item& item ){
	ImGui::PushID( &item );
	ImGui::TableNextRow();
	ImGui::TableNextColumn();
	ImGui::BeginDisabled( !item.enabled() );
	if ( !item.name.empty() ) {
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( item.name.c_str() );
	}
	ImGui::TableNextColumn();
	ImGui::SetNextItemWidth( -FLT_MIN );
	switch ( item.kind )
	{
	case Item::Kind::check:
		ImGui::Checkbox( item.flag.c_str(), &item.b );
		break;
	case Item::Kind::combo: {
		if ( std::exchange( item.deferred, false ) ) // OpenGL runs now
			for ( const char* v : item.deferredValues() )
				item.values.emplace_back( v );
		const char* shown = item.i >= 0 && item.i < int( item.values.size() ) ? item.values[item.i].c_str() : "";
		if ( ImGui::BeginCombo( "##combo", shown ) ) {
			for ( int i = 0; i < int( item.values.size() ); ++i )
				if ( ImGui::Selectable( item.values[i].c_str(), i == item.i ) )
					item.i = i;
			ImGui::EndCombo();
		}
		break;
	}
	case Item::Kind::slider:
		if ( item.isFloat )
			ImGui::SliderFloat( "##slider", &item.f, item.lower, item.upper, "%.2f" );
		else
			ImGui::SliderInt( "##slider", &item.i, int( item.lower ), int( item.upper ) );
		break;
	case Item::Kind::radio:
		for ( int i = 0; i < int( item.values.size() ); ++i ) {
			if ( i != 0 )
				ImGui::SameLine();
			ImGui::RadioButton( item.values[i].c_str(), &item.i, i );
		}
		break;
	case Item::Kind::entry:
		ImGui::InputText( "##text", item.text, sizeof( item.text ) );
		break;
	case Item::Kind::path: {
		const float button = ImGui::CalcTextSize( "..." ).x + ImGui::GetStyle().FramePadding.x * 2;
		ImGui::SetNextItemWidth( ImGui::GetContentRegionAvail().x - button - ImGui::GetStyle().ItemInnerSpacing.x );
		ImGui::InputText( "##text", item.text, sizeof( item.text ) );
		ImGui::SameLine( 0, ImGui::GetStyle().ItemInnerSpacing.x );
		if ( ImGui::Button( "..." ) ) {
			UI_postCall( [p = &item](){ // a dialog over this one
				const char* path = p->directory ? UI_folderDialog( p->name.c_str(), p->text )
				                                : ui_fileDialog( true, p->name.c_str(), p->text );
				if ( path != nullptr )
					strncpy( p->text, path, sizeof( p->text ) - 1 );
			} );
		}
		break;
	}
	case Item::Kind::spinner:
		if ( item.isFloat ) {
			const auto format = StringStream<16>( "%.", item.decimals, 'f' );
			if ( ImGui::InputFloat( "##spinner", &item.f, 1, 10, format ) )
				item.f = std::clamp( item.f, float( item.lower ), float( item.upper ) );
		}
		else if ( ImGui::InputInt( "##spinner", &item.i ) ) {
			item.i = std::clamp( item.i, int( item.lower ), int( item.upper ) );
		}
		break;
	case Item::Kind::custom:
		item.customDraw();
		break;
	}
	ImGui::EndDisabled();
	ImGui::PopID();
}

void drawTree( int parent ){
	for ( int i = 0; i < int( g_pages.size() ); ++i ) {
		if ( g_pages[i].parent != parent )
			continue;
		const bool hasChildren = std::ranges::any_of( g_pages, [i]( const Page& p ){ return p.parent == i; } );
		ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_DefaultOpen | ImGuiTreeNodeFlags_OpenOnArrow;
		if ( !hasChildren )
			flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
		if ( i == g_currentPage )
			flags |= ImGuiTreeNodeFlags_Selected;
		const bool open = ImGui::TreeNodeEx( reinterpret_cast<void*>( intptr_t( i ) ), flags, "%s", g_pages[i].treeName.c_str() );
		if ( ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen() )
			g_currentPage = i;
		if ( open && hasChildren ) {
			drawTree( i );
			ImGui::TreePop();
		}
	}
}

void drawPage( Page& page ){
	ImGui::SeparatorText( page.frameName.c_str() );
	// the names in full, up to more than half of the width
	const float available = ImGui::GetContentRegionAvail().x;
	float nameWidth = available / 4;
	for ( const auto& item : page.items )
		nameWidth = std::max( nameWidth, ImGui::CalcTextSize( item->name.c_str() ).x + ImGui::GetFontSize() / 2 );
	nameWidth = std::min( nameWidth, available * .6f );
	ImGui::PushID( &page ); // a table keeps its columns: one for each page
	if ( ImGui::BeginTable( "##items", 2, ImGuiTableFlags_SizingFixedFit ) ) {
		ImGui::TableSetupColumn( "name", ImGuiTableColumnFlags_WidthFixed, nameWidth );
		ImGui::TableSetupColumn( "control", ImGuiTableColumnFlags_WidthStretch );
		for ( auto& item : page.items )
			drawItem( *item );
		ImGui::EndTable();
	}
	ImGui::PopID();
}

/// a page without settings is only the heading of others: the first of these is shown instead
void skipHeading(){
	if ( g_currentPage < int( g_pages.size() ) && g_pages[g_currentPage].items.empty() ) {
		const auto child = std::ranges::find( g_pages, g_currentPage, &Page::parent );
		if ( child != g_pages.end() )
			g_currentPage = int( child - g_pages.begin() );
	}
}

enum { c_ok = 1, c_cancel, c_clean };

int drawDialog(){
	const float buttons = ImGui::GetFrameHeightWithSpacing() + ImGui::GetStyle().ItemSpacing.y;
	ImGui::BeginChild( "##tree", ImVec2( ImGui::GetFontSize() * 12, -buttons ), ImGuiChildFlags_Borders | ImGuiChildFlags_ResizeX );
	drawTree( -1 );
	ImGui::EndChild();
	skipHeading();
	ImGui::SameLine();
	ImGui::BeginChild( "##page", ImVec2( 0, -buttons ) );
	if ( g_currentPage < int( g_pages.size() ) )
		drawPage( g_pages[g_currentPage] );
	ImGui::EndChild();

	const float width = ImGui::GetFontSize() * 6;
	int result = 0;
	if ( ImGui::Button( "Clean", ImVec2( width, 0 ) ) )
		result = c_clean;
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Close the editor and reset all its preferences" );
	ImGui::SameLine( ImGui::GetContentRegionMax().x - width * 2 - ImGui::GetStyle().ItemSpacing.x );
	if ( ImGui::Button( "OK", ImVec2( width, 0 ) ) )
		result = c_ok;
	ImGui::SameLine();
	if ( ImGui::Button( "Cancel", ImVec2( width, 0 ) ) )
		result = c_cancel;
	return result;
}

void readAll(){
	for ( auto& page : g_pages )
		for ( auto& item : page.items )
			item->read();
}

void applyAll(){
	for ( auto& page : g_pages )
		for ( auto& item : page.items )
			item->apply();
}

} // namespace

void PreferencesDialog_showDialog(){
	if ( g_pages.empty() ) {
		Tree tree;
		PreferencesDialog_constructTree( tree );
		g_buildingPage = nullptr;
	}
	readAll();
	switch ( UI_dialog( "Preferences", 900, 600, drawDialog, c_cancel ) )
	{
	case c_ok:
		applyAll();
		Preferences_Save();
		UpdateAllWindows();
		if ( !g_restart_required.empty() ) {
			auto message = StringStream( "Preference changes require a restart:\n\n" );
			for ( const auto *i : g_restart_required )
				message << i << '\n';
			g_restart_required.clear();
			message << "\nRestart now?";
			if ( ui_messageBox( message, "Restart is required", EMessageBoxType::Question ) == eIDYES )
				Radiant_Restart();
		}
		break;
	case c_clean:
		if ( ui_messageBox( "This will close " RADIANT_APP_NAME " and clean the corresponding registry entries.\n"
		                    "Next time you start " RADIANT_APP_NAME " it will be good as new. Do you wish to continue?",
		                    "Reset Registry", EMessageBoxType::Warning, eIDYES | eIDNO ) == eIDYES ) {
			g_preferences_globals.disable_ini = true;
			Preferences_Reset();
			MainFrame_quit();
		}
		break;
	default:
		break;
	}
}

// ---- game selection ------------------------------------------------------------------------------------

namespace
{
/// One page of preferences in a dialog with only OK (the startup dialogs). Without a window yet, the
/// values stay as they are.
void runPageDialog( const char* title, const char* frameName, const char* text, void ( *construct )( PreferencesPage& ) ){
	std::vector<Page> pages;
	std::swap( pages, g_pages ); // the preferences dialog's
	{
		PreferencesPage page = newPage( frameName, frameName, -1 );
		construct( page );
	}
	readAll();
	UI_dialog( title, 560, 260, [text](){
		if ( text != nullptr )
			ImGui::TextWrapped( "%s", text );
		drawPage( g_pages[0] );
		ImGui::Spacing();
		return ImGui::Button( "OK", ImVec2( ImGui::GetFontSize() * 6, 0 ) ) ? int( c_ok ) : 0;
	}, c_ok );
	applyAll();
	std::swap( pages, g_pages );
}
}

void GameDialog_run(){
	// the game chosen at startup: the "Game settings" of the global preferences
	runPageDialog( "Global Preferences", "Game settings", nullptr, []( PreferencesPage& page ){
		Global_constructPreferences( page );
		g_GamesDialog.CreateGlobalFrame( page, true );
	} );
}

void PathsDialog_run(){
	// first start, or the engine path does not exist
#if defined( WIN32 )
	const char* engine = g_pGameDescription->getKeyValue( "engine_win32" );
#elif defined( __APPLE__ )
	const char* engine = g_pGameDescription->getKeyValue( "engine_macos" );
#else
	const char* engine = g_pGameDescription->getKeyValue( "engine_linux" );
#endif
	// gamepacks need not name an executable for every platform
	static CopiedString s_text;
	s_text = string_empty( engine )
	         ? StringStream( "Select directory, where game executable sits" ).c_str()
	         : StringStream( "Select directory, where game executable sits (typically ", Quoted( engine ), ")" ).c_str();
	runPageDialog( "Engine Path Configuration", "Path settings", s_text.c_str(), Paths_constructPreferences );
}

void Game_constructPreferences( PreferencesPage& page ){
	// the mod: base game, known mod or a custom fs_game directory
	Page& target = *g_buildingPage;
	auto item = std::make_unique<Item>( Item::Kind::custom, "Select mod" );
	struct State
	{
		int game = 0;
		char fsGame[256] = "";
		bool sensitive = false;
		std::vector<CopiedString> games, directories;
	};
	auto state = std::make_shared<State>();
	state->games.emplace_back( globalGameComboConfiguration().basegame );
	if ( !string_empty( globalGameComboConfiguration().known ) )
		state->games.emplace_back( globalGameComboConfiguration().known );
	state->games.emplace_back( globalGameComboConfiguration().custom );
	item->customRead = [state](){
		const gamecombo_t gamecombo = gamecombo_for_dir( gamename_get() );
		state->game = gamecombo.game;
		strncpy( state->fsGame, gamecombo.fs_game, sizeof( state->fsGame ) - 1 );
		state->sensitive = gamecombo.sensitive;
		state->directories.clear();
		std::error_code err;
		for ( const auto& entry : std::filesystem::directory_iterator( EnginePath_get(), std::filesystem::directory_options::skip_permission_denied, err ) )
			if ( entry.is_directory() )
				state->directories.emplace_back( entry.path().filename().string().c_str() );
	};
	item->customDraw = [state](){
		if ( ImGui::BeginCombo( "##mod", state->games[std::min<std::size_t>( state->game, state->games.size() - 1 )].c_str() ) ) {
			for ( int i = 0; i < int( state->games.size() ); ++i ) {
				if ( ImGui::Selectable( state->games[i].c_str(), i == state->game ) ) {
					const gamecombo_t gamecombo = gamecombo_for_gamename( state->games[i].c_str() );
					state->game = i;
					strncpy( state->fsGame, gamecombo.fs_game, sizeof( state->fsGame ) - 1 );
					state->sensitive = gamecombo.sensitive;
				}
			}
			ImGui::EndCombo();
		}
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "fs_game" );
		ImGui::TableNextColumn();
		ImGui::BeginDisabled( !state->sensitive );
		const float button = ImGui::GetFrameHeight();
		ImGui::SetNextItemWidth( ImGui::GetContentRegionAvail().x - button - ImGui::GetStyle().ItemInnerSpacing.x );
		ImGui::InputText( "##fs_game", state->fsGame, sizeof( state->fsGame ) );
		ImGui::SameLine( 0, ImGui::GetStyle().ItemInnerSpacing.x );
		if ( ImGui::BeginCombo( "##directories", nullptr, ImGuiComboFlags_NoPreview | ImGuiComboFlags_PopupAlignLeft ) ) {
			for ( const auto& dir : state->directories )
				if ( ImGui::Selectable( dir.c_str() ) )
					strncpy( state->fsGame, dir.c_str(), sizeof( state->fsGame ) - 1 );
			ImGui::EndCombo();
		}
		ImGui::EndDisabled();
	};
	item->customApply = [state](){
		Game_setDirectory( state->fsGame );
	};
	target.items.push_back( std::move( item ) );

	if ( globalMappingMode().do_mapping_mode ) {
		page.appendCombo( "Mapping mode",
		                  (const char*[]){ globalMappingMode().sp_mapping_mode, globalMappingMode().mp_mapping_mode },
		                  IntImportCallback( GameModeImportCaller() ),
		                  IntExportCallback( GameModeExportCaller() ) );
	}
}
