#pragma once

#include <FFGLSDK.h>

namespace knockout
{
/**
    Everything of the host's that InitGL, ProcessOpenGL and DeInitGL touch, put
    back as it was: the fleet's `HostGLState`, saved on the way in and restored
    on every way out, the early failures included.

    FFGL asks for the context back in a default state, and Resolume renders the
    rest of the composition with whatever it finds -- a plugin that leaves
    additive blending on, the host's vertex array unbound or its program
    changed is one that makes the *next* thing drawn look broken, which is
    where the bug report comes from.

    Up to 0.1.0 only ProcessOpenGL was guarded (radar's `SavedGLState`, which
    was vectrix's, lifted from `resolume-scopes`), and not wholly: each draw
    left the program at 0, units 0 and 1 empty rather than holding the host's
    textures, and the read framebuffer at the host FBO. InitGL was not guarded
    at all, and `ffglex::FFGLScreenQuad`'s scoped bindings reset to 0 on exit
    rather than to what was bound, so building the quad left the host's
    vertex array and array buffer at 0 (wetplate, toner and fax leaked exactly
    that).

    It also gives the plugin the state it assumes: no blending, depth test,
    scissor or culling (any of which the host may have left on, and each of
    which turns a pass into something else), every colour channel written,
    texture unit 0 active, and no pixel pack or unpack buffer, with rows
    packed.

    Two texture targets a unit: the passes bind 2D textures (the clip, the
    mask) and buffer textures (the outline and instance tables) on units 0
    and 1, and desktop GL keeps a binding of each on every unit.
*/
struct HostGLState
{
	/// The passes bind units 0 and 1; InitGL and the uploads bind on unit 0,
	/// which this makes active before any of them.
	static constexpr int kUnits = 2;

	GLint viewport[ 4 ]       = {};
	GLfloat clearColour[ 4 ]  = {};
	GLboolean colourMask[ 4 ] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
	GLboolean blend = GL_FALSE, depthTest = GL_FALSE, scissorTest = GL_FALSE, cullFace = GL_FALSE;
	GLboolean programPointSize = GL_FALSE;
	GLint blendSrcRGB = GL_ONE, blendDstRGB = GL_ZERO, blendSrcAlpha = GL_ONE, blendDstAlpha = GL_ZERO;
	GLint blendEquationRGB = GL_FUNC_ADD, blendEquationAlpha = GL_FUNC_ADD;
	GLint program = 0, vertexArray = 0, arrayBuffer = 0, textureBuffer = 0, packBuffer = 0, unpackBuffer = 0;
	GLint drawFramebuffer = 0, readFramebuffer = 0;
	GLint packAlignment = 4, packRowLength = 0, unpackAlignment = 4, unpackRowLength = 0;
	GLint activeTexture = GL_TEXTURE0;
	GLint textures[ kUnits ] = {}, bufferTextures[ kUnits ] = {};

	HostGLState()
	{
		glGetIntegerv( GL_VIEWPORT, viewport );
		//The clear colour is state too, and the mask pass clears with its own.
		glGetFloatv( GL_COLOR_CLEAR_VALUE, clearColour );
		glGetBooleanv( GL_COLOR_WRITEMASK, colourMask );
		blend            = glIsEnabled( GL_BLEND );
		depthTest        = glIsEnabled( GL_DEPTH_TEST );
		scissorTest      = glIsEnabled( GL_SCISSOR_TEST );
		cullFace         = glIsEnabled( GL_CULL_FACE );
		programPointSize = glIsEnabled( GL_PROGRAM_POINT_SIZE );
		glGetIntegerv( GL_BLEND_SRC_RGB, &blendSrcRGB );
		glGetIntegerv( GL_BLEND_DST_RGB, &blendDstRGB );
		glGetIntegerv( GL_BLEND_SRC_ALPHA, &blendSrcAlpha );
		glGetIntegerv( GL_BLEND_DST_ALPHA, &blendDstAlpha );
		//The glyph pass blends with MAX, and the equation is state like the
		//function: a host that found MAX left on would composite its next
		//layer as the brighter of the two.
		glGetIntegerv( GL_BLEND_EQUATION_RGB, &blendEquationRGB );
		glGetIntegerv( GL_BLEND_EQUATION_ALPHA, &blendEquationAlpha );
		glGetIntegerv( GL_CURRENT_PROGRAM, &program );
		glGetIntegerv( GL_VERTEX_ARRAY_BINDING, &vertexArray );
		glGetIntegerv( GL_ARRAY_BUFFER_BINDING, &arrayBuffer );
		glGetIntegerv( GL_TEXTURE_BUFFER, &textureBuffer );
		glGetIntegerv( GL_PIXEL_PACK_BUFFER_BINDING, &packBuffer );
		glGetIntegerv( GL_PIXEL_UNPACK_BUFFER_BINDING, &unpackBuffer );
		glGetIntegerv( GL_DRAW_FRAMEBUFFER_BINDING, &drawFramebuffer );
		glGetIntegerv( GL_READ_FRAMEBUFFER_BINDING, &readFramebuffer );
		glGetIntegerv( GL_PACK_ALIGNMENT, &packAlignment );
		glGetIntegerv( GL_PACK_ROW_LENGTH, &packRowLength );
		glGetIntegerv( GL_UNPACK_ALIGNMENT, &unpackAlignment );
		glGetIntegerv( GL_UNPACK_ROW_LENGTH, &unpackRowLength );
		glGetIntegerv( GL_ACTIVE_TEXTURE, &activeTexture );
		for( int u = 0; u < kUnits; ++u )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
			glGetIntegerv( GL_TEXTURE_BINDING_2D, &textures[ u ] );
			glGetIntegerv( GL_TEXTURE_BINDING_BUFFER, &bufferTextures[ u ] );
		}
		glActiveTexture( GL_TEXTURE0 );

		//FFGL promises the host hands over default state, but these would
		//silently eat or change geometry if one did not.
		glDisable( GL_BLEND );
		glDisable( GL_DEPTH_TEST );
		glDisable( GL_SCISSOR_TEST );
		glDisable( GL_CULL_FACE );
		glColorMask( GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, 0 );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, 0 );
		glPixelStorei( GL_PACK_ROW_LENGTH, 0 );
		glPixelStorei( GL_UNPACK_ROW_LENGTH, 0 );
	}

	~HostGLState()
	{
		for( int u = kUnits - 1; u >= 0; --u )
		{
			glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + u ) );
			//The buffer target cleared first, then the host's 2D texture, then
			//its buffer texture: the browser demo keeps one binding a unit
			//where desktop GL keeps two (demo/wasm/gl_shim.cpp), and this
			//order is right for both.
			glBindTexture( GL_TEXTURE_BUFFER, 0 );
			glBindTexture( GL_TEXTURE_2D, static_cast< GLuint >( textures[ u ] ) );
			if( bufferTextures[ u ] != 0 )
				glBindTexture( GL_TEXTURE_BUFFER, static_cast< GLuint >( bufferTextures[ u ] ) );
		}
		glActiveTexture( static_cast< GLenum >( activeTexture ) );
		glUseProgram( static_cast< GLuint >( program ) );
		glBindVertexArray( static_cast< GLuint >( vertexArray ) );
		glBindBuffer( GL_ARRAY_BUFFER, static_cast< GLuint >( arrayBuffer ) );
		glBindBuffer( GL_TEXTURE_BUFFER, static_cast< GLuint >( textureBuffer ) );
		glBindBuffer( GL_PIXEL_PACK_BUFFER, static_cast< GLuint >( packBuffer ) );
		glBindBuffer( GL_PIXEL_UNPACK_BUFFER, static_cast< GLuint >( unpackBuffer ) );
		glBindFramebuffer( GL_DRAW_FRAMEBUFFER, static_cast< GLuint >( drawFramebuffer ) );
		glBindFramebuffer( GL_READ_FRAMEBUFFER, static_cast< GLuint >( readFramebuffer ) );
		glPixelStorei( GL_PACK_ALIGNMENT, packAlignment );
		glPixelStorei( GL_PACK_ROW_LENGTH, packRowLength );
		glPixelStorei( GL_UNPACK_ALIGNMENT, unpackAlignment );
		glPixelStorei( GL_UNPACK_ROW_LENGTH, unpackRowLength );
		glViewport( viewport[ 0 ], viewport[ 1 ], viewport[ 2 ], viewport[ 3 ] );
		glClearColor( clearColour[ 0 ], clearColour[ 1 ], clearColour[ 2 ], clearColour[ 3 ] );
		glColorMask( colourMask[ 0 ], colourMask[ 1 ], colourMask[ 2 ], colourMask[ 3 ] );
		glBlendFuncSeparate( static_cast< GLenum >( blendSrcRGB ), static_cast< GLenum >( blendDstRGB ),
		                     static_cast< GLenum >( blendSrcAlpha ), static_cast< GLenum >( blendDstAlpha ) );
		glBlendEquationSeparate( static_cast< GLenum >( blendEquationRGB ), static_cast< GLenum >( blendEquationAlpha ) );
		set( GL_BLEND, blend );
		set( GL_DEPTH_TEST, depthTest );
		set( GL_SCISSOR_TEST, scissorTest );
		set( GL_CULL_FACE, cullFace );
		set( GL_PROGRAM_POINT_SIZE, programPointSize );
	}

	HostGLState( const HostGLState& )            = delete;
	HostGLState& operator=( const HostGLState& ) = delete;

private:
	static void set( GLenum cap, GLboolean on )
	{
		if( on )
			glEnable( cap );
		else
			glDisable( cap );
	}
};

/// Bind `texture` to `unit` by hand. Never through an
/// `ffglex::Scoped2DTextureBinding`: it clears to 0 on exit on whichever unit
/// is active then, so interleaved scopes unwind right only for two, and it
/// never puts back what was bound. HostGLState puts back every unit the
/// passes used as it found it.
inline void bindUnit( int unit, GLuint texture )
{
	glActiveTexture( static_cast< GLenum >( GL_TEXTURE0 + unit ) );
	glBindTexture( GL_TEXTURE_2D, texture );
}

/// MAX, for the glyph pass: where two glyphs' quads overlap, the mask is
/// the larger of the two, which is the union of soft shapes (a mask that
/// falls with distance from an outline, maxed, is the same mask of the
/// nearest outline).
inline void setMaxBlend()
{
	glEnable( GL_BLEND );
	glBlendEquation( GL_MAX );
	glBlendFunc( GL_ONE, GL_ONE );
}

} // namespace knockout
