/*
   Timers run by the UI main loop, independent of the UI toolkit.

   MainLoopTimer calls its callback after a delay, once or repeatedly; a delay of 0 means "when the main
   loop is next idle". The UI layer drives it: it installs a wakeup function (asked to call
   MainLoop_run() after a delay) and calls MainLoop_run() when that time comes.

   Only the editor executable uses this (the state lives in inline variables).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "generic/callback.h"

#include <algorithm>
#include <chrono>
#include <vector>

class MainLoopTimer;

namespace mainloop_detail
{
using Clock = std::chrono::steady_clock;
inline std::vector<MainLoopTimer*> g_timers; // active timers
inline void ( *g_wakeup )( int delayMsec ) = nullptr;
void requestWakeup();
}

/// Installs the UI's wakeup: it must arrange a call of MainLoop_run() after \p delayMsec.
inline void MainLoop_setWakeup( void ( *wakeup )( int delayMsec ) ){
	mainloop_detail::g_wakeup = wakeup;
	mainloop_detail::requestWakeup();
}

class MainLoopTimer
{
	friend void MainLoop_run();
	friend int MainLoop_msecUntilNext();
	Callback<void()> m_callback;
	mainloop_detail::Clock::time_point m_due{};
	int m_intervalMsec = 0;
	bool m_repeating = false;
	bool m_active = false;

	void deactivate(){
		if ( m_active ) {
			m_active = false;
			auto& timers = mainloop_detail::g_timers;
			timers.erase( std::find( timers.begin(), timers.end(), this ) );
		}
	}
public:
	explicit MainLoopTimer( const Callback<void()>& callback, int intervalMsec = 0, bool repeating = false ) :
		m_callback( callback ), m_intervalMsec( intervalMsec ), m_repeating( repeating ){
	}
	MainLoopTimer( const MainLoopTimer& ) = delete;
	MainLoopTimer& operator=( const MainLoopTimer& ) = delete;
	~MainLoopTimer(){
		deactivate();
	}

	void setCallback( const Callback<void()>& callback ){
		m_callback = callback;
	}
	void setInterval( int msec ){
		m_intervalMsec = msec;
	}
	void setRepeating( bool repeating ){
		m_repeating = repeating;
	}
	bool isActive() const {
		return m_active;
	}
	/// (Re)starts the countdown.
	void start(){
		m_due = mainloop_detail::Clock::now() + std::chrono::milliseconds( m_intervalMsec );
		if ( !m_active ) {
			m_active = true;
			mainloop_detail::g_timers.push_back( this );
		}
		mainloop_detail::requestWakeup();
	}
	void stop(){
		deactivate();
	}
};

/// Milliseconds until the next timer is due (0 if one is due now), or -1 if no timer is active.
inline int MainLoop_msecUntilNext(){
	const auto now = mainloop_detail::Clock::now();
	int next = -1;
	for ( const MainLoopTimer* timer : mainloop_detail::g_timers ) {
		const auto wait = std::chrono::duration_cast<std::chrono::milliseconds>( timer->m_due - now ).count();
		const int msec = wait > 0 ? int( wait ) : 0;
		if ( next < 0 || msec < next ) {
			next = msec;
		}
	}
	return next;
}

/// Runs the callbacks of the timers that are due, in the order they were started.
inline void MainLoop_run(){
	const auto now = mainloop_detail::Clock::now();
	// callbacks may start, stop or destroy timers: work on a snapshot and recheck each one
	const std::vector<MainLoopTimer*> snapshot = mainloop_detail::g_timers;
	for ( MainLoopTimer* timer : snapshot ) {
		auto& timers = mainloop_detail::g_timers;
		if ( std::find( timers.begin(), timers.end(), timer ) == timers.end() || timer->m_due > now ) {
			continue;
		}
		if ( timer->m_repeating ) {
			timer->m_due = now + std::chrono::milliseconds( std::max( timer->m_intervalMsec, 1 ) );
		}
		else{
			timer->deactivate();
		}
		timer->m_callback();
	}
	mainloop_detail::requestWakeup();
}

inline void mainloop_detail::requestWakeup(){
	if ( g_wakeup != nullptr ) {
		const int msec = MainLoop_msecUntilNext();
		if ( msec >= 0 ) {
			g_wakeup( msec );
		}
	}
}
