/*
   Search window: a box for whatever is remembered of an entity, which also finds what is only similar (typing
   mistakes, numbers nearby), best matches first; and conditions on the properties of entities ("classname is light", "light more than 300"), all
   of which have to be met, and a sortable table of the entities that do. It follows the conditions as they are
   typed and, while the window is shown, the changes of the map.

   The results are only data of the last search: their nodes are not dereferenced, as they may be gone.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "search.h"
#include "scenenodes.h"
#include "ui.h"

#include "commands.h"
#include "eclasslib.h"
#include "ientity.h"
#include "importexport.h"
#include "mainframe.h"
#include "mainloop.h"
#include "map.h"
#include "preferencesystem.h"
#include "signal/isignal.h"
#include "stringio.h"

#include "imgui.h"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace
{
enum EComparison
{
	eIs,
	eIsNot,
	eContains,
	eContainsNot,
	eSimilar,
	eMore,
	eLess,
	eSet,
	eNotSet,
};
constexpr const char* c_comparisons = "is\0is not\0contains\0does not contain\0is similar to\0more than\0less than\0is set\0is not set\0";

struct Condition
{
	char key[64] = "";
	int comparison = eIs;
	char value[256] = "";

	bool needsValue() const {
		return comparison != eSet && comparison != eNotSet;
	}
	/// else it is not finished, and left out
	bool active() const {
		return needsValue() ? !string_empty( value ) : !string_empty( key );
	}
};

struct Cell
{
	std::string text;
	bool isDefault = false; ///< the entity does not have the key
};

struct Result
{
	const scene::Node* node; ///< compared only
	int entity;              ///< number, as Find Entity/Brush counts
	bool hidden;
	float score;             ///< how well it matches g_text
	std::vector<Cell> cells; ///< for g_columns
};

bool g_shown = false;
char g_text[256] = "";             ///< anything remembered
bool g_focusText = false;
std::size_t g_parts = 0;            ///< of g_text that each result has
std::size_t g_allParts = 0;
std::vector<Condition> g_conditions;
std::vector<std::string> g_columns; ///< keys; "" : what g_text or an "any property" condition found
std::vector<Result> g_results;
std::set<const scene::Node*> g_clicked;
bool g_dirty = true;
bool g_unsorted = true;

// ---- finding -------------------------------------------------------------------------------------------

/// what the game takes if the entity does not have the key
const char* defaultValue( const Entity& entity, const char* key ){
	const char* value = EntityClass_valueForKey( entity.getEntityClass(), key );
	if ( string_empty( value ) && string_equal( key, "light" ) && string_equal_prefix_nocase( entity.getClassName(), "light" ) )
		return "300"; // only in the description of the class; as the views draw the radius
	return value;
}

typedef std::vector<std::string> Words;

Words split( const char* text ){
	Words words;
	std::string word;
	for ( ; ; ++text ) {
		if ( *text != '\0' && !std::isspace( static_cast<unsigned char>( *text ) ) ) {
			word += char( std::tolower( static_cast<unsigned char>( *text ) ) );
			continue;
		}
		if ( !word.empty() )
			words.push_back( std::move( word ) );
		word.clear();
		if ( *text == '\0' )
			return words;
	}
}

/// empty if one is not a number
std::vector<float> numbersOf( const Words& words ){
	std::vector<float> numbers;
	for ( const std::string& word : words ) {
		float number;
		if ( !string_parse_float( word.c_str(), number ) || !std::isfinite( number ) )
			return {};
		numbers.push_back( number );
	}
	return numbers;
}

/// the fewest mistakes (a letter wrong, missing, too many, or two swapped) that make \p word a part of \p text
int mistakes( const std::string& word, const std::string& text ){
	std::vector<int> before, last( text.size() + 1, 0 ), row( text.size() + 1 ); // starts anywhere in the text
	for ( std::size_t i = 1; i <= word.size(); ++i ) {
		row[0] = int( i );
		for ( std::size_t j = 1; j <= text.size(); ++j ) {
			row[j] = std::min( { last[j - 1] + ( word[i - 1] != text[j - 1] ), last[j] + 1, row[j - 1] + 1 } );
			if ( i > 1 && j > 1 && word[i - 1] == text[j - 2] && word[i - 2] == text[j - 1] )
				row[j] = std::min( row[j], before[j - 2] + 1 );
		}
		before = last;
		last = row;
	}
	return *std::ranges::min_element( last );
}

/// how well a word fits a text in lower case: 1: the same, 0: not at all
float similarity( const std::string& word, const std::string& text ){
	if ( word == text )
		return 1;
	if ( text.find( word ) != std::string::npos )
		return .8f + .15f * word.size() / text.size();
	if ( !numbersOf( { word } ).empty() )
		return 0; // another number, not a typing mistake
	const int allowed = word.size() < 4 ? 0 : word.size() < 6 ? 1 : word.size() < 10 ? 2 : 3;
	if ( allowed == 0 || text.size() + allowed < word.size() )
		return 0;
	const int count = mistakes( word, text );
	return count > allowed ? 0 : .75f - .15f * count + .05f * std::min( 1.f, float( word.size() ) / text.size() );
}

/// something to look for: words, each to be found somewhere, or numbers, to be found together
class Wanted
{
	Words m_words;
	std::vector<float> m_numbers;
	float m_tolerance = 0;
public:
	Wanted( const char* text ) : m_words( split( text ) ), m_numbers( numbersOf( m_words ) ){
		for ( const float number : m_numbers )
			m_tolerance = std::max( m_tolerance, std::fabs( number ) * .1f );
		if ( m_numbers.size() > 1 ) { // a vector: one part
			std::string all;
			for ( const std::string& word : m_words )
				all += ( all.empty() ? "" : " " ) + word;
			m_words = { all };
		}
	}
	std::size_t size() const {
		return m_words.size();
	}
	/// how well the part \p i fits
	float match( std::size_t i, const char* value ) const {
		const Words words = split( value );
		if ( !m_numbers.empty() )
			if ( const std::vector<float> numbers = numbersOf( words ); !numbers.empty() ) {
				if ( numbers.size() != m_numbers.size() )
					return 0;
				float worst = 0;
				for ( std::size_t n = 0; n < numbers.size(); ++n )
					worst = std::max( worst, std::fabs( numbers[n] - m_numbers[n] ) );
				return worst == 0 ? 1 : worst <= m_tolerance * 1.0001f ? .9f - .4f * worst / m_tolerance : 0;
			}
		std::string text;
		for ( const std::string& word : words )
			text += ( text.empty() ? "" : " " ) + word;
		return similarity( m_words[i], text );
	}
	/// all parts in one value
	bool matches( const char* value ) const {
		for ( std::size_t i = 0; i < size(); ++i )
			if ( match( i, value ) == 0 )
				return false;
		return size() != 0;
	}
};

/// each part in any property or its name; returns how many parts were found
std::size_t matchEntity( const Entity& entity, const Wanted& wanted, std::string& found, float& score ){
	class Best : public Entity::Visitor
	{
	public:
		const Wanted& m_wanted;
		std::vector<std::pair<float, std::string>> m_best;
		Best( const Wanted& wanted ) : m_wanted( wanted ), m_best( wanted.size() ){
		}
		void visit( const char* key, const char* value ) override {
			for ( std::size_t i = 0; i < m_best.size(); ++i ) // a value rather than a name
				if ( const float score = std::max( m_wanted.match( i, value ), m_wanted.match( i, key ) * .9f ); score > m_best[i].first )
					m_best[i] = { score, std::string( key ) + ' ' + value };
		}
	} best( wanted );
	entity.forEachKeyValue( best );
	std::size_t parts = 0;
	std::set<std::string> texts;
	for ( const auto& [partScore, text] : best.m_best ) {
		if ( partScore == 0 )
			continue;
		++parts;
		score += partScore / best.m_best.size();
		if ( texts.insert( text ).second )
			found += ( found.empty() ? "" : ", " ) + text;
	}
	return parts;
}

bool compare( const char* text, const Condition& condition ){
	float number, other;
	const bool numbers = string_parse_float( text, number ) && string_parse_float( condition.value, other );
	switch ( condition.comparison )
	{
	case eIs:
	case eIsNot:
		return numbers ? number == other : string_equal_nocase( text, condition.value );
	case eContains:
	case eContainsNot:
		return string_in_string_nocase( text, condition.value ) != nullptr;
	case eSimilar:
		return Wanted( condition.value ).matches( text );
	case eMore:
		return numbers && number > other;
	case eLess:
		return numbers && number < other;
	}
	return false;
}

/// \p found: the property that met it
bool meets( const Entity& entity, const Condition& condition, std::string* found = nullptr ){
	const bool negative = condition.comparison == eIsNot || condition.comparison == eContainsNot;
	if ( condition.comparison == eSet || condition.comparison == eNotSet )
		return entity.hasKeyValue( condition.key ) == ( condition.comparison == eSet );
	if ( !string_empty( condition.key ) )
		return compare( entity.hasKeyValue( condition.key ) ? entity.getKeyValue( condition.key ) : defaultValue( entity, condition.key ), condition ) != negative;

	class AnyKey : public Entity::Visitor
	{
	public:
		const Condition& m_condition;
		std::string m_found;
		AnyKey( const Condition& condition ) : m_condition( condition ){
		}
		void visit( const char* key, const char* value ) override {
			if ( m_found.empty() && compare( value, m_condition ) )
				m_found = std::string( key ) + ' ' + value;
		}
	} any( condition );
	entity.forEachKeyValue( any );
	if ( found != nullptr && !negative )
		*found = any.m_found;
	return any.m_found.empty() == negative;
}

/// calls \p functor( path, entity, number ) for the entities but worldspawn
template<typename Functor>
void forEachEntity( const Functor& functor ){
	if ( !Map_Valid( g_map ) )
		return;
	const scene::Node* world = Map_FindWorldspawn( g_map );
	int number = -1;
	for ( const scene::Instance* instance : instancesInOrder() )
		if ( const Entity* entity = Node_getEntity( instance->path().top() ) ) {
			++number;
			if ( instance->path().top().get_pointer() != world )
				functor( instance->path(), *entity, number );
		}
}

bool searching(){
	return !split( g_text ).empty() || std::ranges::any_of( g_conditions, &Condition::active );
}

void search(){
	g_dirty = false;
	g_unsorted = true;
	g_results.clear();
	g_columns.clear();
	const Wanted wanted( g_text );
	g_parts = 0;
	g_allParts = wanted.size();
	if ( wanted.size() != 0 )
		g_columns.push_back( "" );
	for ( const Condition& condition : g_conditions )
		if ( condition.active() && !string_equal( condition.key, "classname" ) && std::ranges::find( g_columns, condition.key ) == g_columns.end() )
			g_columns.push_back( condition.key );
	if ( !searching() )
		return;
	forEachEntity( [&wanted]( const scene::Path& path, const Entity& entity, int number ){
		std::string found;
		float score = 0;
		std::size_t parts = 0;
		if ( wanted.size() != 0 && ( parts = matchEntity( entity, wanted, found, score ) ) < std::max<std::size_t>( g_parts, 1 ) )
			return;
		for ( const Condition& condition : g_conditions )
			if ( std::string text; condition.active() && !meets( entity, condition, &text ) )
				return;
			else if ( found.empty() )
				found = text;
		Result result{ path.top().get_pointer(), number, !path.top().get().visible(), score, { { entity.getClassName() } } };
		for ( const std::string& key : g_columns ) {
			if ( key.empty() )
				result.cells.push_back( { found } );
			else if ( entity.hasKeyValue( key.c_str() ) )
				result.cells.push_back( { entity.getKeyValue( key.c_str() ) } );
			else
				result.cells.push_back( { defaultValue( entity, key.c_str() ), true } );
		}
		if ( parts > g_parts ) { // only those with the most parts
			g_parts = parts;
			g_results.clear();
		}
		g_results.push_back( std::move( result ) );
	} );
}

void searchAfterChange();
MainLoopTimer g_timer( makeCallbackF( searchAfterChange ), 400 );

void searchAfterChange(){
	if ( !g_shown || !g_dirty )
		return;
	if ( ImGui::IsAnyMouseDown() ) { // not during a drag
		g_timer.start();
	}
	else {
		search();
		UI_requestFrame();
	}
}

void mapChanged(){
	g_dirty = true;
	if ( g_shown )
		g_timer.start();
}

/// for the signals, whose handlers need an object
void markChanged( bool& ){
	mapChanged();
}

// ---- selecting -----------------------------------------------------------------------------------------

/// the results that are still in the map
void select( std::set<const scene::Node*> nodes, bool focus ){
	if ( g_dirty )
		search();
	std::erase_if( nodes, []( const scene::Node* node ){ return std::ranges::find( g_results, node, &Result::node ) == g_results.end(); } );
	g_clicked = nodes;
	selectNodes( nodes );
	if ( focus && !nodes.empty() )
		FocusAllViews();
	UI_requestFrame();
}

void selectAll(){
	if ( g_dirty )
		search();
	std::set<const scene::Node*> nodes;
	for ( const Result& result : g_results )
		if ( !result.hidden )
			nodes.insert( result.node );
	select( std::move( nodes ), false );
}

// ---- the window ----------------------------------------------------------------------------------------

typedef std::map<std::string, int> Counts;

/// the keys in the map, or the values of the condition's key, of the entities that meet the other conditions
Counts suggestions( std::size_t index, bool values ){
	class Collect : public Entity::Visitor
	{
	public:
		Counts m_counts;
		const char* m_key; ///< null: the keys; "": the values of any
		void visit( const char* key, const char* value ) override {
			if ( m_key == nullptr )
				++m_counts[key];
			else if ( string_empty( m_key ) || string_equal( m_key, key ) )
				++m_counts[value];
		}
	} collect;
	collect.m_key = values ? g_conditions[index].key : nullptr;
	forEachEntity( [&]( const scene::Path&, const Entity& entity, int ){
		for ( std::size_t i = 0; i < g_conditions.size(); ++i )
			if ( i != index && g_conditions[i].active() && !meets( entity, g_conditions[i] ) )
				return;
		entity.forEachKeyValue( collect );
	} );
	return std::move( collect.m_counts );
}

/// numbers by size and before texts
bool textLess( const std::string& a, const std::string& b ){
	float x, y;
	const bool numberA = string_parse_float( a.c_str(), x ) && !std::isnan( x ), numberB = string_parse_float( b.c_str(), y ) && !std::isnan( y );
	if ( numberA != numberB )
		return numberA;
	if ( numberA && x != y )
		return x < y;
	return string_compare_nocase( a.c_str(), b.c_str() ) < 0;
}

/// a text entry with a list of what is in the map; returns true if the text changed
bool entry( const char* id, const char* hint, char* buffer, std::size_t size, float width, std::size_t index, bool values ){
	static std::vector<std::pair<std::string, int>> list;
	const float button = ImGui::GetFrameHeight();
	ImGui::PushID( id );
	ImGui::SetNextItemWidth( width - button );
	bool changed = ImGui::InputTextWithHint( "##text", hint, buffer, size );
	ImGui::SameLine( 0, 0 );
	if ( ImGui::ArrowButton( "##list", ImGuiDir_Down ) ) {
		const Counts counts = suggestions( index, values );
		list.assign( counts.begin(), counts.end() );
		std::ranges::sort( list, []( const auto& a, const auto& b ){ return textLess( a.first, b.first ); } );
		ImGui::OpenPopup( "##suggestions" );
	}
	ImGui::SetItemTooltip( values ? "The values in the map" : "The properties in the map" );
	const float font = ImGui::GetFontSize();
	ImGui::SetNextWindowSizeConstraints( ImVec2( font * 14, 0 ), ImVec2( font * 32, font * 22 ) );
	if ( ImGui::BeginPopup( "##suggestions" ) ) {
		if ( list.empty() )
			ImGui::TextDisabled( "None" );
		ImGuiListClipper clipper;
		clipper.Begin( int( list.size() ) );
		while ( clipper.Step() )
			for ( int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row ) {
				const auto& [text, count] = list[row];
				ImGui::PushID( row );
				if ( ImGui::Selectable( "##item", string_equal( text.c_str(), buffer ) ) ) {
					snprintf( buffer, size, "%s", text.c_str() );
					changed = true;
				}
				ImGui::SameLine( 0, 0 );
				ImGui::TextUnformatted( text.c_str() );
				ImGui::SameLine();
				ImGui::TextDisabled( "%d", count );
				ImGui::PopID();
			}
		ImGui::EndPopup();
	}
	ImGui::PopID();
	return changed;
}

bool drawConditions(){
	const ImGuiStyle& style = ImGui::GetStyle();
	const float button = ImGui::GetFrameHeight(), comparison = ImGui::GetFontSize() * 8.5f;
	const float width = std::max( ImGui::GetContentRegionAvail().x - comparison - button - style.ItemSpacing.x * 3, button * 6 );
	bool changed = false;
	std::size_t remove = g_conditions.size();
	for ( std::size_t i = 0; i < g_conditions.size(); ++i ) {
		Condition& condition = g_conditions[i];
		ImGui::PushID( int( i ) );
		changed |= entry( "key", "any property", condition.key, sizeof( condition.key ), width * .45f, i, false );
		ImGui::SameLine();
		ImGui::SetNextItemWidth( comparison );
		changed |= ImGui::Combo( "##comparison", &condition.comparison, c_comparisons );
		ImGui::SameLine();
		if ( condition.needsValue() )
			changed |= entry( "value", "value", condition.value, sizeof( condition.value ), width * .55f, i, true );
		else
			ImGui::Dummy( ImVec2( width * .55f, button ) );
		ImGui::SameLine();
		if ( ImGui::Button( "x", ImVec2( button, 0 ) ) )
			remove = i;
		ImGui::SetItemTooltip( "Remove this condition" );
		ImGui::PopID();
	}
	if ( remove != g_conditions.size() ) {
		g_conditions.erase( g_conditions.begin() + remove );
		if ( g_conditions.empty() )
			g_conditions.emplace_back();
		changed = true;
	}
	if ( ImGui::Button( "Add condition" ) )
		g_conditions.emplace_back();
	ImGui::SetItemTooltip( "An entity has to meet all conditions" );
	return changed;
}

void sortResults( const ImGuiTableSortSpecs& specs ){
	const int column = specs.SpecsCount != 0 ? specs.Specs[0].ColumnIndex : 0;
	const bool down = specs.SpecsCount != 0 && specs.Specs[0].SortDirection == ImGuiSortDirection_Descending;
	const bool best = column > 1 && g_columns[column - 2].empty();
	std::ranges::stable_sort( g_results, [=]( const Result& a, const Result& b ){
		const Result& x = down ? b : a, &y = down ? a : b;
		if ( best && x.score != y.score )
			return x.score > y.score;
		return column == 0 || column > int( x.cells.size() ) ? x.entity < y.entity : textLess( x.cells[column - 1].text, y.cells[column - 1].text );
	} );
}

void drawResults(){
	std::string id = split( g_text ).empty() ? "##results" : "##best"; // a table of its own for other columns
	for ( const std::string& key : g_columns )
		id += '\t' + key;
	if ( !ImGui::BeginTable( id.c_str(), 2 + int( g_columns.size() ), ImGuiTableFlags_Sortable | ImGuiTableFlags_Resizable | ImGuiTableFlags_RowBg
	                         | ImGuiTableFlags_BordersOuter | ImGuiTableFlags_BordersInnerV | ImGuiTableFlags_ScrollY | ImGuiTableFlags_NoSavedSettings ) )
		return;
	ImGui::TableSetupScrollFreeze( 0, 1 );
	const bool best = !split( g_text ).empty(); // the best matches first
	ImGui::TableSetupColumn( "Entity", ImGuiTableColumnFlags_WidthFixed | ( best ? 0 : ImGuiTableColumnFlags_DefaultSort ), ImGui::GetFontSize() * 4.5f );
	ImGui::TableSetupColumn( "classname", ImGuiTableColumnFlags_WidthStretch );
	for ( std::size_t i = 0; i < g_columns.size(); ++i )
		ImGui::TableSetupColumn( g_columns[i].empty() ? "found##any" : g_columns[i].c_str(), ImGuiTableColumnFlags_WidthStretch | ( best && g_columns[i].empty() ? ImGuiTableColumnFlags_DefaultSort : 0 ),
		                         g_columns[i].empty() ? 2.f : 1.f, ImGuiID( i ) );
	ImGui::TableHeadersRow();
	if ( ImGuiTableSortSpecs* specs = ImGui::TableGetSortSpecs(); specs != nullptr && ( specs->SpecsDirty || g_unsorted ) ) {
		sortResults( *specs );
		specs->SpecsDirty = g_unsorted = false;
	}
	ImGuiListClipper clipper;
	clipper.Begin( int( g_results.size() ) );
	while ( clipper.Step() )
		for ( int row = clipper.DisplayStart; row < clipper.DisplayEnd; ++row ) {
			const Result& result = g_results[row];
			ImGui::TableNextRow();
			ImGui::TableNextColumn();
			ImGui::PushID( result.entity );
			if ( result.hidden )
				ImGui::PushStyleColor( ImGuiCol_Text, ImGui::GetStyleColorVec4( ImGuiCol_TextDisabled ) );
			if ( ImGui::Selectable( std::to_string( result.entity ).c_str(), g_clicked.contains( result.node ), ImGuiSelectableFlags_SpanAllColumns ) ) {
				std::set<const scene::Node*> nodes;
				const bool add = ImGui::GetIO().KeyCtrl;
				if ( add )
					nodes = g_clicked;
				if ( !nodes.erase( result.node ) )
					nodes.insert( result.node );
				UI_postCall( [nodes, add](){ select( nodes, !add ); } );
			}
			if ( result.hidden )
				ImGui::SetItemTooltip( "Hidden in the views" );
			for ( const Cell& cell : result.cells ) {
				ImGui::TableNextColumn();
				if ( cell.isDefault && !cell.text.empty() ) {
					ImGui::TextDisabled( "%s (default)", cell.text.c_str() );
				}
				else {
					const bool cut = ImGui::CalcTextSize( cell.text.c_str() ).x > ImGui::GetContentRegionAvail().x;
					ImGui::TextUnformatted( cell.text.c_str() );
					if ( cut && ImGui::IsItemHovered() ) {
						ImGui::BeginTooltip();
						ImGui::PushTextWrapPos( ImGui::GetFontSize() * 35 );
						ImGui::TextUnformatted( cell.text.c_str() );
						ImGui::PopTextWrapPos();
						ImGui::EndTooltip();
					}
				}
			}
			if ( result.hidden )
				ImGui::PopStyleColor();
			ImGui::PopID();
		}
	ImGui::EndTable();
}

void toggleShown(){
	g_shown = !g_shown;
	if ( g_shown ) {
		g_focusText = true;
		mapChanged();
	}
	UI_requestFrame();
}
} // namespace

void Search_construct(){
	// the usual start
	g_conditions.resize( 1 );
	snprintf( g_conditions[0].key, sizeof( g_conditions[0].key ), "classname" );
	GlobalCommands_insert( "SearchEntities", makeCallbackF( toggleShown ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiSearchShown", BoolImportStringCaller( g_shown ), BoolExportStringCaller( g_shown ) );
}

void Search_create(){
	typedef ReferenceCaller<bool, void(), markChanged> ChangedCaller;
	AddSceneChangeCallback( ChangedCaller( g_dirty ) );
	Map_addValidCallback( g_map, ChangedCaller( g_dirty ) );
}

void Search_keyValueChanged(){
	mapChanged();
}

void Search_draw(){
	if ( !g_shown )
		return;
	const float font = ImGui::GetFontSize();
	ImGui::SetNextWindowSize( ImVec2( font * 36, font * 28 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Search", &g_shown ) ) {
		if ( std::exchange( g_focusText, false ) )
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth( -FLT_MIN );
		bool changed = ImGui::InputTextWithHint( "##anything", "Anything you remember: part of a name, a value, a number", g_text, sizeof( g_text ), ImGuiInputTextFlags_EscapeClearsAll );
		if ( !ImGui::IsItemActive() ) // not over the results while typing
			ImGui::SetItemTooltip( "Looks in all properties, also for what is only similar:\ntyping mistakes, and numbers up to 10%% away.\nShows the entities with most of the words. The best matches come first." );
		changed |= drawConditions();
		if ( changed )
			search();
		ImGui::SameLine();
		const std::size_t shown = std::ranges::count( g_results, false, &Result::hidden );
		ImGui::BeginDisabled( shown == 0 );
		if ( ImGui::Button( "Select all" ) )
			UI_postCall( selectAll );
		ImGui::EndDisabled();
		ImGui::SameLine();
		ImGui::AlignTextToFramePadding();
		if ( !searching() )
			ImGui::TextDisabled( "Type above, or choose a property and a value" );
		else if ( shown != g_results.size() )
			ImGui::Text( "%d found, %d of them hidden", int( g_results.size() ), int( g_results.size() - shown ) );
		else
			ImGui::Text( "%d found", int( g_results.size() ) );
		if ( !g_results.empty() && g_parts < g_allParts )
			ImGui::TextDisabled( "None has all the words. These have %d of %d:", int( g_parts ), int( g_allParts ) );
		drawResults();
	}
	ImGui::End();
}
