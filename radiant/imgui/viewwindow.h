/*
   A view (camera, 2D) shown in an ImGui window: drawn into a ViewFBO, shown as an image; mouse input over
   it goes to the view.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "viewinput.h"
#include "viewfbo.h"
#include "string/string.h"
#include "math/aabb.h"

#include <functional>

/// what the ImGui window calls in the core view it shows
struct ViewCallbacks
{
	std::function<void( int, int )> sizeChanged; ///< device pixels
	std::function<int()> msaa;
	bool hasDepth = true;
	bool mouseHints = false;     ///< shows ViewHints: the camera and 2D views
	bool camera = false;
	std::function<void()> drawScene;
	std::function<void()> drawOverlay;
	std::function<void( const ViewMouseEvent& )> mousePress;
	std::function<void( const ViewMouseEvent& )> mouseMotion;
	std::function<void( const ViewMouseEvent& )> mouseRelease;
	std::function<void( const ViewWheelEvent& )> wheel;
	std::function<void( const ViewMouseEvent& )> doubleClick; ///< if set, a double click calls it instead of mousePress
	std::function<void()> focusIn;
	std::function<bool()> cornerButton; ///< draws a button in the top right corner; true: clicked
	std::function<void()> cornerButtonClicked;
	std::function<const class View&()> view;                        ///< entities can be dropped (entitybrowser.cpp)
	std::function<Vector3( float, float, const AABB& )> dropOrigin; ///< origin of an entity with these bounds dropped at the pixel
	std::function<void( struct ImDrawList&, bool )> drawCursor; ///< over the picture; true: the pointer is over the view and free
	// unset functions are not called
};

class ImGuiViewWindow final : public ViewWindow
{
public:
	const char* const m_name; ///< ImGui window id, stable while the title changes
	CopiedString m_title;
	ViewCallbacks m_view;
	ViewFBO m_fbo;
	int m_width = 0;  ///< size in device pixels
	int m_height = 0;
	unsigned m_viewport = 0; ///< ImGui viewport the view is in: the main window or one of its own
	float m_screenX = 0; ///< top left corner of the view in ImGui's coordinates (ImGui::GetMousePos)
	float m_screenY = 0;
	float m_scale = 1;   ///< device pixels per logical pixel
	bool m_redraw = true;
	bool m_focusRequested = false;
	bool m_focused = false;
	bool m_hovered = false;   ///< the pointer is over the view
	bool m_clipperCursor = false; ///< the pointer is a hand over the view (clipper mode, as Qt)
	unsigned m_buttonsCaptured = 0; ///< buttons pressed over the view: their motion and release go to it
	bool m_frozen = false;
	bool m_plainDrag = false;    ///< the left button was pressed without modifiers or to duplicate (ViewHintsState)
	bool m_newBrushDrag = false; ///< and started a new brush
	std::function<void( int, int, const ViewMouseEvent& )> m_motionDelta; ///< set while the pointer is frozen
	std::function<void()> m_focusOut;
	float m_place[4]{};       ///< x, y, width, height for the next draw(), if m_placePending (a floating layout)
	bool m_placePending = false;

	explicit ImGuiViewWindow( const char* name ) : m_name( name ), m_title( name ){
	}

	void queueDraw() override;
	void setFocus() override;
	void activate() override;
	WindowVector centre() const override;
	void freezePointer( std::function<void( int, int, const ViewMouseEvent& )> motionDelta, std::function<void()> focusOut ) override;
	void unfreezePointer( bool centerize ) override;
	void setTitle( const char* title ) override;

	/// draws the ImGui window: renders the view if needed, shows it and passes the mouse input;
	/// \p open: the window has a close button, which sets it false
	void draw( bool* open = nullptr );
	/// For a view inside another ImGui window: before its Begin(), focus it if asked; after its Begin(),
	/// notice focus changes; then draw the view at the cursor, \p sizeX x \p sizeY logical pixels.
	void applyFocusRequest();
	void trackFocus();
	void drawView( float sizeX, float sizeY );
	/// the editor lost the focus
	void focusLost();
private:
	/// after the frame, with the GL font at the view's scale: calls of the core view
	void post( std::function<void()> call );
};
