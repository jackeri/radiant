/*
   OpenGL function table used through gl() (include/igl.h).

   Replaces QOpenGLFunctions_2_0: the method names and signatures are the OpenGL 2.0 ones, so call sites
   read gl().glXxx( ... ). Functions are resolved at runtime with the window system's GetProcAddress, which
   works the same on every platform (Windows exports only OpenGL 1.1 directly).

   To use another GL function: add its method, pointer and table entry below.
 */

#pragma once

#include "glplatform.h"

#include <cstddef>
#include <cstring>

class GLFunctions
{
public:
	using GetProcAddress = void* (*)( const char* name );
	using MissingCallback = void (*)( const char* name );

	/// Resolves every function. Returns the number that could not be found (\p missing is told each name).
	int load( GetProcAddress getProcAddress, MissingCallback missing ){
		struct Entry { const char* name; void** pointer; };
		const Entry entries[] = {
			{ "glActiveTexture", reinterpret_cast<void**>( &p_glActiveTexture ) },
			{ "glAlphaFunc", reinterpret_cast<void**>( &p_glAlphaFunc ) },
			{ "glAttachShader", reinterpret_cast<void**>( &p_glAttachShader ) },
			{ "glBegin", reinterpret_cast<void**>( &p_glBegin ) },
			{ "glBeginQuery", reinterpret_cast<void**>( &p_glBeginQuery ) },
			{ "glBindAttribLocation", reinterpret_cast<void**>( &p_glBindAttribLocation ) },
			{ "glBindTexture", reinterpret_cast<void**>( &p_glBindTexture ) },
			{ "glBindBuffer", reinterpret_cast<void**>( &p_glBindBuffer ) },
			{ "glBufferData", reinterpret_cast<void**>( &p_glBufferData ) },
			{ "glBufferSubData", reinterpret_cast<void**>( &p_glBufferSubData ) },
			{ "glGenBuffers", reinterpret_cast<void**>( &p_glGenBuffers ) },
			{ "glBlendFunc", reinterpret_cast<void**>( &p_glBlendFunc ) },
			{ "glCallList", reinterpret_cast<void**>( &p_glCallList ) },
			{ "glCallLists", reinterpret_cast<void**>( &p_glCallLists ) },
			{ "glClear", reinterpret_cast<void**>( &p_glClear ) },
			{ "glClearColor", reinterpret_cast<void**>( &p_glClearColor ) },
			{ "glClientActiveTexture", reinterpret_cast<void**>( &p_glClientActiveTexture ) },
			{ "glColor3f", reinterpret_cast<void**>( &p_glColor3f ) },
			{ "glColor3fv", reinterpret_cast<void**>( &p_glColor3fv ) },
			{ "glColor3ub", reinterpret_cast<void**>( &p_glColor3ub ) },
			{ "glColor3ubv", reinterpret_cast<void**>( &p_glColor3ubv ) },
			{ "glColor4f", reinterpret_cast<void**>( &p_glColor4f ) },
			{ "glColor4fv", reinterpret_cast<void**>( &p_glColor4fv ) },
			{ "glColor4ub", reinterpret_cast<void**>( &p_glColor4ub ) },
			{ "glColor4ubv", reinterpret_cast<void**>( &p_glColor4ubv ) },
			{ "glColorMask", reinterpret_cast<void**>( &p_glColorMask ) },
			{ "glColorMaterial", reinterpret_cast<void**>( &p_glColorMaterial ) },
			{ "glColorPointer", reinterpret_cast<void**>( &p_glColorPointer ) },
			{ "glCompileShader", reinterpret_cast<void**>( &p_glCompileShader ) },
			{ "glCreateProgram", reinterpret_cast<void**>( &p_glCreateProgram ) },
			{ "glCreateShader", reinterpret_cast<void**>( &p_glCreateShader ) },
			{ "glCullFace", reinterpret_cast<void**>( &p_glCullFace ) },
			{ "glDeleteLists", reinterpret_cast<void**>( &p_glDeleteLists ) },
			{ "glDeleteProgram", reinterpret_cast<void**>( &p_glDeleteProgram ) },
			{ "glDeleteQueries", reinterpret_cast<void**>( &p_glDeleteQueries ) },
			{ "glDeleteShader", reinterpret_cast<void**>( &p_glDeleteShader ) },
			{ "glDeleteTextures", reinterpret_cast<void**>( &p_glDeleteTextures ) },
			{ "glDepthFunc", reinterpret_cast<void**>( &p_glDepthFunc ) },
			{ "glDepthMask", reinterpret_cast<void**>( &p_glDepthMask ) },
			{ "glDisable", reinterpret_cast<void**>( &p_glDisable ) },
			{ "glDisableClientState", reinterpret_cast<void**>( &p_glDisableClientState ) },
			{ "glDisableVertexAttribArray", reinterpret_cast<void**>( &p_glDisableVertexAttribArray ) },
			{ "glDrawArrays", reinterpret_cast<void**>( &p_glDrawArrays ) },
			{ "glDrawElements", reinterpret_cast<void**>( &p_glDrawElements ) },
			{ "glDrawPixels", reinterpret_cast<void**>( &p_glDrawPixels ) },
			{ "glEdgeFlagPointer", reinterpret_cast<void**>( &p_glEdgeFlagPointer ) },
			{ "glEnable", reinterpret_cast<void**>( &p_glEnable ) },
			{ "glEnableClientState", reinterpret_cast<void**>( &p_glEnableClientState ) },
			{ "glEnableVertexAttribArray", reinterpret_cast<void**>( &p_glEnableVertexAttribArray ) },
			{ "glEnd", reinterpret_cast<void**>( &p_glEnd ) },
			{ "glEndList", reinterpret_cast<void**>( &p_glEndList ) },
			{ "glEndQuery", reinterpret_cast<void**>( &p_glEndQuery ) },
			{ "glFogf", reinterpret_cast<void**>( &p_glFogf ) },
			{ "glFogfv", reinterpret_cast<void**>( &p_glFogfv ) },
			{ "glFogi", reinterpret_cast<void**>( &p_glFogi ) },
			{ "glFrontFace", reinterpret_cast<void**>( &p_glFrontFace ) },
			{ "glGenLists", reinterpret_cast<void**>( &p_glGenLists ) },
			{ "glGenQueries", reinterpret_cast<void**>( &p_glGenQueries ) },
			{ "glGenTextures", reinterpret_cast<void**>( &p_glGenTextures ) },
			{ "glGetBooleanv", reinterpret_cast<void**>( &p_glGetBooleanv ) },
			{ "glGetError", reinterpret_cast<void**>( &p_glGetError ) },
			{ "glGetFloatv", reinterpret_cast<void**>( &p_glGetFloatv ) },
			{ "glGetIntegerv", reinterpret_cast<void**>( &p_glGetIntegerv ) },
			{ "glGetProgramInfoLog", reinterpret_cast<void**>( &p_glGetProgramInfoLog ) },
			{ "glGetProgramiv", reinterpret_cast<void**>( &p_glGetProgramiv ) },
			{ "glGetQueryObjectuiv", reinterpret_cast<void**>( &p_glGetQueryObjectuiv ) },
			{ "glGetShaderInfoLog", reinterpret_cast<void**>( &p_glGetShaderInfoLog ) },
			{ "glGetShaderiv", reinterpret_cast<void**>( &p_glGetShaderiv ) },
			{ "glGetString", reinterpret_cast<void**>( &p_glGetString ) },
			{ "glGetUniformLocation", reinterpret_cast<void**>( &p_glGetUniformLocation ) },
			{ "glHint", reinterpret_cast<void**>( &p_glHint ) },
			{ "glIsEnabled", reinterpret_cast<void**>( &p_glIsEnabled ) },
			{ "glLightfv", reinterpret_cast<void**>( &p_glLightfv ) },
			{ "glLineStipple", reinterpret_cast<void**>( &p_glLineStipple ) },
			{ "glLineWidth", reinterpret_cast<void**>( &p_glLineWidth ) },
			{ "glLinkProgram", reinterpret_cast<void**>( &p_glLinkProgram ) },
			{ "glListBase", reinterpret_cast<void**>( &p_glListBase ) },
			{ "glLoadIdentity", reinterpret_cast<void**>( &p_glLoadIdentity ) },
			{ "glLoadMatrixf", reinterpret_cast<void**>( &p_glLoadMatrixf ) },
			{ "glMatrixMode", reinterpret_cast<void**>( &p_glMatrixMode ) },
			{ "glMultMatrixf", reinterpret_cast<void**>( &p_glMultMatrixf ) },
			{ "glNewList", reinterpret_cast<void**>( &p_glNewList ) },
			{ "glNormal3fv", reinterpret_cast<void**>( &p_glNormal3fv ) },
			{ "glNormalPointer", reinterpret_cast<void**>( &p_glNormalPointer ) },
			{ "glOrtho", reinterpret_cast<void**>( &p_glOrtho ) },
			{ "glPixelStorei", reinterpret_cast<void**>( &p_glPixelStorei ) },
			{ "glPixelTransferf", reinterpret_cast<void**>( &p_glPixelTransferf ) },
			{ "glPointSize", reinterpret_cast<void**>( &p_glPointSize ) },
			{ "glPolygonMode", reinterpret_cast<void**>( &p_glPolygonMode ) },
			{ "glPolygonOffset", reinterpret_cast<void**>( &p_glPolygonOffset ) },
			{ "glPolygonStipple", reinterpret_cast<void**>( &p_glPolygonStipple ) },
			{ "glPopAttrib", reinterpret_cast<void**>( &p_glPopAttrib ) },
			{ "glPopMatrix", reinterpret_cast<void**>( &p_glPopMatrix ) },
			{ "glPushAttrib", reinterpret_cast<void**>( &p_glPushAttrib ) },
			// framebuffer objects: OpenGL 3.0 / ARB_framebuffer_object, used by the views of the ImGui editor
			{ "glPushClientAttrib", reinterpret_cast<void**>( &p_glPushClientAttrib ) },
			{ "glPopClientAttrib", reinterpret_cast<void**>( &p_glPopClientAttrib ) },
			{ "glGenFramebuffers", reinterpret_cast<void**>( &p_glGenFramebuffers ) },
			{ "glDeleteFramebuffers", reinterpret_cast<void**>( &p_glDeleteFramebuffers ) },
			{ "glBindFramebuffer", reinterpret_cast<void**>( &p_glBindFramebuffer ) },
			{ "glFramebufferTexture2D", reinterpret_cast<void**>( &p_glFramebufferTexture2D ) },
			{ "glFramebufferRenderbuffer", reinterpret_cast<void**>( &p_glFramebufferRenderbuffer ) },
			{ "glCheckFramebufferStatus", reinterpret_cast<void**>( &p_glCheckFramebufferStatus ) },
			{ "glGenRenderbuffers", reinterpret_cast<void**>( &p_glGenRenderbuffers ) },
			{ "glDeleteRenderbuffers", reinterpret_cast<void**>( &p_glDeleteRenderbuffers ) },
			{ "glBindRenderbuffer", reinterpret_cast<void**>( &p_glBindRenderbuffer ) },
			{ "glRenderbufferStorage", reinterpret_cast<void**>( &p_glRenderbufferStorage ) },
			{ "glRenderbufferStorageMultisample", reinterpret_cast<void**>( &p_glRenderbufferStorageMultisample ) },
			{ "glBlitFramebuffer", reinterpret_cast<void**>( &p_glBlitFramebuffer ) },
			{ "glPushMatrix", reinterpret_cast<void**>( &p_glPushMatrix ) },
			{ "glRasterPos2f", reinterpret_cast<void**>( &p_glRasterPos2f ) },
			{ "glRasterPos2i", reinterpret_cast<void**>( &p_glRasterPos2i ) },
			{ "glRasterPos3f", reinterpret_cast<void**>( &p_glRasterPos3f ) },
			{ "glRasterPos3fv", reinterpret_cast<void**>( &p_glRasterPos3fv ) },
			{ "glScalef", reinterpret_cast<void**>( &p_glScalef ) },
			{ "glShadeModel", reinterpret_cast<void**>( &p_glShadeModel ) },
			{ "glShaderSource", reinterpret_cast<void**>( &p_glShaderSource ) },
			{ "glTexCoord2f", reinterpret_cast<void**>( &p_glTexCoord2f ) },
			{ "glTexCoord2fv", reinterpret_cast<void**>( &p_glTexCoord2fv ) },
			{ "glTexCoord2i", reinterpret_cast<void**>( &p_glTexCoord2i ) },
			{ "glTexCoordPointer", reinterpret_cast<void**>( &p_glTexCoordPointer ) },
			{ "glTexEnvi", reinterpret_cast<void**>( &p_glTexEnvi ) },
			{ "glTexImage2D", reinterpret_cast<void**>( &p_glTexImage2D ) },
			{ "glTexParameterf", reinterpret_cast<void**>( &p_glTexParameterf ) },
			{ "glTexParameteri", reinterpret_cast<void**>( &p_glTexParameteri ) },
			{ "glTexSubImage2D", reinterpret_cast<void**>( &p_glTexSubImage2D ) },
			{ "glTranslated", reinterpret_cast<void**>( &p_glTranslated ) },
			{ "glTranslatef", reinterpret_cast<void**>( &p_glTranslatef ) },
			{ "glUniform1f", reinterpret_cast<void**>( &p_glUniform1f ) },
			{ "glUniform1i", reinterpret_cast<void**>( &p_glUniform1i ) },
			{ "glUniform3f", reinterpret_cast<void**>( &p_glUniform3f ) },
			{ "glUniformMatrix4fv", reinterpret_cast<void**>( &p_glUniformMatrix4fv ) },
			{ "glUseProgram", reinterpret_cast<void**>( &p_glUseProgram ) },
			{ "glValidateProgram", reinterpret_cast<void**>( &p_glValidateProgram ) },
			{ "glVertex2f", reinterpret_cast<void**>( &p_glVertex2f ) },
			{ "glVertex2i", reinterpret_cast<void**>( &p_glVertex2i ) },
			{ "glVertex3f", reinterpret_cast<void**>( &p_glVertex3f ) },
			{ "glVertex3fv", reinterpret_cast<void**>( &p_glVertex3fv ) },
			{ "glVertexAttribPointer", reinterpret_cast<void**>( &p_glVertexAttribPointer ) },
			{ "glVertexPointer", reinterpret_cast<void**>( &p_glVertexPointer ) },
			{ "glViewport", reinterpret_cast<void**>( &p_glViewport ) },
		};
		int failed = 0;
		for ( const Entry& entry : entries ) {
			*entry.pointer = getProcAddress( entry.name );
			if ( *entry.pointer == nullptr ) {
				++failed;
				if ( missing != nullptr ) {
					missing( entry.name );
				}
			}
		}
		return failed;
	}

	/// True if \p name is in the GL_EXTENSIONS string of the current context.
	bool hasExtension( const char* name ) const {
		const char* extensions = reinterpret_cast<const char*>( p_glGetString( GL_EXTENSIONS ) );
		if ( extensions == nullptr ) {
			return false;
		}
		const std::size_t length = std::strlen( name );
		for ( const char* found = std::strstr( extensions, name ); found != nullptr; found = std::strstr( found + length, name ) ) {
			const bool startsToken = found == extensions || found[-1] == ' ';
			const bool endsToken = found[length] == ' ' || found[length] == '\0';
			if ( startsToken && endsToken ) {
				return true;
			}
		}
		return false;
	}

	void glActiveTexture( GLenum texture ){ p_glActiveTexture( texture ); }
	void glAlphaFunc( GLenum func, GLfloat ref ){ p_glAlphaFunc( func, ref ); }
	void glAttachShader( GLuint program, GLuint shader ){ p_glAttachShader( program, shader ); }
	void glBegin( GLenum mode ){ p_glBegin( mode ); }
	void glBeginQuery( GLenum target, GLuint id ){ p_glBeginQuery( target, id ); }
	void glBindAttribLocation( GLuint program, GLuint index, const GLchar *name ){ p_glBindAttribLocation( program, index, name ); }
	void glBindTexture( GLenum target, GLuint texture ){ p_glBindTexture( target, texture ); }
	void glBindBuffer( GLenum target, GLuint buffer ){ p_glBindBuffer( target, buffer ); }
	void glBufferData( GLenum target, GLsizeiptr size, const void *data, GLenum usage ){ p_glBufferData( target, size, data, usage ); }
	void glBufferSubData( GLenum target, GLintptr offset, GLsizeiptr size, const void *data ){ p_glBufferSubData( target, offset, size, data ); }
	void glGenBuffers( GLsizei n, GLuint *buffers ){ p_glGenBuffers( n, buffers ); }
	void glBlendFunc( GLenum sfactor, GLenum dfactor ){ p_glBlendFunc( sfactor, dfactor ); }
	void glCallList( GLuint list ){ p_glCallList( list ); }
	void glCallLists( GLsizei n, GLenum type, const void *lists ){ p_glCallLists( n, type, lists ); }
	void glClear( GLbitfield mask ){ p_glClear( mask ); }
	void glClearColor( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ){ p_glClearColor( red, green, blue, alpha ); }
	void glClientActiveTexture( GLenum texture ){ p_glClientActiveTexture( texture ); }
	void glColor3f( GLfloat red, GLfloat green, GLfloat blue ){ p_glColor3f( red, green, blue ); }
	void glColor3fv( const GLfloat *v ){ p_glColor3fv( v ); }
	void glColor3ub( GLubyte red, GLubyte green, GLubyte blue ){ p_glColor3ub( red, green, blue ); }
	void glColor3ubv( const GLubyte *v ){ p_glColor3ubv( v ); }
	void glColor4f( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ){ p_glColor4f( red, green, blue, alpha ); }
	void glColor4fv( const GLfloat *v ){ p_glColor4fv( v ); }
	void glColor4ub( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha ){ p_glColor4ub( red, green, blue, alpha ); }
	void glColor4ubv( const GLubyte *v ){ p_glColor4ubv( v ); }
	void glColorMask( GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha ){ p_glColorMask( red, green, blue, alpha ); }
	void glColorMaterial( GLenum face, GLenum mode ){ p_glColorMaterial( face, mode ); }
	void glColorPointer( GLint size, GLenum type, GLsizei stride, const void *pointer ){ p_glColorPointer( size, type, stride, pointer ); }
	void glCompileShader( GLuint shader ){ p_glCompileShader( shader ); }
	GLuint glCreateProgram(){ return p_glCreateProgram(); }
	GLuint glCreateShader( GLenum type ){ return p_glCreateShader( type ); }
	void glCullFace( GLenum mode ){ p_glCullFace( mode ); }
	void glDeleteLists( GLuint list, GLsizei range ){ p_glDeleteLists( list, range ); }
	void glDeleteProgram( GLuint program ){ p_glDeleteProgram( program ); }
	void glDeleteQueries( GLsizei n, const GLuint *ids ){ p_glDeleteQueries( n, ids ); }
	void glDeleteShader( GLuint shader ){ p_glDeleteShader( shader ); }
	void glDeleteTextures( GLsizei n, const GLuint *textures ){ p_glDeleteTextures( n, textures ); }
	void glDepthFunc( GLenum func ){ p_glDepthFunc( func ); }
	void glDepthMask( GLboolean flag ){ p_glDepthMask( flag ); }
	void glDisable( GLenum cap ){ p_glDisable( cap ); }
	void glDisableClientState( GLenum array ){ p_glDisableClientState( array ); }
	void glDisableVertexAttribArray( GLuint index ){ p_glDisableVertexAttribArray( index ); }
	void glDrawArrays( GLenum mode, GLint first, GLsizei count ){ p_glDrawArrays( mode, first, count ); }
	void glDrawElements( GLenum mode, GLsizei count, GLenum type, const void *indices ){ p_glDrawElements( mode, count, type, indices ); }
	void glDrawPixels( GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels ){ p_glDrawPixels( width, height, format, type, pixels ); }
	void glEdgeFlagPointer( GLsizei stride, const void *pointer ){ p_glEdgeFlagPointer( stride, pointer ); }
	void glEnable( GLenum cap ){ p_glEnable( cap ); }
	void glEnableClientState( GLenum array ){ p_glEnableClientState( array ); }
	void glEnableVertexAttribArray( GLuint index ){ p_glEnableVertexAttribArray( index ); }
	void glEnd(){ p_glEnd(); }
	void glEndList(){ p_glEndList(); }
	void glEndQuery( GLenum target ){ p_glEndQuery( target ); }
	void glFogf( GLenum pname, GLfloat param ){ p_glFogf( pname, param ); }
	void glFogfv( GLenum pname, const GLfloat *params ){ p_glFogfv( pname, params ); }
	void glFogi( GLenum pname, GLint param ){ p_glFogi( pname, param ); }
	void glFrontFace( GLenum mode ){ p_glFrontFace( mode ); }
	GLuint glGenLists( GLsizei range ){ return p_glGenLists( range ); }
	void glGenQueries( GLsizei n, GLuint *ids ){ p_glGenQueries( n, ids ); }
	void glGenTextures( GLsizei n, GLuint *textures ){ p_glGenTextures( n, textures ); }
	void glGetBooleanv( GLenum pname, GLboolean *params ){ p_glGetBooleanv( pname, params ); }
	GLenum glGetError(){ return p_glGetError(); }
	void glGetFloatv( GLenum pname, GLfloat *params ){ p_glGetFloatv( pname, params ); }
	void glGetIntegerv( GLenum pname, GLint *params ){ p_glGetIntegerv( pname, params ); }
	void glGetProgramInfoLog( GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog ){ p_glGetProgramInfoLog( program, bufSize, length, infoLog ); }
	void glGetProgramiv( GLuint program, GLenum pname, GLint *params ){ p_glGetProgramiv( program, pname, params ); }
	void glGetQueryObjectuiv( GLuint id, GLenum pname, GLuint *params ){ p_glGetQueryObjectuiv( id, pname, params ); }
	void glGetShaderInfoLog( GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog ){ p_glGetShaderInfoLog( shader, bufSize, length, infoLog ); }
	void glGetShaderiv( GLuint shader, GLenum pname, GLint *params ){ p_glGetShaderiv( shader, pname, params ); }
	const GLubyte * glGetString( GLenum name ){ return p_glGetString( name ); }
	GLint glGetUniformLocation( GLuint program, const GLchar *name ){ return p_glGetUniformLocation( program, name ); }
	void glHint( GLenum target, GLenum mode ){ p_glHint( target, mode ); }
	GLboolean glIsEnabled( GLenum cap ){ return p_glIsEnabled( cap ); }
	void glLightfv( GLenum light, GLenum pname, const GLfloat *params ){ p_glLightfv( light, pname, params ); }
	void glLineStipple( GLint factor, GLushort pattern ){ p_glLineStipple( factor, pattern ); }
	void glLineWidth( GLfloat width ){ p_glLineWidth( width ); }
	void glLinkProgram( GLuint program ){ p_glLinkProgram( program ); }
	void glListBase( GLuint base ){ p_glListBase( base ); }
	void glLoadIdentity(){ p_glLoadIdentity(); }
	void glLoadMatrixf( const GLfloat *m ){ p_glLoadMatrixf( m ); }
	void glMatrixMode( GLenum mode ){ p_glMatrixMode( mode ); }
	void glMultMatrixf( const GLfloat *m ){ p_glMultMatrixf( m ); }
	void glNewList( GLuint list, GLenum mode ){ p_glNewList( list, mode ); }
	void glNormal3fv( const GLfloat *v ){ p_glNormal3fv( v ); }
	void glNormalPointer( GLenum type, GLsizei stride, const void *pointer ){ p_glNormalPointer( type, stride, pointer ); }
	void glOrtho( GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar ){ p_glOrtho( left, right, bottom, top, zNear, zFar ); }
	void glPixelStorei( GLenum pname, GLint param ){ p_glPixelStorei( pname, param ); }
	void glPixelTransferf( GLenum pname, GLfloat param ){ p_glPixelTransferf( pname, param ); }
	void glPointSize( GLfloat size ){ p_glPointSize( size ); }
	void glPolygonMode( GLenum face, GLenum mode ){ p_glPolygonMode( face, mode ); }
	void glPolygonOffset( GLfloat factor, GLfloat units ){ p_glPolygonOffset( factor, units ); }
	void glPolygonStipple( const GLubyte *mask ){ p_glPolygonStipple( mask ); }
	void glPopAttrib(){ p_glPopAttrib(); }
	void glPopMatrix(){ p_glPopMatrix(); }
	void glPushAttrib( GLbitfield mask ){ p_glPushAttrib( mask ); }
	void glPushClientAttrib( GLbitfield mask ){ p_glPushClientAttrib( mask ); }
	void glPopClientAttrib(){ p_glPopClientAttrib(); }
	void glGenFramebuffers( GLsizei n, GLuint *framebuffers ){ p_glGenFramebuffers( n, framebuffers ); }
	void glDeleteFramebuffers( GLsizei n, const GLuint *framebuffers ){ p_glDeleteFramebuffers( n, framebuffers ); }
	void glBindFramebuffer( GLenum target, GLuint framebuffer ){ p_glBindFramebuffer( target, framebuffer ); }
	void glFramebufferTexture2D( GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level ){ p_glFramebufferTexture2D( target, attachment, textarget, texture, level ); }
	void glFramebufferRenderbuffer( GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer ){ p_glFramebufferRenderbuffer( target, attachment, renderbuffertarget, renderbuffer ); }
	GLenum glCheckFramebufferStatus( GLenum target ){ return p_glCheckFramebufferStatus( target ); }
	void glGenRenderbuffers( GLsizei n, GLuint *renderbuffers ){ p_glGenRenderbuffers( n, renderbuffers ); }
	void glDeleteRenderbuffers( GLsizei n, const GLuint *renderbuffers ){ p_glDeleteRenderbuffers( n, renderbuffers ); }
	void glBindRenderbuffer( GLenum target, GLuint renderbuffer ){ p_glBindRenderbuffer( target, renderbuffer ); }
	void glRenderbufferStorage( GLenum target, GLenum internalformat, GLsizei width, GLsizei height ){ p_glRenderbufferStorage( target, internalformat, width, height ); }
	void glRenderbufferStorageMultisample( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height ){ p_glRenderbufferStorageMultisample( target, samples, internalformat, width, height ); }
	void glBlitFramebuffer( GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter ){ p_glBlitFramebuffer( srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter ); }
	void glPushMatrix(){ p_glPushMatrix(); }
	void glRasterPos2f( GLfloat x, GLfloat y ){ p_glRasterPos2f( x, y ); }
	void glRasterPos2i( GLint x, GLint y ){ p_glRasterPos2i( x, y ); }
	void glRasterPos3f( GLfloat x, GLfloat y, GLfloat z ){ p_glRasterPos3f( x, y, z ); }
	void glRasterPos3fv( const GLfloat *v ){ p_glRasterPos3fv( v ); }
	void glScalef( GLfloat x, GLfloat y, GLfloat z ){ p_glScalef( x, y, z ); }
	void glShadeModel( GLenum mode ){ p_glShadeModel( mode ); }
	void glShaderSource( GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length ){ p_glShaderSource( shader, count, string, length ); }
	void glTexCoord2f( GLfloat s, GLfloat t ){ p_glTexCoord2f( s, t ); }
	void glTexCoord2fv( const GLfloat *v ){ p_glTexCoord2fv( v ); }
	void glTexCoord2i( GLint s, GLint t ){ p_glTexCoord2i( s, t ); }
	void glTexCoordPointer( GLint size, GLenum type, GLsizei stride, const void *pointer ){ p_glTexCoordPointer( size, type, stride, pointer ); }
	void glTexEnvi( GLenum target, GLenum pname, GLint param ){ p_glTexEnvi( target, pname, param ); }
	void glTexImage2D( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels ){ p_glTexImage2D( target, level, internalformat, width, height, border, format, type, pixels ); }
	void glTexParameterf( GLenum target, GLenum pname, GLfloat param ){ p_glTexParameterf( target, pname, param ); }
	void glTexParameteri( GLenum target, GLenum pname, GLint param ){ p_glTexParameteri( target, pname, param ); }
	void glTexSubImage2D( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels ){ p_glTexSubImage2D( target, level, xoffset, yoffset, width, height, format, type, pixels ); }
	void glTranslated( GLdouble x, GLdouble y, GLdouble z ){ p_glTranslated( x, y, z ); }
	void glTranslatef( GLfloat x, GLfloat y, GLfloat z ){ p_glTranslatef( x, y, z ); }
	void glUniform1f( GLint location, GLfloat v0 ){ p_glUniform1f( location, v0 ); }
	void glUniform1i( GLint location, GLint v0 ){ p_glUniform1i( location, v0 ); }
	void glUniformMatrix4fv( GLint location, GLsizei count, GLboolean transpose, const GLfloat* value ){ p_glUniformMatrix4fv( location, count, transpose, value ); }
	void glUniform3f( GLint location, GLfloat v0, GLfloat v1, GLfloat v2 ){ p_glUniform3f( location, v0, v1, v2 ); }
	void glUseProgram( GLuint program ){ p_glUseProgram( program ); }
	void glValidateProgram( GLuint program ){ p_glValidateProgram( program ); }
	void glVertex2f( GLfloat x, GLfloat y ){ p_glVertex2f( x, y ); }
	void glVertex2i( GLint x, GLint y ){ p_glVertex2i( x, y ); }
	void glVertex3f( GLfloat x, GLfloat y, GLfloat z ){ p_glVertex3f( x, y, z ); }
	void glVertex3fv( const GLfloat *v ){ p_glVertex3fv( v ); }
	void glVertexAttribPointer( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer ){ p_glVertexAttribPointer( index, size, type, normalized, stride, pointer ); }
	void glVertexPointer( GLint size, GLenum type, GLsizei stride, const void *pointer ){ p_glVertexPointer( size, type, stride, pointer ); }
	void glViewport( GLint x, GLint y, GLsizei width, GLsizei height ){ p_glViewport( x, y, width, height ); }

private:
	void ( RADIANT_GLAPIENTRY *p_glActiveTexture )( GLenum texture ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glAlphaFunc )( GLenum func, GLfloat ref ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glAttachShader )( GLuint program, GLuint shader ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBegin )( GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBeginQuery )( GLenum target, GLuint id ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBindAttribLocation )( GLuint program, GLuint index, const GLchar *name ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBindTexture )( GLenum target, GLuint texture ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBindBuffer )( GLenum target, GLuint buffer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBufferData )( GLenum target, GLsizeiptr size, const void *data, GLenum usage ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBufferSubData )( GLenum target, GLintptr offset, GLsizeiptr size, const void *data ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGenBuffers )( GLsizei n, GLuint *buffers ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBlendFunc )( GLenum sfactor, GLenum dfactor ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glCallList )( GLuint list ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glCallLists )( GLsizei n, GLenum type, const void *lists ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glClear )( GLbitfield mask ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glClearColor )( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glClientActiveTexture )( GLenum texture ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor3f )( GLfloat red, GLfloat green, GLfloat blue ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor3fv )( const GLfloat *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor3ub )( GLubyte red, GLubyte green, GLubyte blue ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor3ubv )( const GLubyte *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor4f )( GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor4fv )( const GLfloat *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor4ub )( GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColor4ubv )( const GLubyte *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColorMask )( GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColorMaterial )( GLenum face, GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glColorPointer )( GLint size, GLenum type, GLsizei stride, const void *pointer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glCompileShader )( GLuint shader ) = nullptr;
	GLuint ( RADIANT_GLAPIENTRY *p_glCreateProgram )() = nullptr;
	GLuint ( RADIANT_GLAPIENTRY *p_glCreateShader )( GLenum type ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glCullFace )( GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteLists )( GLuint list, GLsizei range ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteProgram )( GLuint program ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteQueries )( GLsizei n, const GLuint *ids ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteShader )( GLuint shader ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteTextures )( GLsizei n, const GLuint *textures ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDepthFunc )( GLenum func ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDepthMask )( GLboolean flag ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDisable )( GLenum cap ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDisableClientState )( GLenum array ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDisableVertexAttribArray )( GLuint index ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDrawArrays )( GLenum mode, GLint first, GLsizei count ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDrawElements )( GLenum mode, GLsizei count, GLenum type, const void *indices ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDrawPixels )( GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEdgeFlagPointer )( GLsizei stride, const void *pointer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEnable )( GLenum cap ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEnableClientState )( GLenum array ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEnableVertexAttribArray )( GLuint index ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEnd )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEndList )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glEndQuery )( GLenum target ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glFogf )( GLenum pname, GLfloat param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glFogfv )( GLenum pname, const GLfloat *params ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glFogi )( GLenum pname, GLint param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glFrontFace )( GLenum mode ) = nullptr;
	GLuint ( RADIANT_GLAPIENTRY *p_glGenLists )( GLsizei range ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGenQueries )( GLsizei n, GLuint *ids ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGenTextures )( GLsizei n, GLuint *textures ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetBooleanv )( GLenum pname, GLboolean *params ) = nullptr;
	GLenum ( RADIANT_GLAPIENTRY *p_glGetError )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetFloatv )( GLenum pname, GLfloat *params ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetIntegerv )( GLenum pname, GLint *params ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetProgramInfoLog )( GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetProgramiv )( GLuint program, GLenum pname, GLint *params ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetQueryObjectuiv )( GLuint id, GLenum pname, GLuint *params ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetShaderInfoLog )( GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGetShaderiv )( GLuint shader, GLenum pname, GLint *params ) = nullptr;
	const GLubyte * ( RADIANT_GLAPIENTRY *p_glGetString )( GLenum name ) = nullptr;
	GLint ( RADIANT_GLAPIENTRY *p_glGetUniformLocation )( GLuint program, const GLchar *name ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glHint )( GLenum target, GLenum mode ) = nullptr;
	GLboolean ( RADIANT_GLAPIENTRY *p_glIsEnabled )( GLenum cap ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glLightfv )( GLenum light, GLenum pname, const GLfloat *params ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glLineStipple )( GLint factor, GLushort pattern ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glLineWidth )( GLfloat width ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glLinkProgram )( GLuint program ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glListBase )( GLuint base ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glLoadIdentity )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glLoadMatrixf )( const GLfloat *m ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glMatrixMode )( GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glMultMatrixf )( const GLfloat *m ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glNewList )( GLuint list, GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glNormal3fv )( const GLfloat *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glNormalPointer )( GLenum type, GLsizei stride, const void *pointer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glOrtho )( GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPixelStorei )( GLenum pname, GLint param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPixelTransferf )( GLenum pname, GLfloat param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPointSize )( GLfloat size ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPolygonMode )( GLenum face, GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPolygonOffset )( GLfloat factor, GLfloat units ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPolygonStipple )( const GLubyte *mask ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPopAttrib )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPopMatrix )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPushAttrib )( GLbitfield mask ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPushClientAttrib )( GLbitfield mask ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPopClientAttrib )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGenFramebuffers )( GLsizei n, GLuint *framebuffers ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteFramebuffers )( GLsizei n, const GLuint *framebuffers ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBindFramebuffer )( GLenum target, GLuint framebuffer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glFramebufferTexture2D )( GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glFramebufferRenderbuffer )( GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer ) = nullptr;
	GLenum ( RADIANT_GLAPIENTRY *p_glCheckFramebufferStatus )( GLenum target ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glGenRenderbuffers )( GLsizei n, GLuint *renderbuffers ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glDeleteRenderbuffers )( GLsizei n, const GLuint *renderbuffers ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBindRenderbuffer )( GLenum target, GLuint renderbuffer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glRenderbufferStorage )( GLenum target, GLenum internalformat, GLsizei width, GLsizei height ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glRenderbufferStorageMultisample )( GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glBlitFramebuffer )( GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glPushMatrix )() = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glRasterPos2f )( GLfloat x, GLfloat y ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glRasterPos2i )( GLint x, GLint y ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glRasterPos3f )( GLfloat x, GLfloat y, GLfloat z ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glRasterPos3fv )( const GLfloat *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glScalef )( GLfloat x, GLfloat y, GLfloat z ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glShadeModel )( GLenum mode ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glShaderSource )( GLuint shader, GLsizei count, const GLchar *const *string, const GLint *length ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexCoord2f )( GLfloat s, GLfloat t ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexCoord2fv )( const GLfloat *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexCoord2i )( GLint s, GLint t ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexCoordPointer )( GLint size, GLenum type, GLsizei stride, const void *pointer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexEnvi )( GLenum target, GLenum pname, GLint param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexImage2D )( GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const void *pixels ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexParameterf )( GLenum target, GLenum pname, GLfloat param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexParameteri )( GLenum target, GLenum pname, GLint param ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTexSubImage2D )( GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTranslated )( GLdouble x, GLdouble y, GLdouble z ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glTranslatef )( GLfloat x, GLfloat y, GLfloat z ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glUniform1f )( GLint location, GLfloat v0 ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glUniform1i )( GLint location, GLint v0 ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glUniformMatrix4fv )( GLint location, GLsizei count, GLboolean transpose, const GLfloat* value ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glUniform3f )( GLint location, GLfloat v0, GLfloat v1, GLfloat v2 ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glUseProgram )( GLuint program ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glValidateProgram )( GLuint program ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glVertex2f )( GLfloat x, GLfloat y ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glVertex2i )( GLint x, GLint y ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glVertex3f )( GLfloat x, GLfloat y, GLfloat z ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glVertex3fv )( const GLfloat *v ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glVertexAttribPointer )( GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glVertexPointer )( GLint size, GLenum type, GLsizei stride, const void *pointer ) = nullptr;
	void ( RADIANT_GLAPIENTRY *p_glViewport )( GLint x, GLint y, GLsizei width, GLsizei height ) = nullptr;
};
