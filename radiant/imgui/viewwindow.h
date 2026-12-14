/*
   A view (camera, 2D) shown in an ImGui window.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "viewinput.h"
#include "string/string.h"

#include <functional>

class ImGuiViewWindow final : public ViewWindow
{
public:
	const char* const m_name; ///< ImGui window id, stable while the title changes
	CopiedString m_title;
	int m_width = 1;  ///< size in device pixels
	int m_height = 1;
	bool m_redraw = true;
	bool m_focusRequested = false;
	std::function<void( int, int, const ViewMouseEvent& )> m_motionDelta; ///< set while the pointer is frozen
	std::function<void()> m_focusOut;

	explicit ImGuiViewWindow( const char* name ) : m_name( name ), m_title( name ){
	}

	void queueDraw() override;
	void setFocus() override;
	void activate() override;
	WindowVector centre() const override;
	void freezePointer( std::function<void( int, int, const ViewMouseEvent& )> motionDelta, std::function<void()> focusOut ) override;
	void unfreezePointer( bool centerize ) override;
	void setTitle( const char* title ) override;
};
