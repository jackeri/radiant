/*
   The ImGui editor's main window: MainFrame (the views and their windows), the dock space, the status bar,
   the console and the modal message boxes the core asks for.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "ui.h"
#include "viewwindow.h"

#include "mainframe.h"
#include "camwindow.h"
#include "xywindow.h"
#include "grid.h"
#include "console.h"
#include "uidialogs.h"
#include "string/string.h"
#include "stream/stringstream.h"

#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#include "imgui.h"
#include "imgui_internal.h"

#include <string>
#include <vector>

// ---- view windows --------------------------------------------------------------------------------------

void ImGuiViewWindow::queueDraw(){
	m_redraw = true;
	UI_requestFrame();
}

void ImGuiViewWindow::setFocus(){
	m_focusRequested = true;
	UI_requestFrame();
}

void ImGuiViewWindow::activate(){
	setFocus();
}

WindowVector ImGuiViewWindow::centre() const {
	return WindowVector( m_width / 2, m_height / 2 );
}

void ImGuiViewWindow::freezePointer( std::function<void( int, int, const ViewMouseEvent& )> motionDelta, std::function<void()> focusOut ){
	m_motionDelta = std::move( motionDelta );
	m_focusOut = std::move( focusOut );
}

void ImGuiViewWindow::unfreezePointer( bool centerize ){
	m_motionDelta = nullptr;
	m_focusOut = nullptr;
}

void ImGuiViewWindow::setTitle( const char* title ){
	m_title = title;
}

static ImGuiViewWindow g_camWindow( "Camera" );
static ImGuiViewWindow g_xyWindow( "2D View" );

// ---- MainFrame -----------------------------------------------------------------------------------------

namespace
{
CopiedString g_statusText[c_status__count];
}

MainFrame::MainFrame() : m_idleRedrawStatusText( RedrawStatusTextCaller( *this ) ){
	m_nCurrentStyle = eRegular;

	register_shortcuts();

	m_pCamWnd = CamWnd_new();
	CamWnd_setWindow( *m_pCamWnd, &g_camWindow );
	GlobalCamera_setCamWnd( *m_pCamWnd );

	m_pXYWnd = new XYWnd();
	XYWnd_setWindow( *m_pXYWnd, &g_xyWindow );
	m_pXYWnd->SetViewType( XY );

	SetActiveXY( m_pXYWnd );

	AddGridChangeCallback( SetGridStatusCaller( *this ) );
	AddGridChangeCallback( FreeCaller<void(), XY_UpdateAllWindows>() );

	AutoSaveTimer_enable( true );
}

MainFrame::~MainFrame(){
	AutoSaveTimer_enable( false );

	delete std::exchange( m_pXYWnd, nullptr );
	CamWnd_delete( std::exchange( m_pCamWnd, nullptr ) );
}

void MainFrame::RedrawStatusText(){
	for ( int i = 0; i < c_status__count; ++i )
		g_statusText[i] = m_status[i];
	UI_requestFrame();
}

void Sys_SetTitle( const char* text, bool modified ){
	if ( UI_window() != nullptr )
		glfwSetWindowTitle( UI_window(), StringStream( text, modified ? " *" : "" ) );
}

// ---- console -------------------------------------------------------------------------------------------

namespace
{
struct ConsoleLine
{
	int level;
	std::string text;
};
std::vector<ConsoleLine> g_consoleLines;
bool g_consoleLineOpen = false; ///< the last line has no newline yet
bool g_consoleScrollToBottom = false;
}

void Console_write( int level, const char* buf, std::size_t length, bool newline ){
	const char* end = buf + length;
	while ( buf != end ) {
		const char* eol = std::find( buf, end, '\n' );
		if ( !g_consoleLineOpen ) {
			g_consoleLines.push_back( { level, {} } );
		}
		g_consoleLines.back().text.append( buf, eol );
		if ( level > g_consoleLines.back().level ) // warnings and errors colour the whole line
			g_consoleLines.back().level = level;
		g_consoleLineOpen = eol == end;
		buf = eol == end ? end : eol + 1;
	}
	g_consoleScrollToBottom = true;
	UI_requestFrame();
}

void Console_ToggleShow(){
	ImGui::SetWindowFocus( "Console" );
}

static void Console_draw(){
	if ( ImGui::Begin( "Console" ) ) {
		if ( ImGui::BeginPopupContextWindow() ) {
			if ( ImGui::MenuItem( "Clear" ) ) {
				g_consoleLines.clear();
				g_consoleLineOpen = false;
			}
			ImGui::EndPopup();
		}
		ImGui::BeginChild( "##lines", ImVec2( 0, 0 ), ImGuiChildFlags_None, ImGuiWindowFlags_HorizontalScrollbar );
		const bool atBottom = ImGui::GetScrollY() >= ImGui::GetScrollMaxY();
		ImGuiListClipper clipper;
		clipper.Begin( int( g_consoleLines.size() ) );
		while ( clipper.Step() ) {
			for ( int i = clipper.DisplayStart; i < clipper.DisplayEnd; ++i ) {
				const ConsoleLine& line = g_consoleLines[i];
				if ( line.level == SYS_ERR )
					ImGui::PushStyleColor( ImGuiCol_Text, ImVec4( 1.f, 0.3f, 0.3f, 1.f ) );
				else if ( line.level == SYS_WRN )
					ImGui::PushStyleColor( ImGuiCol_Text, ImVec4( 1.f, 0.6f, 0.2f, 1.f ) );
				ImGui::TextUnformatted( line.text.data(), line.text.data() + line.text.size() );
				if ( line.level == SYS_ERR || line.level == SYS_WRN )
					ImGui::PopStyleColor();
			}
		}
		if ( g_consoleScrollToBottom && atBottom )
			ImGui::SetScrollHereY( 1.f );
		g_consoleScrollToBottom = false;
		ImGui::EndChild();
	}
	ImGui::End();
}

// ---- modal message boxes -------------------------------------------------------------------------------

namespace
{
struct ModalButton
{
	const char* label;
	int value;
};
struct Modal
{
	CopiedString title;
	CopiedString text;
	std::vector<ModalButton> buttons;
	int cancelValue; ///< the answer when the window is closed or Escape is pressed
	int result = 0;
};
Modal* g_modal = nullptr;

int runModal( Modal& modal ){
	g_modal = &modal;
	const bool ran = UI_runModal( [&modal](){ return modal.result != 0; } );
	g_modal = nullptr;
	if ( !ran ) {
		globalWarningStream() << "No window for the dialog \"" << modal.title << "\": " << modal.text << '\n';
		return modal.cancelValue;
	}
	return modal.result;
}

void Modal_draw(){
	if ( g_modal == nullptr )
		return;
	Modal& modal = *g_modal;
	const auto id = StringStream( modal.title, "##modal" );
	if ( !ImGui::IsPopupOpen( id ) )
		ImGui::OpenPopup( id );
	ImGui::SetNextWindowPos( ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Appearing, ImVec2( 0.5f, 0.5f ) );
	if ( ImGui::BeginPopupModal( id, nullptr, ImGuiWindowFlags_AlwaysAutoResize ) ) {
		ImGui::PushTextWrapPos( ImGui::GetFontSize() * 40.f );
		ImGui::TextUnformatted( modal.text.c_str() );
		ImGui::PopTextWrapPos();
		ImGui::Spacing();
		for ( std::size_t i = 0; i < modal.buttons.size(); ++i ) {
			if ( i != 0 )
				ImGui::SameLine();
			if ( i == 0 && ImGui::IsWindowAppearing() )
				ImGui::SetKeyboardFocusHere();
			if ( ImGui::Button( modal.buttons[i].label, ImVec2( ImGui::GetFontSize() * 6.f, 0 ) ) ) {
				modal.result = modal.buttons[i].value;
			}
		}
		if ( ImGui::IsKeyPressed( ImGuiKey_Escape ) )
			modal.result = modal.cancelValue;
		if ( modal.result != 0 )
			ImGui::CloseCurrentPopup();
		ImGui::EndPopup();
	}
	if ( glfwWindowShouldClose( UI_window() ) && modal.result == 0 )
		modal.result = modal.cancelValue;
}
}

EMessageBoxReturn ui_messageBox( const char* text, const char* title, EMessageBoxType type, int buttons ){
	if ( buttons == 0 )
		buttons = type == EMessageBoxType::Question ? eIDYES | eIDNO : eIDOK;
	Modal modal{ title, text, {}, 0 };
	if ( buttons & eIDOK )     modal.buttons.push_back( { "OK", eIDOK } );
	if ( buttons & eIDYES )    modal.buttons.push_back( { "Yes", eIDYES } );
	if ( buttons & eIDNO )     modal.buttons.push_back( { "No", eIDNO } );
	if ( buttons & eIDCANCEL ) modal.buttons.push_back( { "Cancel", eIDCANCEL } );
	modal.cancelValue = ( buttons & eIDCANCEL ) ? eIDCANCEL : ( buttons & eIDNO ) ? eIDNO : eIDOK;
	return static_cast<EMessageBoxReturn>( runModal( modal ) );
}

ESaveChanges ui_saveChangesDialog( const char* title, const char* text ){
	enum { save = 1, discard, cancel };
	Modal modal{ title, text, { { "Save", save }, { "Discard", discard }, { "Cancel", cancel } }, cancel };
	switch ( runModal( modal ) )
	{
	case save: return ESaveChanges::save;
	case discard: return ESaveChanges::discard;
	default: return ESaveChanges::cancel;
	}
}

// ---- main window ---------------------------------------------------------------------------------------

static void StatusBar_draw(){
	const float height = ImGui::GetFrameHeight();
	if ( ImGui::BeginViewportSideBar( "##statusbar", ImGui::GetMainViewport(), ImGuiDir_Down, height,
	                                  ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_MenuBar ) ) {
		if ( ImGui::BeginMenuBar() ) {
			for ( int i = 0; i < c_status__count; ++i ) {
				if ( string_empty( g_statusText[i].c_str() ) )
					continue;
				ImGui::TextUnformatted( g_statusText[i].c_str() );
				ImGui::SameLine( 0, ImGui::GetFontSize() * 2.f );
			}
			ImGui::EndMenuBar();
		}
	}
	ImGui::End();
}

static void View_draw( ImGuiViewWindow& window ){
	const auto id = StringStream( window.m_title, "###", window.m_name );
	if ( window.m_focusRequested ) {
		ImGui::SetNextWindowFocus();
		window.m_focusRequested = false;
	}
	if ( ImGui::Begin( id ) ) {
		const ImVec2 size = ImGui::GetContentRegionAvail();
		const float scale = ImGui::GetIO().DisplayFramebufferScale.x;
		window.m_width = int( size.x * scale );
		window.m_height = int( size.y * scale );
		ImGui::TextDisabled( "The views are drawn here in the next step." );
	}
	ImGui::End();
}

void MainWindow_draw(){
	StatusBar_draw();

	const ImGuiID dockspace = ImGui::DockSpaceOverViewport( 0, ImGui::GetMainViewport() );
	static bool s_layoutChecked = false;
	if ( !s_layoutChecked ) {
		s_layoutChecked = true;
		// default layout when imgui.ini has none: views on the left, console at the bottom right
		if ( ImGui::DockBuilderGetNode( dockspace ) == nullptr || ImGui::DockBuilderGetNode( dockspace )->IsLeafNode() ) {
			ImGui::DockBuilderRemoveNode( dockspace );
			ImGui::DockBuilderAddNode( dockspace, ImGuiDockNodeFlags_DockSpace );
			ImGui::DockBuilderSetNodeSize( dockspace, ImGui::GetMainViewport()->WorkSize );
			ImGuiID left, right;
			ImGui::DockBuilderSplitNode( dockspace, ImGuiDir_Left, 0.6f, &left, &right );
			ImGuiID leftTop, leftBottom;
			ImGui::DockBuilderSplitNode( left, ImGuiDir_Up, 0.5f, &leftTop, &leftBottom );
			ImGui::DockBuilderDockWindow( "###Camera", leftTop );
			ImGui::DockBuilderDockWindow( "###2D View", leftBottom );
			ImGui::DockBuilderDockWindow( "Console", right );
			ImGui::DockBuilderFinish( dockspace );
		}
	}

	View_draw( g_camWindow );
	View_draw( g_xyWindow );
	Console_draw();

	Modal_draw();
}
