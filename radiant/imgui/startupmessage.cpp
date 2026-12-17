/*
   Messages before the window of the editor exists (and after it is closed), such as why it cannot start: shown by the
   system, as ImGui needs the window. A started program on macOS and Windows has no terminal that shows stderr.
 */

#include "ui.h"

#include <cstdio>

#if defined( WIN32 )
#include <windows.h>
#elif defined( __APPLE__ )
#include <CoreFoundation/CoreFoundation.h>
#endif

void UI_systemMessage( const char* title, const char* text ){
	fprintf( stderr, "%s: %s\n", title, text );
#if defined( WIN32 )
	MessageBoxA( nullptr, text, title, MB_OK | MB_ICONWARNING );
#elif defined( __APPLE__ )
	const CFStringRef header = CFStringCreateWithCString( nullptr, title, kCFStringEncodingUTF8 );
	const CFStringRef message = CFStringCreateWithCString( nullptr, text, kCFStringEncodingUTF8 );
	if ( header != nullptr && message != nullptr ) {
		CFOptionFlags response;
		CFUserNotificationDisplayAlert( 0, kCFUserNotificationCautionAlertLevel, nullptr, nullptr, nullptr,
		                                header, message, nullptr, nullptr, nullptr, &response );
	}
	if ( header != nullptr )
		CFRelease( header );
	if ( message != nullptr )
		CFRelease( message );
#endif
}
