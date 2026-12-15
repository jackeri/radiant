/*
   Calls of Objective-C methods from C++ through the runtime (macOS).

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#ifdef __APPLE__
#include <objc/message.h>
#include <objc/runtime.h>

/// sends \p selector to \p receiver (objc_msgSend with the method's types)
template<typename R = id, typename... Args>
R send( id receiver, const char* selector, Args... args ){
	return reinterpret_cast<R ( * )( id, SEL, Args... )>( objc_msgSend )( receiver, sel_registerName( selector ), args... );
}
#endif
