/*
   Surface inspector window of the ImGui editor (Qt: surfacedialog.cpp): texture, shift, stretch and
   rotation of the selected faces or patches with their step increments, the fit, projection and patch
   buttons, and the surface and content flags of games that have them. The operations are the core's
   (surfaceinspector.cpp).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "completion.h"

#include "surfacedialog.h"
#include "brush.h"
#include "brush_primit.h"
#include "brushmanip.h"
#include "grid.h"
#include "iundo.h"
#include "patchmanip.h"
#include "preferences.h"
#include "select.h"
#include "shaderlib.h"
#include "os/path.h"
#include "stream/stringstream.h"
#include "signal/signal.h"

#include "imgui.h"
#include "imgui_internal.h" // GetActiveID

#include <array>
#include <map>

namespace
{

bool g_shown = false;
bool g_focusRequested = false;
bool g_dirty = true;

char g_texture[256];
/// shift, stretch and rotation as shown: horizontal shift, vertical shift, horizontal stretch, vertical
/// stretch, rotation
float g_values[5];
float g_fitHorizontal = 1, g_fitVertical = 1;
ContentsFlagsValue g_flags;
PatchFixedSubdivisions g_subdivisions; ///< of the selected patches (Doom 3)

float& increment( int component ){
	switch ( component )
	{
	case 0: return g_si_globals.shift[0];
	case 1: return g_si_globals.shift[1];
	case 2: return g_si_globals.scale[0];
	case 3: return g_si_globals.scale[1];
	default: return g_si_globals.rotate;
	}
}

void update(){
	if ( !std::exchange( g_dirty, false ) )
		return;
	const char* name = SurfaceInspector_GetSelectedShader();
	strncpy( g_texture, shader_is_texture( name ) ? shader_get_textureName( name ) : "", sizeof( g_texture ) - 1 );

	texdef_t texdef;
	if ( SurfaceInspector_patchMode() )
		ShiftScaleRotate_fromPatch( texdef, SurfaceInspector_GetSelectedTexdef() );
	else
		ShiftScaleRotate_fromFace( texdef, SurfaceInspector_GetSelectedTexdef() );
	g_values[0] = texdef.shift[0];
	g_values[1] = texdef.shift[1];
	g_values[2] = texdef.scale[0];
	g_values[3] = texdef.scale[1];
	g_values[4] = texdef.rotate;

	g_flags = SurfaceInspector_GetSelectedFlags();
	Scene_PatchGetFixedSubdivisions( g_subdivisions );
}

void applyShader( const CopiedString& texture ){
	const auto name = StringStream<64>( GlobalTexturePrefix_get(), PathCleaned( texture.c_str() ) );
	if ( !texdef_name_valid( name ) ) { // names with spaces, for one
		globalErrorStream() << "invalid texture name " << SingleQuoted( name ) << '\n';
		SurfaceInspector_queueDraw();
		return;
	}
	UndoableCommand undo( "textureNameSetSelected" );
	Select_SetShader( name );
}

/// sets one of shift, stretch and rotation of the selection, as the Qt inspector
void applyValue( int component, float value ){
	static const char* const names[] = { "-hShift ", "-vShift ", "-hScale ", "-vScale ", "-rotation " };
	if ( component == 4 )
		value = float_to_integer( value * 100.f ) / 100.f;
	UndoableCommand undo( StringStream<64>( "textureProjectionSetSelected ", names[component], value ) );
	const float* p[5] = {};
	p[component] = &value;
	Select_SetTexdef( p[0], p[1], p[2], p[3], p[4] );
	Patch_SetTexdef( p[0], p[1], p[2], p[3], p[4] );
}

void applyFlags( const ContentsFlagsValue& flags ){
	UndoableCommand undo( "flagsSetSelected" );
	Select_SetFlags( ContentsFlagsValue( flags.m_surfaceFlags, flags.m_contentFlags, flags.m_value, true ) );
}

struct StepData
{
	float step;
	bool stepped = false;
};

/// Up / Down add or take one step, Page Up / Page Down ten, as Qt's spin boxes (keys without modifiers)
int stepCallback( ImGuiInputTextCallbackData* data ){
	auto* step = static_cast<StepData*>( data->UserData );
	if ( ImGui::GetIO().KeyMods != ImGuiMod_None )
		return 0;
	int steps = 0;
	if ( data->EventFlag == ImGuiInputTextFlags_CallbackHistory )
		steps = data->EventKey == ImGuiKey_UpArrow ? 1 : -1;
	else if ( ImGui::IsKeyPressed( ImGuiKey_PageUp ) )
		steps = 10;
	else if ( ImGui::IsKeyPressed( ImGuiKey_PageDown ) )
		steps = -10;
	if ( steps != 0 ) {
		char text[32];
		snprintf( text, sizeof( text ), "%g", atof( data->Buf ) + steps * step->step );
		data->DeleteChars( 0, data->BufTextLen );
		data->InsertChars( 0, text );
		data->SelectAll();
		step->stepped = true;
	}
	return 0;
}

/// A number entry: the edit is returned when the entry is left (Return, Tab, a click elsewhere) and
/// differs; Escape cancels it. With a \p step, a step by the keys is returned at once.
bool numberEntry( const char* id, float value, float& edited, float width, float step = 0 ){
	static std::map<ImGuiID, std::array<char, 32>> s_buffers;
	const ImGuiID itemId = ImGui::GetID( id );
	auto& buffer = s_buffers[itemId];
	if ( ImGui::GetActiveID() != itemId )
		snprintf( buffer.data(), buffer.size(), "%g", value );
	ImGui::SetNextItemWidth( width );
	StepData data{ step };
	ImGuiInputTextFlags flags = ImGuiInputTextFlags_CharsScientific | ImGuiInputTextFlags_AutoSelectAll;
	if ( step != 0 )
		flags |= ImGuiInputTextFlags_CallbackHistory | ImGuiInputTextFlags_CallbackAlways;
	ImGui::InputText( id, buffer.data(), buffer.size(), flags, step != 0 ? stepCallback : nullptr, &data );
	if ( data.stepped || ( ImGui::IsItemDeactivated() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) ) ) {
		edited = atof( buffer.data() );
		return edited != value;
	}
	return false;
}

void drawTexture(){
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Texture" );
	ImGui::SameLine();
	static char s_buffer[256];
	const ImGuiID id = ImGui::GetID( "##texture" );
	if ( ImGui::GetActiveID() != id )
		strncpy( s_buffer, g_texture, sizeof( s_buffer ) - 1 );
	ImGui::SetNextItemWidth( -FLT_MIN );
	InputTextCompleted( "##texture", s_buffer, sizeof( s_buffer ), NameList::textures );
	if ( ImGui::IsItemDeactivated() && !ImGui::IsKeyPressed( ImGuiKey_Escape ) && !string_equal( s_buffer, g_texture ) )
		UI_postCall( [texture = CopiedString( s_buffer )](){ applyShader( texture ); } );
}

void drawValues(){
	static const char* const labels[] = { "Horizontal shift", "Vertical shift", "Horizontal stretch", "Vertical stretch", "Rotate" };
	if ( !ImGui::BeginTable( "##values", 4, ImGuiTableFlags_SizingFixedFit ) )
		return;
	ImGui::TableSetupColumn( "label" );
	ImGui::TableSetupColumn( "value", ImGuiTableColumnFlags_WidthStretch, 2 );
	ImGui::TableSetupColumn( "step label" );
	ImGui::TableSetupColumn( "step", ImGuiTableColumnFlags_WidthStretch, 1 );
	const float button = ImGui::GetFrameHeight();
	const float spacing = ImGui::GetStyle().ItemInnerSpacing.x;
	for ( int i = 0; i < 5; ++i ) {
		ImGui::PushID( i );
		ImGui::TableNextRow();
		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextUnformatted( labels[i] );
		if ( i == 2 || i == 3 ) { // invert
			ImGui::SameLine();
			if ( ImGui::SmallButton( "-##flip" ) )
				UI_postCall( i == 2 ? SurfaceInspector_InvertTextureHorizontally : SurfaceInspector_InvertTextureVertically );
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
				ImGui::SetTooltip( "Flip the texture" );
		}

		ImGui::TableNextColumn();
		float value = g_values[i];
		float edited;
		bool apply = numberEntry( "##value", value, edited, ImGui::GetContentRegionAvail().x - ( button + spacing ) * 2, increment( i ) );
		ImGui::SameLine( 0, spacing );
		if ( ImGui::Button( "-", ImVec2( button, 0 ) ) ) {
			edited = value - increment( i );
			apply = true;
		}
		ImGui::SameLine( 0, spacing );
		if ( ImGui::Button( "+", ImVec2( button, 0 ) ) ) {
			edited = value + increment( i );
			apply = true;
		}
		if ( apply ) {
			if ( i == 4 ) { // rotation wraps
				while ( edited > 360 ) edited -= 360;
				while ( edited < -360 ) edited += 360;
			}
			g_values[i] = edited;
			UI_postCall( [i, edited](){ applyValue( i, edited ); } );
		}

		ImGui::TableNextColumn();
		ImGui::AlignTextToFramePadding();
		ImGui::TextDisabled( "Step" );
		ImGui::TableNextColumn();
		if ( numberEntry( "##step", increment( i ), edited, -FLT_MIN ) )
			increment( i ) = edited;
		ImGui::PopID();
	}
	ImGui::EndTable();

	if ( ImGui::Button( "Match Grid" ) ) {
		if ( g_values[2] == 0 || g_values[3] == 0 )
			globalErrorStream() << "ERROR: unexpected scale == 0.0f\n";
		else
			DoSnapTToGrid( g_values[2], g_values[3] );
	}
	if ( ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "Shift steps that move the texture by the grid size" );
}

void projectTexture( EProjectTexture type ){
	texdef_t texdef = SurfaceInspector_getDialogTexdef();
	UI_postCall( [type, texdef](){ SurfaceInspector_ProjectTexture( type, texdef ); } );
}

/// the fixed tesselation of the selected patches
void drawTesselation(){
	PatchFixedSubdivisions& s = g_subdivisions;
	bool changed = ImGui::Checkbox( "Fixed Tesselation", &s.m_enabled );
	if ( s.m_enabled ) {
		int values[2] = { int( s.m_x ), int( s.m_y ) };
		static const char* const labels[] = { "H", "V" };
		for ( int i = 0; i < 2; ++i ) {
			ImGui::SameLine();
			ImGui::TextUnformatted( labels[i] );
			ImGui::SameLine();
			ImGui::SetNextItemWidth( ImGui::GetFontSize() * 6 );
			ImGui::PushID( i );
			if ( ImGui::InputInt( "##subdivisions", &values[i] ) ) {
				values[i] = std::clamp( values[i], 1, int( MAX_PATCH_SUBDIVISIONS ) );
				changed = true;
			}
			ImGui::PopID();
		}
		s.m_x = values[0];
		s.m_y = values[1];
	}
	if ( changed )
		UI_postCall( [s](){ Scene_PatchSetFixedSubdivisions( s ); } );
}

bool tooltipButton( const char* label, const char* tooltip, float width ){
	const bool pressed = ImGui::Button( label, ImVec2( width, 0 ) );
	if ( tooltip != nullptr && ImGui::IsItemHovered( ImGuiHoveredFlags_ForTooltip ) )
		ImGui::SetTooltip( "%s", tooltip );
	return pressed;
}

void drawTexturing(){
	ImGui::SeparatorText( "Texturing" );
	if ( !ImGui::BeginTable( "##texturing", 4 ) )
		return;
	const float w = -FLT_MIN;
	// row 1: fit width and height
	ImGui::TableNextColumn();
	ImGui::TableNextColumn();
	ImGui::TableNextColumn();
	if ( tooltipButton( "Width", "Fit texture width, scale height\nRight click: fit width, keep height", w ) )
		UI_postCall( SurfaceInspector_FaceFitWidth );
	if ( ImGui::IsItemClicked( ImGuiMouseButton_Right ) )
		UI_postCall( SurfaceInspector_FaceFitWidthOnly );
	ImGui::TableNextColumn();
	if ( tooltipButton( "Height", "Fit texture height, scale width\nRight click: fit height, keep width", w ) )
		UI_postCall( SurfaceInspector_FaceFitHeight );
	if ( ImGui::IsItemClicked( ImGuiMouseButton_Right ) )
		UI_postCall( SurfaceInspector_FaceFitHeightOnly );
	// row 2: reset, fit and the fit counts
	ImGui::TableNextColumn();
	if ( tooltipButton( "Reset", nullptr, w ) )
		UI_postCall( SurfaceInspector_ResetTexture );
	ImGui::TableNextColumn();
	if ( tooltipButton( "Fit", "Fit the texture this many times", w ) )
		UI_postCall( SurfaceInspector_FitTexture );
	ImGui::TableNextColumn();
	ImGui::SetNextItemWidth( w );
	if ( ImGui::InputFloat( "##fit horizontal", &g_fitHorizontal, 1, 1, "%g" ) )
		g_fitHorizontal = std::clamp( g_fitHorizontal, 0.f, 512.f );
	ImGui::TableNextColumn();
	ImGui::SetNextItemWidth( w );
	if ( ImGui::InputFloat( "##fit vertical", &g_fitVertical, 1, 1, "%g" ) )
		g_fitVertical = std::clamp( g_fitVertical, 0.f, 512.f );
	// row 3: projection
	ImGui::TableNextColumn();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Project:" );
	ImGui::TableNextColumn();
	if ( tooltipButton( "Axial", "Axial projection (along nearest axis)", w ) )
		projectTexture( eProjectAxial );
	ImGui::TableNextColumn();
	if ( tooltipButton( "Ortho", "Project along active ortho view", w ) )
		projectTexture( eProjectOrtho );
	ImGui::TableNextColumn();
	if ( tooltipButton( "Cam", "Project along camera view direction", w ) )
		projectTexture( eProjectCam );
	// row 4: patch
	ImGui::TableNextColumn();
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Patch:" );
	ImGui::TableNextColumn();
	if ( tooltipButton( "Natural", nullptr, w ) )
		UI_postCall( Patch_NaturalTexture );
	ImGui::EndTable();
	if ( g_pGameDescription->mGameType == "doom3" )
		drawTesselation();
}

/// 32 flags in 4 columns of 8; true if one was clicked
bool drawFlags( const char* id, int& flags, const char* ( *name )( std::size_t ), int disabledBit ){
	bool changed = false;
	if ( ImGui::BeginTable( id, 4, ImGuiTableFlags_SizingStretchSame ) ) {
		for ( int row = 0; row < 8; ++row ) {
			for ( int column = 0; column < 4; ++column ) {
				const int bit = column * 8 + row;
				ImGui::TableNextColumn();
				bool checked = flags & ( 1 << bit );
				ImGui::BeginDisabled( bit == disabledBit );
				ImGui::PushID( bit );
				if ( ImGui::Checkbox( name( bit ), &checked ) ) {
					flags = checked ? flags | ( 1 << bit ) : flags & ~( 1 << bit );
					changed = true;
				}
				ImGui::PopID();
				ImGui::EndDisabled();
			}
		}
		ImGui::EndTable();
	}
	return changed;
}

void drawFlags(){
	if ( string_empty( g_pGameDescription->getKeyValue( "si_flags" ) ) )
		return;
	bool changed = false;
	if ( ImGui::CollapsingHeader( "Surface Flags" ) )
		changed |= drawFlags( "##surface", g_flags.m_surfaceFlags, getSurfaceFlagName, -1 );
	if ( ImGui::CollapsingHeader( "Content Flags" ) ) // the detail flag is set by the Make Detail command
		changed |= drawFlags( "##content", g_flags.m_contentFlags, getContentFlagName, BRUSH_DETAIL_FLAG );
	ImGui::AlignTextToFramePadding();
	ImGui::TextUnformatted( "Value" );
	ImGui::SameLine();
	float edited;
	if ( numberEntry( "##flag value", float( g_flags.m_value ), edited, ImGui::GetFontSize() * 8 ) ) {
		g_flags.m_value = int( edited );
		changed = true;
	}
	ImGui::SameLine();
	if ( tooltipButton( "Unset", "Unset flags", 0 ) )
		UI_postCall( [](){
			UndoableCommand undo( "flagsUnSetSelected" );
			Select_SetFlags( ContentsFlagsValue( 0, 0, 0, false ) );
		} );
	if ( changed )
		UI_postCall( [flags = g_flags](){ applyFlags( flags ); } );
}

} // namespace

// ---- the core's hooks ----------------------------------------------------------------------------------

void SurfaceInspector_queueDraw(){
	g_dirty = true;
	UI_requestFrame();
}

void SurfaceInspector_toggleShown(){
	g_shown = !g_shown;
	if ( g_shown ) {
		g_focusRequested = true;
		g_dirty = true;
	}
	UI_requestFrame();
}

texdef_t SurfaceInspector_getDialogTexdef(){
	update();
	texdef_t texdef;
	texdef.shift[0] = g_values[0];
	texdef.shift[1] = g_values[1];
	texdef.scale[0] = g_values[2];
	texdef.scale[1] = g_values[3];
	texdef.rotate = g_values[4];
	return texdef;
}

void SurfaceInspector_getFit( float& horizontal, float& vertical ){
	horizontal = g_fitHorizontal;
	vertical = g_fitVertical;
}

// ---- the window ----------------------------------------------------------------------------------------

void SurfaceInspector_create(){
	AddGridChangeCallback( FreeCaller<void(), SurfaceInspector_GridChange>() );
}

void SurfaceInspector_draw(){
	if ( !g_shown )
		return;
	if ( std::exchange( g_focusRequested, false ) )
		ImGui::SetNextWindowFocus();
	ImGui::SetNextWindowSize( ImVec2( 420, 420 ), ImGuiCond_FirstUseEver );
	if ( ImGui::Begin( "Surface Inspector", &g_shown ) ) {
		update();
		drawTexture();
		drawValues();
		drawTexturing();
		drawFlags();
	}
	ImGui::End();
}
