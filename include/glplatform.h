/*
   Platform OpenGL headers: types, enums and the RADIANT_GLAPIENTRY calling convention.
   Function pointers are resolved at runtime (include/glfunctions.h), not linked.
 */

#pragma once

#if defined( __APPLE__ )
#ifndef GL_SILENCE_DEPRECATION
#define GL_SILENCE_DEPRECATION
#endif
#include <OpenGL/gl.h>
#include <OpenGL/glext.h>
#elif defined( _WIN32 )
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <GL/gl.h>
#include <GL/glext.h>
#else
#include <GL/gl.h>
#include <GL/glext.h>
#endif

#if defined( _WIN32 )
#define RADIANT_GLAPIENTRY APIENTRY
#else
#define RADIANT_GLAPIENTRY
#endif
