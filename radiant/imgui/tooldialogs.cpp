/*
   The small tool dialogs of the ImGui editor (Qt: findtexturedialog.cpp, qtdialogs.cpp): Find / Replace
   textures, the CSG tool, arbitrary rotation and scale (windows that stay open: Apply keeps them, OK
   closes them), and
   the modal Find Entity/Brush, Map Info and light intensity dialogs.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "completion.h"

#include "findtexturedialog.h"
#include "csg.h"
#include "mainframe.h"
#include "preferences.h"
#include "os/path.h"
#include "grid.h"
#include "commands.h"
#include "map.h"
#include "qe3.h"
#include "scenelib.h"
#include "select.h"
#include "uidialogs.h"
#include "os/path.h"
#include "stream/stringstream.h"
#include "math/vector.h"

#include "imgui.h"
#include "imgui_internal.h" // RenderCheckMark

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <vector>

namespace
{

/// OK and Cancel buttons; Return accepts and Escape cancels while no entry is edited. eIDOK, eIDCANCEL or 0.
int okCancel( const char* ok = "OK", const char* cancel = "Cancel" ){
	ImGui::Spacing();
	const float width = ImGui::GetFontSize() * 5;
	int result = 0;
	if ( ImGui::Button( ok, ImVec2( width, 0 ) ) )
		result = eIDOK;
	ImGui::SameLine();
	if ( ImGui::Button( cancel, ImVec2( width, 0 ) ) )
		result = eIDCANCEL;
	if ( !ImGui::IsAnyItemActive() ) {
		if ( ImGui::IsKeyPressed( ImGuiKey_Enter ) || ImGui::IsKeyPressed( ImGuiKey_KeypadEnter ) )
			result = eIDOK;
		else if ( ImGui::IsKeyPressed( ImGuiKey_Escape ) )
			result = eIDCANCEL;
	}
	return result;
}

// ---- find / replace textures ---------------------------------------------------------------------------

bool g_findShown = false;
bool g_findFocus = false;
char g_find[256];
char g_replace[256];
bool g_selectedOnly = false;
bool g_findActive = true; ///< the find entry had the focus last: a texture clicked in the browser goes there

void findShow(){
	g_findShown = true;
	g_findFocus = true;
	UI_requestFrame();
}

void drawFindReplace(){
	if ( !g_findShown )
		return;
	if ( std::exchange( g_findFocus, false ) )
		ImGui::SetNextWindowFocus();
	ImGui::SetNextWindowSize( ImVec2( 420, 0 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Find / Replace Texture(s)", &g_findShown, ImGuiWindowFlags_NoDocking ) ) {
		const float label = ImGui::CalcTextSize( "Replace:" ).x + ImGui::GetStyle().ItemSpacing.x;
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "Find:" );
		ImGui::SameLine( label + ImGui::GetStyle().WindowPadding.x );
		ImGui::SetNextItemWidth( -FLT_MIN );
		InputTextCompleted( "##find", g_find, sizeof( g_find ), NameList::textures );
		if ( ImGui::IsItemActivated() )
			g_findActive = true;
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "Replace:" );
		ImGui::SameLine( label + ImGui::GetStyle().WindowPadding.x );
		ImGui::SetNextItemWidth( -FLT_MIN );
		InputTextCompleted( "##replace", g_replace, sizeof( g_replace ), NameList::textures, 0, nullptr, "Empty = search mode" );
		if ( ImGui::IsItemActivated() )
			g_findActive = false;
		ImGui::Checkbox( "Within selected brushes only", &g_selectedOnly );
		if ( ImGui::Button( "Apply" ) ) {
			UI_postCall( [find = CopiedString( g_find ), replace = CopiedString( g_replace ), selected = g_selectedOnly](){
				FindReplaceTextures( StringStream<64>( "textures/", find.c_str() ),
				                     StringStream<64>( "textures/", PathCleaned( replace.c_str() ) ), selected );
			} );
		}
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "A texture clicked in the texture browser goes to the last entry clicked" );
		ImGui::SameLine();
		if ( ImGui::Button( "Close" ) )
			g_findShown = false;
	}
	ImGui::End();
}

// ---- arbitrary rotation and scale ----------------------------------------------------------------------

struct TransformWindow
{
	const char* title;
	float values[3];
	float reset;       ///< the values when the window closes
	float min, max;
	bool shown = false;
	bool focus = false;
	void (*apply)( const float* );

	void show(){
		shown = true;
		focus = true;
		UI_requestFrame();
	}
	void close(){
		shown = false;
		std::fill( values, values + 3, reset );
	}
	void draw(){
		if ( !shown )
			return;
		if ( std::exchange( focus, false ) )
			ImGui::SetNextWindowFocus();
		bool open = true;
		if ( ImGui::Begin( title, &open, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking ) ) {
			static const char* const axes[] = { "X", "Y", "Z" };
			ImGui::BeginGroup();
			for ( int i = 0; i < 3; ++i ) {
				ImGui::PushID( i );
				ImGui::AlignTextToFramePadding();
				ImGui::Text( "  %s  ", axes[i] );
				ImGui::SameLine();
				ImGui::SetNextItemWidth( ImGui::GetFontSize() * 10 );
				if ( ImGui::InputFloat( "##value", &values[i], 1, 10, "%.6g" ) )
					values[i] = std::clamp( values[i], min, max );
				ImGui::PopID();
			}
			ImGui::EndGroup();
			ImGui::SameLine();
			ImGui::BeginGroup();
			const float width = ImGui::GetFontSize() * 5;
			const bool ok = ImGui::Button( "OK", ImVec2( width, 0 ) );
			const bool cancel = ImGui::Button( "Cancel", ImVec2( width, 0 ) );
			const bool applyNow = ImGui::Button( "Apply", ImVec2( width, 0 ) );
			ImGui::EndGroup();
			const bool focused = ImGui::IsWindowFocused( ImGuiFocusedFlags_RootAndChildWindows );
			const bool enter = focused && !ImGui::IsAnyItemActive() && ( ImGui::IsKeyPressed( ImGuiKey_Enter ) || ImGui::IsKeyPressed( ImGuiKey_KeypadEnter ) );
			const bool escape = focused && !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed( ImGuiKey_Escape );
			if ( focused ) { // Return and Escape are this window's
				Shortcuts_reserveKey( ImGuiKey_Enter );
				Shortcuts_reserveKey( ImGuiKey_Escape );
			}
			if ( ok || applyNow || enter ) {
				const std::array<float, 3> v{ values[0], values[1], values[2] };
				UI_postCall( [this, v](){ apply( v.data() ); } );
			}
			if ( ok || enter )
				shown = false; // the values stay, as in Qt
			if ( cancel || escape )
				close();
		}
		ImGui::End();
		if ( !open )
			close();
	}
};

TransformWindow g_rotate{ "Arbitrary rotation", { 0, 0, 0 }, 0, -360, 360, false, false,
	[]( const float* v ){ Select_RotateEulerXYZ( Vector3( v[0], v[1], v[2] ) ); } };
TransformWindow g_scale{ "Arbitrary scale", { 1, 1, 1 }, 1, -32768, 32768, false, false,
	[]( const float* v ){ Select_ScaleUndoable( v[0], v[1], v[2] ); } };

bool g_dontDoLightIntensityDlg = false;

// ---- CSG tool ------------------------------------------------------------------------------------------

bool g_csgShown = false;
bool g_csgFocus = false;
CSGToolSettings g_csg;

void drawCsgTool(){
	if ( !g_csgShown )
		return;
	if ( std::exchange( g_csgFocus, false ) )
		ImGui::SetNextWindowFocus();
	if ( ImGui::Begin( "CSG Tool", &g_csgShown, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoDocking ) ) {
		if ( ImGui::Button( "Grid->" ) )
			g_csg.offset = GetGridSize();
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Thickness of the grid size" );
		ImGui::SameLine();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
		if ( ImGui::InputFloat( "##thickness", &g_csg.offset, GetGridSize(), GetGridSize() * 4, "%.3g" ) )
			g_csg.offset = std::clamp( g_csg.offset, 0.f, 9999.f );
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Thickness" );

		struct { const char* label; const char* tip; CSGToolSettings::Exclude value; } const excludes[] = {
			{ "-faces", "Exclude selected faces", CSGToolSettings::Exclude::selectedFaces },
			{ "+faces", "Only process selected faces", CSGToolSettings::Exclude::unselectedFaces },
			{ "-proj", "Exclude faces, most orthogonal to active projection", CSGToolSettings::Exclude::projection },
			{ "-cam", "Exclude faces, most orthogonal to camera view", CSGToolSettings::Exclude::camera },
		};
		for ( const auto& e : excludes ) {
			ImGui::SameLine();
			if ( ImGui::RadioButton( e.label, g_csg.exclude == e.value ) )
				g_csg.exclude = e.value;
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "%s", e.tip );
		}
		const float icon = std::round( ImGui::GetFontSize() * 1.5f );
		ImGui::SameLine();
		if ( UI_iconButton( "##caulk", "csgtool_caulk", icon, g_csg.caulk, "Caulk" ) )
			g_csg.caulk = !g_csg.caulk;
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Caulk some faces" );
		ImGui::SameLine();
		if ( UI_iconButton( "##removeinner", "csgtool_removeinner", icon, g_csg.removeInner, "Remove inner" ) )
			g_csg.removeInner = !g_csg.removeInner;
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
			ImGui::SetTooltip( "Remove inner brush" );

		ImGui::Separator();
		struct { const char* label; const char* icon; const char* tip; void ( *run )( const CSGToolSettings& ); } const actions[] = {
			{ "Shrink", "csgtool_shrink", "Shrink brush", CSGTool_shrink },
			{ "Expand", "csgtool_expand", "Expand brush", CSGTool_expand },
			{ "Diagonal", "csgtool_diagonal", "Hollow::diagonal joints", []( const CSGToolSettings& s ){ CSGTool_hollow( eDiag, "brushHollow::Diag", s ); } },
			{ "Wrap", "csgtool_wrap", "Hollow::wrap", []( const CSGToolSettings& s ){ CSGTool_hollow( eWrap, "brushHollow::Wrap", s ); } },
			{ "Extrude", "csgtool_extrude", "Hollow::extrude faces", []( const CSGToolSettings& s ){ CSGTool_hollow( eExtrude, "brushHollow::Extrude", s ); } },
			{ "Pull", "csgtool_pull", "Hollow::pull faces", []( const CSGToolSettings& s ){ CSGTool_hollow( ePull, "brushHollow::Pull", s ); } },
		};
		for ( int i = 0; i < int( std::size( actions ) ); ++i ) {
			if ( i == 2 )
				ImGui::SameLine( 0, ImGui::GetFontSize() * 2 ); // the hollows apart, as in Qt
			else if ( i != 0 )
				ImGui::SameLine();
			if ( UI_iconButton( actions[i].icon, actions[i].icon, icon, false, actions[i].label ) )
				UI_postCall( [run = actions[i].run, settings = g_csg](){ run( settings ); } );
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "%s", actions[i].tip );
		}
	}
	ImGui::End();
}

} // namespace

void CSG_Tool(){
	g_csgShown = true;
	g_csgFocus = true;
	UI_requestFrame();
}

// ---- the core's hooks ----------------------------------------------------------------------------------

void FindTextureDialog_Construct(){
	GlobalCommands_insert( "FindReplaceTextures", makeCallbackF( findShow ) );
}
void FindTextureDialog_Destroy(){
}
bool FindTextureDialog_isOpen(){
	return g_findShown;
}
void FindTextureDialog_selectTexture( const char* name ){
	if ( !g_findShown || !string_equal_prefix( name, "textures/" ) )
		return;
	char* target = g_findActive ? g_find : g_replace;
	strncpy( target, name + strlen( "textures/" ), sizeof( g_find ) - 1 );
	UI_requestFrame();
}

void DoRotateDlg(){
	g_rotate.show();
}
void DoScaleDlg(){
	g_scale.show();
}

void DoFind(){
	int entity, brush;
	GetSelectionIndex( &entity, &brush );
	const int ret = UI_dialog( "Find Entity/Brush", 280, 140, [&entity, &brush](){
		const auto row = []( const char* label, int& value, bool focus ){
			ImGui::AlignTextToFramePadding();
			ImGui::TextUnformatted( label );
			ImGui::SameLine( ImGui::GetFontSize() * 7 );
			if ( focus && ImGui::IsWindowAppearing() )
				ImGui::SetKeyboardFocusHere();
			ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
			ImGui::PushID( label );
			ImGui::InputInt( "##value", &value, 0 );
			ImGui::PopID();
			value = std::clamp( value, 0, 999999 );
		};
		row( "Entity number", entity, true );
		row( "Brush number", brush, false );
		return okCancel( "Find", "Close" );
	}, eIDCANCEL );
	if ( ret == eIDOK )
		SelectBrush( entity, brush );
}

void DoMapInfo(){
	EntityBreakdown entitymap;
	Scene_EntityBreakdown( entitymap );
	std::vector<std::pair<CopiedString, std::size_t>> entities( entitymap.begin(), entitymap.end() );
	int entsIngame = 0, groupents = 0, groupentsIngame = 0;
	Scene_CountStuff( entsIngame, groupents, groupentsIngame );
	const int counts[] = { int( g_brushCount.get() ), int( g_patchCount.get() ), int( g_entityCount.get() ),
	                       entsIngame, groupents, groupentsIngame };

	UI_dialog( "Map Info", 420, 480, [&](){
		static const char* const labels[] = { "Total Brushes:", "Total Patches:", "Total Entities:",
		                                      "Ingame Entities:", "Group Entities:", "Ingame Group Entities:" };
		if ( ImGui::BeginTable( "##counts", 4 ) ) {
			for ( int row = 0; row < 3; ++row ) {
				for ( int column = 0; column < 2; ++column ) {
					const int i = column * 3 + row;
					ImGui::TableNextColumn();
					ImGui::TextUnformatted( labels[i] );
					ImGui::TableNextColumn();
					ImGui::Text( "%d", counts[i] );
				}
			}
			ImGui::EndTable();
		}
		ImGui::SeparatorText( "Entity breakdown" );
		if ( ImGui::BeginTable( "##entities", 2, ImGuiTableFlags_Sortable | ImGuiTableFlags_RowBg | ImGuiTableFlags_ScrollY | ImGuiTableFlags_BordersOuter,
		                        ImVec2( 0, -ImGui::GetFrameHeightWithSpacing() ) ) ) {
			ImGui::TableSetupScrollFreeze( 0, 1 );
			ImGui::TableSetupColumn( "Entity", ImGuiTableColumnFlags_DefaultSort | ImGuiTableColumnFlags_WidthStretch );
			ImGui::TableSetupColumn( "Count", ImGuiTableColumnFlags_WidthFixed );
			ImGui::TableHeadersRow();
			if ( ImGuiTableSortSpecs* sort = ImGui::TableGetSortSpecs(); sort != nullptr && sort->SpecsDirty && sort->SpecsCount > 0 ) {
				const ImGuiTableColumnSortSpecs spec = sort->Specs[0];
				std::ranges::sort( entities, [spec]( const auto& a, const auto& b ){
					const bool less = spec.ColumnIndex == 0 ? string_less( a.first.c_str(), b.first.c_str() ) : a.second < b.second;
					const bool greater = spec.ColumnIndex == 0 ? string_less( b.first.c_str(), a.first.c_str() ) : b.second < a.second;
					return spec.SortDirection == ImGuiSortDirection_Ascending ? less : greater;
				} );
				sort->SpecsDirty = false;
			}
			for ( const auto& [name, count] : entities ) {
				ImGui::TableNextColumn();
				ImGui::TextUnformatted( name.c_str() );
				ImGui::TableNextColumn();
				ImGui::Text( "%zu", count );
			}
			ImGui::EndTable();
		}
		const bool close = ImGui::Button( "Close", ImVec2( ImGui::GetFontSize() * 5, 0 ) )
		                || ( !ImGui::IsAnyItemActive() && ( ImGui::IsKeyPressed( ImGuiKey_Escape ) || ImGui::IsKeyPressed( ImGuiKey_Enter ) ) );
		return close ? int( eIDOK ) : 0;
	}, eIDOK );
}

bool DoLightIntensityDlg( int *intensity ){
	if ( g_dontDoLightIntensityDlg )
		return true;
	int value = *intensity;
	const int ret = UI_dialog( "Set Light intensity", 320, 170, [&value](){
		ImGui::TextUnformatted( "Tip: ESC for default, ENTER to validate" );
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "Intensity:" );
		ImGui::SameLine();
		if ( ImGui::IsWindowAppearing() )
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 8 );
		ImGui::InputInt( "##intensity", &value );
		value = std::clamp( value, -99999, 99999 );
		ImGui::Checkbox( "Don't show this dialog until restart", &g_dontDoLightIntensityDlg );
		return okCancel();
	}, eIDCANCEL );
	if ( ret != eIDOK )
		return false;
	*intensity = value;
	return true;
}

void ToolDialogs_draw(){
	drawFindReplace();
	drawCsgTool();
	g_rotate.draw();
	g_scale.draw();
}

// ---- OpenGL font ---------------------------------------------------------------------------------------

// font is a font file path (empty or "Myriad Pro": the bundled font)
bool OpenGLFont_dialog( const char* font, const int size, CopiedString &newfont, int &newsize ){
	const char* file = ui_fileDialog( true, "OpenGL Font File", path_is_absolute( font ) ? font : nullptr, "Fonts (*.ttf *.otf *.ttc)" );
	if ( file == nullptr )
		return false;
	const CopiedString chosen( file );
	int points = size;
	const int ret = UI_dialog( "OpenGL Font Size", 280, 110, [&points](){
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( "Size (points):" );
		ImGui::SameLine();
		if ( ImGui::IsWindowAppearing() )
			ImGui::SetKeyboardFocusHere();
		ImGui::SetNextItemWidth( ImGui::GetFontSize() * 7 );
		ImGui::InputInt( "##size", &points );
		points = std::clamp( points, 4, 72 );
		return okCancel();
	}, eIDCANCEL );
	if ( ret != eIDOK )
		return false;
	newfont = chosen;
	newsize = points;
	return true;
}

// ---- install the developer files -----------------------------------------------------------------------

namespace
{
/// a question with the buttons \p labels: the index of the one clicked; Escape gives \p cancel
int ask( const char* title, const std::string& text, std::initializer_list<const char*> labels, int cancel ){
	return UI_dialog( title, 520, 0, [&](){
		ImGui::TextWrapped( "%s", text.c_str() );
		ImGui::Spacing();
		int result = -1;
		int i = 0;
		for ( const char* label : labels ) {
			if ( i != 0 )
				ImGui::SameLine();
			if ( ImGui::Button( label ) )
				result = i;
			++i;
		}
		if ( result < 0 && !ImGui::IsAnyItemActive() && ImGui::IsKeyPressed( ImGuiKey_Escape ) )
			result = cancel;
		return result < 0 ? 0 : result + 1;
	}, cancel + 1 ) - 1;
}
}

void DoInstallDevFilesDlg( const char *enginePath ){
	namespace fs = std::filesystem;
	std::vector<fs::path> files; // relative source paths
	const auto sourceBase = fs::path( g_pGameDescription->mGameToolsPath.c_str() ) / "install/";
	const auto targetBase = fs::path( enginePath ) / basegame_get();
	std::string description;
	{
		std::error_code err;
		fs::recursive_directory_iterator dirIter( sourceBase, err );
		if ( err ) {
			globalErrorStream() << err.message().c_str() << ' ' << sourceBase.string().c_str() << '\n';
			return;
		}
		for ( const auto& dirEntry : dirIter ) {
			if ( err ) {
				globalErrorStream() << err.message().c_str() << '\n';
				break;
			}
			if ( dirEntry.is_regular_file( err ) && !err ) {
				if ( dirIter.depth() == 0 && dirEntry.path().filename() == ".description" ) {
					std::ifstream f( dirEntry.path() );
					std::stringstream contents;
					contents << f.rdbuf();
					description = contents.str();
				}
				else {
					files.push_back( fs::relative( dirEntry.path(), sourceBase, err ) );
				}
			}
		}
	}
	if ( files.empty() )
		return;

	// OK copies with the dialog open, as Qt: the copied files get a check mark, the questions and the result
	// show over the list (the copy is a posted call, run in the dialog's loop); then the dialog closes
	std::vector<bool> copiedFiles( files.size(), false );
	int scrollTo = -1;
	enum class Copy { no, running, done } copy = Copy::no;
	const auto copyFiles = [&](){
		enum { Yes, YesToAll, No, NoToAll, Abort };
		int overwrite = Yes;
		std::size_t copied = 0;
		for ( std::size_t i = 0; i < files.size(); ++i ) {
			const auto source = sourceBase / files[i];
			const auto destination = targetBase / files[i];
			std::error_code err;
			if ( ( fs::exists( destination, err ) || err ) && overwrite != YesToAll ) {
				if ( overwrite == NoToAll )
					continue;
				scrollTo = int( i );
				overwrite = ask( "File exists", "File \"" + destination.string() + "\" exists.\nOverwrite it?",
				                 { "Yes", "Yes to All", "No", "No to All", "Abort" }, Abort );
				if ( overwrite == Abort )
					break;
				if ( overwrite == No || overwrite == NoToAll )
					continue;
			}
			const auto copyFile = [&](){
				if ( fs::exists( destination, err ) ) {
					if ( !fs::remove( destination, err ) )
						return false;
				}
				else if ( err ) {
					return false;
				}
				fs::create_directories( destination.parent_path(), err );
				if ( err )
					return false;
				return fs::copy_file( source, destination, fs::copy_options::none, err );
			};
			bool abort = false, ignore = false;
			while ( !copyFile() ) {
				scrollTo = int( i );
				const int answer = ask( "Fail", "Failed to write \"" + destination.string() + "\"\n" + err.message(),
				                        { "Retry", "Ignore", "Abort" }, 2 );
				if ( answer == 1 ) { ignore = true; break; }
				if ( answer == 2 ) { abort = true; break; }
			}
			if ( abort )
				break;
			if ( ignore )
				continue;
			copiedFiles[i] = true;
			scrollTo = int( i );
			++copied;
		}

		if ( copied == files.size() )
			ui_messageBox( "All files have been copied.", "Great Success!" );
		else if ( copied != 0 )
			ui_messageBox( StringStream<64>( copied, '/', files.size(), " files have been copied." ), "Moderate Success!" );
		else
			ui_messageBox( "No files have been copied.", "Boo!" );
		copy = Copy::done;
	};

	const std::string target = targetBase.string();
	UI_dialog( "Install Map Developer's Files", 640, 520, [&](){
		ImGui::TextWrapped( "Would you like to install the following files recommended for fluent map development to %s?", target.c_str() );
		const float descriptionHeight = description.empty() ? 0 : ImGui::GetContentRegionAvail().y * 0.4f;
		ImGui::BeginChild( "##files", ImVec2( 0, -descriptionHeight - ImGui::GetFrameHeightWithSpacing() * 2 ), ImGuiChildFlags_Borders );
		const float markWidth = ImGui::GetFontSize() + ImGui::GetStyle().ItemInnerSpacing.x;
		for ( std::size_t i = 0; i < files.size(); ++i ) {
			const ImVec2 pos = ImGui::GetCursorScreenPos();
			if ( copiedFiles[i] ) // Qt's check mark
				ImGui::RenderCheckMark( ImGui::GetWindowDrawList(), ImVec2( pos.x, pos.y + ImGui::GetFontSize() * 0.1f ),
				                        ImGui::GetColorU32( ImGuiCol_CheckMark ), ImGui::GetFontSize() * 0.8f );
			ImGui::SetCursorScreenPos( ImVec2( pos.x + ( copy == Copy::no ? 0 : markWidth ), pos.y ) );
			ImGui::TextUnformatted( files[i].string().c_str() );
			if ( int( i ) == scrollTo ) {
				ImGui::SetScrollHereY();
				scrollTo = -1;
			}
		}
		ImGui::EndChild();
		if ( !description.empty() ) {
			ImGui::TextUnformatted( ".description" );
			ImGui::InputTextMultiline( "##description", description.data(), description.size() + 1,
			                           ImVec2( -FLT_MIN, descriptionHeight - ImGui::GetTextLineHeightWithSpacing() ), ImGuiInputTextFlags_ReadOnly );
		}
		if ( copy == Copy::done )
			return int( eIDOK );
		ImGui::BeginDisabled( copy == Copy::running );
		const int result = okCancel();
		ImGui::EndDisabled();
		if ( copy == Copy::no && result == eIDOK ) {
			copy = Copy::running;
			UI_postCall( copyFiles );
			return 0;
		}
		return copy == Copy::running ? 0 : result;
	}, eIDCANCEL );
}
