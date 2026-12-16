/*
   Framebuffer of a view in the ImGui editor: the view draws into a multisampled framebuffer, which is
   resolved into a texture framebuffer (the overlay draws there); ImGui shows the texture.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#pragma once

#include "igl.h"

class ViewFBO
{
	GLuint m_msFbo = 0;       ///< multisampled framebuffer, if samples > 0
	GLuint m_msColor = 0;
	GLuint m_msDepth = 0;
	GLuint m_fbo = 0;         ///< resolved framebuffer, colour in m_texture
	GLuint m_texture = 0;
	GLuint m_depth = 0;
	int m_width = 0;
	int m_height = 0;
	int m_samples = -1;
	bool m_hasDepth = false;

	void destroy(){
		GLFunctions& f = gl();
		if ( m_msFbo != 0 ) {
			f.glDeleteFramebuffers( 1, &m_msFbo );
		}
		if ( m_msColor != 0 ) {
			f.glDeleteRenderbuffers( 1, &m_msColor );
		}
		if ( m_msDepth != 0 ) {
			f.glDeleteRenderbuffers( 1, &m_msDepth );
		}
		if ( m_fbo != 0 ) {
			f.glDeleteFramebuffers( 1, &m_fbo );
		}
		if ( m_texture != 0 ) {
			f.glDeleteTextures( 1, &m_texture );
		}
		if ( m_depth != 0 ) {
			f.glDeleteRenderbuffers( 1, &m_depth );
		}
		m_msFbo = m_msColor = m_msDepth = m_fbo = m_texture = m_depth = 0;
	}
	static GLuint renderbuffer( GLenum format, int samples, int width, int height ){
		GLFunctions& f = gl();
		GLuint rb;
		f.glGenRenderbuffers( 1, &rb );
		f.glBindRenderbuffer( GL_RENDERBUFFER, rb );
		if ( samples > 0 ) {
			f.glRenderbufferStorageMultisample( GL_RENDERBUFFER, samples, format, width, height );
		}
		else{
			f.glRenderbufferStorage( GL_RENDERBUFFER, format, width, height );
		}
		f.glBindRenderbuffer( GL_RENDERBUFFER, 0 );
		return rb;
	}
	void create(){
		GLFunctions& f = gl();
		if ( m_samples > 0 ) {
			f.glGenFramebuffers( 1, &m_msFbo );
			f.glBindFramebuffer( GL_FRAMEBUFFER, m_msFbo );
			m_msColor = renderbuffer( GL_RGBA8, m_samples, m_width, m_height );
			f.glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, m_msColor );
			if ( m_hasDepth ) {
				m_msDepth = renderbuffer( GL_DEPTH_COMPONENT24, m_samples, m_width, m_height );
				f.glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_msDepth );
			}
			if ( const GLenum status = f.glCheckFramebufferStatus( GL_FRAMEBUFFER ); status != GL_FRAMEBUFFER_COMPLETE ) {
				globalWarningStream() << "multisampled view framebuffer incomplete (status " << int( status )
									  << ", " << m_samples << " samples), drawing without multisampling\n";
				f.glDeleteFramebuffers( 1, &m_msFbo );
				f.glDeleteRenderbuffers( 1, &m_msColor );
				if ( m_msDepth != 0 ) {
					f.glDeleteRenderbuffers( 1, &m_msDepth );
				}
				m_msFbo = m_msColor = m_msDepth = 0;
			}
		}

		f.glGenTextures( 1, &m_texture );
		f.glBindTexture( GL_TEXTURE_2D, m_texture );
		f.glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST );
		f.glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST );
		f.glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE );
		f.glTexParameteri( GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE );
		f.glTexImage2D( GL_TEXTURE_2D, 0, GL_RGBA8, m_width, m_height, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr );
		f.glBindTexture( GL_TEXTURE_2D, 0 );

		f.glGenFramebuffers( 1, &m_fbo );
		f.glBindFramebuffer( GL_FRAMEBUFFER, m_fbo );
		f.glFramebufferTexture2D( GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_texture, 0 );
		if ( m_hasDepth ) {
			m_depth = renderbuffer( GL_DEPTH_COMPONENT24, 0, m_width, m_height );
			f.glFramebufferRenderbuffer( GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_depth );
		}
		ASSERT_MESSAGE( f.glCheckFramebufferStatus( GL_FRAMEBUFFER ) == GL_FRAMEBUFFER_COMPLETE, "view framebuffer incomplete" );
		f.glBindFramebuffer( GL_FRAMEBUFFER, 0 );
	}
public:
	ViewFBO() = default;
	ViewFBO( const ViewFBO& ) = delete;
	ViewFBO& operator=( const ViewFBO& ) = delete;
	~ViewFBO(){
		// the GL context may be gone at exit: call release() while it exists
	}

	/// (Re)creates the buffers if the size, samples or depth changed. Returns true if they were recreated.
	bool ensure( int width, int height, int samples, bool hasDepth ){
		if ( width == m_width && height == m_height && samples == m_samples && hasDepth == m_hasDepth && m_fbo != 0 ) {
			return false;
		}
		destroy();
		m_width = width;
		m_height = height;
		m_samples = samples;
		m_hasDepth = hasDepth;
		create();
		return true;
	}
	/// the requested samples, limited to what the GL supports (as QOpenGLFramebufferObject does)
	static int supportedSamples( int samples ){
		static GLint maxSamples = -1;
		if ( maxSamples < 0 ) {
			gl().glGetIntegerv( GL_MAX_SAMPLES, &maxSamples );
		}
		return std::max( 0, std::min( samples, int( maxSamples ) ) );
	}
	/// frees the GL objects (GL context current)
	void release(){
		destroy();
		m_width = m_height = 0;
		m_samples = -1;
	}

	/// binds the framebuffer the scene is drawn into
	void bindScene(){
		GLFunctions& f = gl();
		if ( m_msFbo != 0 ) {
			f.glBindFramebuffer( GL_FRAMEBUFFER, m_msFbo );
			f.glEnable( GL_MULTISAMPLE );
		}
		else {
			f.glBindFramebuffer( GL_FRAMEBUFFER, m_fbo );
			f.glDisable( GL_MULTISAMPLE );
		}
	}
	/// resolves the scene into the texture and binds its framebuffer, for the overlay
	void resolve(){
		GLFunctions& f = gl();
		if ( m_msFbo != 0 ) {
			f.glBindFramebuffer( GL_READ_FRAMEBUFFER, m_msFbo );
			f.glBindFramebuffer( GL_DRAW_FRAMEBUFFER, m_fbo );
			f.glBlitFramebuffer( 0, 0, m_width, m_height, 0, 0, m_width, m_height, GL_COLOR_BUFFER_BIT, GL_NEAREST );
		}
		f.glBindFramebuffer( GL_FRAMEBUFFER, m_fbo );
		f.glDisable( GL_MULTISAMPLE );
	}
	/// back to the window's framebuffer. ImGui blends the texture by its alpha, where the view code leaves 0 and the
	/// alpha of textures: it is made opaque, else the window's colour replaces the view's background.
	void unbind(){
		GLFunctions& f = gl();
		f.glDisable( GL_SCISSOR_TEST );
		f.glColorMask( GL_FALSE, GL_FALSE, GL_FALSE, GL_TRUE );
		f.glClearColor( 0, 0, 0, 1 );
		f.glClear( GL_COLOR_BUFFER_BIT );
		f.glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
		f.glBindFramebuffer( GL_FRAMEBUFFER, 0 );
	}
	GLuint texture() const {
		return m_texture;
	}
};
