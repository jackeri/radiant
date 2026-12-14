/*
   Copyright (c) 2001, Loki software, inc.
   All rights reserved.

   Redistribution and use in source and binary forms, with or without modification,
   are permitted provided that the following conditions are met:

   Redistributions of source code must retain the above copyright notice, this list
   of conditions and the following disclaimer.

   Redistributions in binary form must reproduce the above copyright notice, this
   list of conditions and the following disclaimer in the documentation and/or
   other materials provided with the distribution.

   Neither the name of Loki software nor the names of its contributors may be used
   to endorse or promote products derived from this software without specific prior
   written permission.

   THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS ``AS IS''
   AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
   IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
   DISCLAIMED. IN NO EVENT SHALL THE REGENTS OR CONTRIBUTORS BE LIABLE FOR ANY
   DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
   (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
   LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON
   ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
   (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
   SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#pragma once

#include <vector>
#include "string/string.h"

void BuildMonitor_Construct();
void BuildMonitor_Destroy();

void BuildMonitor_Run( std::vector<CopiedString>& commands, const char* mapName );

/// a monitored build (its steps run one by one, each followed through the network)
struct BuildStatus
{
	bool running = false;
	std::size_t step = 0, steps = 0; ///< step: from 0
	const char* command = "";        ///< the step's command line
	int seconds = 0;                 ///< since the build started
};
BuildStatus BuildMonitor_status();
/// stops a monitored build: the running step's process ends, the next steps are not run
void BuildMonitor_stop();

/// how the last monitored build ended
struct BuildResult
{
	enum Outcome { none, finished, failed, leaked, stopped } outcome = none;
	int seconds = 0;
	const char* message = ""; ///< failed: the compiler's error or why the build could not go on
	unsigned serial = 0;      ///< changes with each build that ends
};
BuildResult BuildMonitor_result();

extern bool g_WatchBSP_Enabled;
extern bool g_WatchBSP_LeakStop;
extern bool g_WatchBSP0_DumpLog;

inline constexpr const char* RADIANT_MONITOR_ADDRESS = "127.0.0.1:39000";
