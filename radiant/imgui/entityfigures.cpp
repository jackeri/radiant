/*
   Simple models of the entity classes for the entity browser and the 3D view. Each is built from boxes, cylinders, cones and
   balls, in game units, facing +X; the browser's pictures are drawn by a small depth-buffered rasteriser. c_figures is searched for the
   longest name the class begins with, so "weapon_" is any weapon without a model of its own.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "entityfigures.h"

#include "commands.h"
#include "ientity.h"
#include "importexport.h"
#include "mainframe.h"
#include "toggleitem.h"
#include "preferencesystem.h"
#include "stringio.h"

#include "math/vector.h"

#include <algorithm>
#include <array>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <string>
#include <unordered_map>

namespace
{

typedef std::uint32_t Colour; ///< 0xRRGGBB

constexpr Colour c_gunmetal = 0x4a4f57, c_steel = 0x9aa1a9, c_wood = 0x9a6535, c_darkWood = 0x6a4526, c_olive = 0x6b7242, c_skin = 0xdcae8c,
                 c_red = 0xc8362c, c_blue = 0x3a6cc8, c_yellow = 0xe6b834, c_orange = 0xe87a24, c_white = 0xececec, c_grey = 0xa0a0a0,
                 c_dark = 0x2c2e33, c_green = 0x44a855, c_sky = 0x8cc4ee, c_paper = 0xe9dcb8, c_purple = 0x9a5cc8;

enum { X, Y, Z };

class Figure
{
	int m_axis = -1;
	float m_sin = 0, m_cos = 1;
	Vector3 m_pivot{ 0, 0, 0 };

	Vector3 turned( Vector3 p ) const {
		if ( m_axis < 0 )
			return p;
		p -= m_pivot;
		const int a = ( m_axis + 1 ) % 3, b = ( m_axis + 2 ) % 3;
		const float u = p[a], v = p[b];
		p[a] = u * m_cos - v * m_sin;
		p[b] = u * m_sin + v * m_cos;
		return p + m_pivot;
	}
public:
	struct Triangle
	{
		Vector3 points[3];
		Colour colour;
	};
	std::vector<Triangle> m_triangles;
	float m_yaw = -40; ///< the side it is seen from: 0 the front, -90 its right side

	/// the following shapes are turned around the axis through \p pivot
	void turn( int axis, float degrees, const Vector3& pivot = Vector3( 0, 0, 0 ) ){
		m_axis = axis;
		m_sin = std::sin( degrees * 3.14159265f / 180 );
		m_cos = std::cos( degrees * 3.14159265f / 180 );
		m_pivot = pivot;
	}
	void straight(){
		m_axis = -1;
	}

	/// counterclockwise seen from outside
	void triangle( const Vector3& a, const Vector3& b, const Vector3& c, Colour colour ){
		m_triangles.push_back( { { turned( a ), turned( b ), turned( c ) }, colour } );
	}
	void quad( const Vector3& a, const Vector3& b, const Vector3& c, const Vector3& d, Colour colour ){
		triangle( a, b, c, colour );
		triangle( a, c, d, colour );
	}
	/// centre and half sizes
	void box( const Vector3& o, const Vector3& h, Colour colour ){
		for ( int axis = 0; axis < 3; ++axis ) {
			for ( const int sign : { -1, 1 } ) {
				Vector3 n( 0, 0, 0 ), u( 0, 0, 0 ), v( 0, 0, 0 );
				n[axis] = h[axis] * sign;
				u[( axis + 1 ) % 3] = h[( axis + 1 ) % 3] * sign;
				v[( axis + 2 ) % 3] = h[( axis + 2 ) % 3];
				quad( o + n - u - v, o + n + u - v, o + n + u + v, o + n - u + v, colour );
			}
		}
	}
	/// along \p axis, half length \p h; \p end: radius at the positive end (0: a cone)
	void cylinder( int axis, const Vector3& o, float radius, float h, Colour colour, float end = -1, int sides = 14 ){
		if ( end < 0 )
			end = radius;
		const auto ring = [&]( int i, float r, float offset ){
			const float angle = i * 2 * 3.14159265f / sides;
			Vector3 p = o;
			p[axis] += offset;
			p[( axis + 1 ) % 3] += r * std::cos( angle );
			p[( axis + 2 ) % 3] += r * std::sin( angle );
			return p;
		};
		Vector3 low = o, high = o;
		low[axis] -= h;
		high[axis] += h;
		for ( int i = 0; i < sides; ++i ) {
			quad( ring( i, radius, -h ), ring( i + 1, radius, -h ), ring( i + 1, end, h ), ring( i, end, h ), colour );
			triangle( low, ring( i + 1, radius, -h ), ring( i, radius, -h ), colour );
			triangle( high, ring( i, end, h ), ring( i + 1, end, h ), colour );
		}
	}
	void ball( const Vector3& o, const Vector3& r, Colour colour ){
		constexpr int rows = 8, sides = 14;
		const auto point = [&]( int row, int i ){
			const float polar = row * 3.14159265f / rows, angle = i * 2 * 3.14159265f / sides;
			return o + Vector3( r[0] * std::sin( polar ) * std::cos( angle ), r[1] * std::sin( polar ) * std::sin( angle ), -r[2] * std::cos( polar ) );
		};
		for ( int row = 0; row < rows; ++row )
			for ( int i = 0; i < sides; ++i )
				quad( point( row, i ), point( row, i + 1 ), point( row + 1, i + 1 ), point( row + 1, i ), colour );
	}
	void ball( const Vector3& o, float r, Colour colour ){
		ball( o, Vector3( r, r, r ), colour );
	}
};

typedef Vector3 V;

// ---- parts ---------------------------------------------------------------------------------------------

/// a flat cross on the +X side of something at \p x
void cross( Figure& f, const V& o, float size, Colour colour ){
	f.box( o, V( .4f, size, size * .34f ), colour );
	f.box( o, V( .4f, size * .34f, size ), colour );
}

void person( Figure& f, Colour uniform ){
	f.m_yaw = -30;
	for ( const float side : { -1.f, 1.f } ) {
		f.box( V( 0, side * 4.5f, -10 ), V( 3.2f, 3, 12 ), c_olive );
		f.box( V( 1.5f, side * 4.5f, -22.5f ), V( 5, 3, 1.8f ), c_dark );
		f.box( V( 1, side * 11.5f, 12 ), V( 2.8f, 2.4f, 10 ), uniform );
		f.ball( V( 1, side * 11.5f, 1 ), 2.6f, c_skin );
	}
	f.box( V( 0, 0, 12 ), V( 5, 9, 11 ), uniform );
	f.box( V( 0, 0, 2.5f ), V( 5.4f, 9.3f, 1.4f ), c_dark );
	f.cylinder( Z, V( 0, 0, 25 ), 2.5f, 3, c_skin );
	f.ball( V( .5f, 0, 32 ), V( 5, 4.6f, 6 ), c_skin );
	f.cylinder( Z, V( 0, 0, 36 ), 7, 2.2f, uniform, 5 );
	f.ball( V( 0, 0, 38 ), V( 5.6f, 5.6f, 3.6f ), uniform );
}

enum Magazine { eNone, eBelow, eSide, eCurved, eBelt };

/// a long gun pointing to +X
void gun( Figure& f, float barrel, Colour stock, Magazine magazine, float magazineLength = 4 ){
	f.m_yaw = -68;
	f.box( V( 0, 0, 0 ), V( 5, 1.1f, 1.6f ), c_gunmetal );
	f.box( V( 7.5f, 0, -.4f ), V( 4, 1.2f, 1.2f ), stock );
	f.cylinder( X, V( 5 + barrel / 2, 0, .6f ), .65f, barrel / 2, c_gunmetal );
	f.box( V( 4 + barrel, 0, 1.8f ), V( .3f, .3f, .8f ), c_gunmetal );
	f.turn( Y, -12, V( -5, 0, 0 ) );
	f.box( V( -10, 0, -.6f ), V( 5.4f, 1, 1.8f ), stock );
	f.turn( Y, 20, V( -3, 0, -1 ) );
	f.box( V( -3, 0, -3.4f ), V( 1.1f, .9f, 2.4f ), stock );
	f.straight();
	if ( magazine == eBelow )
		f.box( V( 2.6f, 0, -1.6f - magazineLength / 2 ), V( 1, .7f, magazineLength / 2 ), c_dark );
	else if ( magazine == eSide )
		f.box( V( 2.6f, -1.1f - magazineLength / 2, 0 ), V( 1, magazineLength / 2, .8f ), c_dark );
	else if ( magazine == eCurved ) {
		f.turn( Y, -16, V( 2.6f, 0, -1 ) );
		f.box( V( 2.6f, 0, -1.6f - magazineLength / 2 ), V( 1.1f, .7f, magazineLength / 2 ), c_dark );
		f.straight();
	}
	else if ( magazine == eBelt )
		f.cylinder( Y, V( 2.5f, -1.5f, -2.8f ), 2.6f, 1.6f, c_olive );
}

void pistol( Figure& f, float barrel, Colour grip ){
	f.m_yaw = -68;
	f.box( V( 0, 0, 1.6f ), V( 5, 1, 1.3f ), c_gunmetal );
	f.cylinder( X, V( 5 + barrel / 2, 0, 1.8f ), .7f, barrel / 2, c_steel );
	f.box( V( 1, 0, -.2f ), V( 2.4f, .9f, .6f ), c_gunmetal );
	f.turn( Y, 16, V( -3.4f, 0, 0 ) );
	f.box( V( -3.4f, 0, -3.2f ), V( 1.5f, 1.1f, 3.6f ), grip );
	f.straight();
	f.box( V( 1.6f, 0, -2.2f ), V( .3f, .4f, 1.3f ), c_gunmetal );
}

void rifle( Figure& f, float barrel = 13 ){
	gun( f, barrel, c_wood, eNone );
	f.cylinder( Y, V( -1.5f, -2, 1 ), .4f, 1.2f, c_steel );
}

void crate( Figure& f, float h, float z, Colour wood = c_wood, Colour frame = c_darkWood ){
	const float b = h * .12f;
	f.box( V( 0, 0, z ), V( h * .94f, h * .94f, h * .94f ), wood );
	for ( const float s : { -1.f, 1.f } )
		for ( const float t : { -1.f, 1.f } ) {
			f.box( V( 0, s * ( h - b ), z + t * ( h - b ) ), V( h, b, b ), frame );
			f.box( V( s * ( h - b ), 0, z + t * ( h - b ) ), V( b, h, b ), frame );
			f.box( V( s * ( h - b ), t * ( h - b ), z ), V( b, b, h ), frame );
		}
}

void chair( Figure& f, float back, bool arms, bool soft ){
	const Colour seat = soft ? c_red : c_wood;
	for ( const float s : { -1.f, 1.f } )
		for ( const float t : { -1.f, 1.f } )
			f.box( V( s * 6, t * 6, 6 ), V( 1, 1, 6 ), c_darkWood );
	f.box( V( 0, 0, 13 ), V( 7.6f, 7.6f, soft ? 2.2f : 1.2f ), seat );
	f.box( V( -6.6f, 0, 14 + back / 2 ), V( 1.1f, 7.4f, back / 2 ), seat );
	if ( arms )
		for ( const float s : { -1.f, 1.f } ) {
			f.box( V( 0, s * 7.6f, 20 ), V( 7, 1.1f, 1 ), c_darkWood );
			f.box( V( 5.6f, s * 7.6f, 16.5f ), V( 1, 1, 3.5f ), c_darkWood );
		}
}

void healthBox( Figure& f, float h ){
	f.m_yaw = -35;
	f.box( V( 0, 0, 0 ), V( h * .55f, h, h * .75f ), c_white );
	f.box( V( 0, 0, h * .78f ), V( h * .12f, h * .35f, h * .1f ), c_dark );
	cross( f, V( h * .56f, 0, 0 ), h * .5f, c_red );
}

void flag( Figure& f, float bottom, float height, Colour cloth, float width = .16f ){
	f.m_yaw = -70;
	f.cylinder( Z, V( 0, 0, bottom + height / 2 ), height * .022f, height / 2, c_steel );
	f.ball( V( 0, 0, bottom + height ), height * .04f, c_yellow );
	f.cylinder( Z, V( 0, 0, bottom + height * .02f ), height * .12f, height * .02f, c_gunmetal );
	const float w = height * width, top = bottom + height * .8f;
	for ( int i = 0; i < 3; ++i ) // a wave
		f.box( V( w * ( i * .95f + .5f ), ( i % 2 ) * height * .02f, top - i * height * .012f ), V( w / 2, height * .01f, height * .15f ), cloth );
}

void clock( Figure& f ){
	f.m_yaw = -25;
	f.cylinder( X, V( 0, 0, 0 ), 8, 1.6f, c_darkWood );
	f.cylinder( X, V( .5f, 0, 0 ), 7, 1.5f, c_white );
	f.box( V( 2.2f, 0, 2.2f ), V( .25f, .5f, 2.8f ), c_dark );
	f.box( V( 2.2f, 2, 0 ), V( .25f, 2.4f, .5f ), c_red );
	for ( int i = 0; i < 12; ++i ) {
		f.turn( X, i * 30.f );
		f.box( V( 2.1f, 0, 6 ), V( .2f, .3f, .7f ), c_dark );
	}
	f.straight();
}

void target( Figure& f ){
	f.m_yaw = -25;
	const Colour colours[] = { c_red, c_white, c_red, c_white, c_red };
	for ( int i = 0; i < 5; ++i )
		f.cylinder( X, V( i * .3f, 0, 0 ), 8 - i * 1.6f, .8f, colours[i], -1, 24 );
}

void puffs( Figure& f, Colour colour, float size ){
	for ( const auto& [x, y, z, r] : { std::array{ 0.f, 0.f, 0.f, .5f }, { .1f, .5f, .12f, .38f }, { 0.f, -.5f, .05f, .36f }, { .1f, .2f, .45f, .36f }, { -.1f, -.22f, .4f, .33f }, { .35f, 0.f, -.1f, .34f } } )
		f.ball( V( x, y, z ) * size, r * size, colour );
}

/// cones pointing out of a ball, in three planes
void burst( Figure& f, float size, Colour core, Colour rays, int count ){
	f.m_yaw = 0;
	f.ball( V( 0, 0, 0 ), size * .4f, core );
	for ( const int axis : { X, Y, Z } )
		for ( int i = 0; i < count; ++i ) {
			f.turn( axis, i * 360.f / count );
			V centre( 0, 0, 0 );
			const int along = axis == Z ? X : Z;
			centre[along] = size * ( i % 2 ? .6f : .7f );
			f.cylinder( along, centre, size * .16f, size * ( i % 2 ? .22f : .32f ), rays, 0, 6 );
		}
	f.straight();
}

void flame( Figure& f, float z, float size ){
	f.ball( V( 0, 0, z + size * .3f ), V( size * .34f, size * .34f, size * .3f ), c_orange );
	f.cylinder( Z, V( 0, 0, z + size * .72f ), size * .32f, size * .36f, c_orange, 0 );
	f.cylinder( Z, V( size * .2f, 0, z + size * .45f ), size * .2f, size * .32f, c_yellow, 0 );
	f.cylinder( Z, V( -size * .05f, size * .28f, z + size * .5f ), size * .14f, size * .3f, c_red, 0 );
	f.cylinder( Z, V( -size * .05f, -size * .28f, z + size * .45f ), size * .14f, size * .28f, c_red, 0 );
}

/// three bars through a point
void marker( Figure& f, float size, Colour colour, bool solid ){
	const float b = size * .12f;
	f.box( V( 0, 0, 0 ), V( size, b, b ), colour );
	f.box( V( 0, 0, 0 ), V( b, size, b ), colour );
	f.box( V( 0, 0, 0 ), V( b, b, size ), colour );
	if ( solid )
		f.ball( V( 0, 0, 0 ), size * .45f, c_yellow );
}

void camera( Figure& f, bool tripod, Colour body ){
	f.m_yaw = -55;
	f.box( V( 0, 0, 0 ), V( 6, 3, 4 ), body );
	f.cylinder( X, V( 8, 0, 0 ), 2, 2, c_dark, 3 );
	f.cylinder( X, V( 10.1f, 0, 0 ), 2.4f, .2f, c_sky );
	f.cylinder( Y, V( -2.5f, 0, 6.5f ), 3, 1, c_dark );
	f.cylinder( Y, V( 3.5f, 0, 6.5f ), 3, 1, c_dark );
	if ( tripod )
		for ( int i = 0; i < 3; ++i ) {
			f.turn( Z, i * 120.f + 60 );
			f.quad( V( 0, -.5f, -4 ), V( 8, -.5f, -22 ), V( 8, .5f, -22 ), V( 0, .5f, -4 ), c_steel );
			f.quad( V( 0, .5f, -4 ), V( 8, .5f, -22 ), V( 8, -.5f, -22 ), V( 0, -.5f, -4 ), c_steel );
			f.quad( V( 0, -.5f, -4 ), V( -1, -.5f, -4 ), V( 7, -.5f, -22 ), V( 8, -.5f, -22 ), c_steel );
			f.quad( V( 0, .5f, -4 ), V( 8, .5f, -22 ), V( 7, .5f, -22 ), V( -1, .5f, -4 ), c_steel );
		}
	f.straight();
}

void bulb( Figure& f, float size, Colour glass ){
	f.ball( V( 0, 0, size * .25f ), V( size * .62f, size * .62f, size * .68f ), glass );
	f.cylinder( Z, V( 0, 0, -size * .5f ), size * .28f, size * .2f, glass, size * .48f );
	f.cylinder( Z, V( 0, 0, -size * .82f ), size * .3f, size * .16f, c_steel );
	f.cylinder( Z, V( 0, 0, -size * 1.02f ), size * .14f, size * .06f, c_dark );
}

void paper( Figure& f, Colour text ){
	f.m_yaw = -25;
	f.box( V( 0, 0, 0 ), V( .5f, 6, 7.5f ), c_paper );
	f.cylinder( Y, V( 0, 0, 7.5f ), 1.3f, 6.6f, c_wood );
	f.cylinder( Y, V( 0, 0, -7.5f ), 1.3f, 6.6f, c_wood );
	for ( int i = 0; i < 5; ++i )
		f.box( V( .6f, i % 2 ? -.8f : 0, 4.6f - i * 2.2f ), V( .1f, i % 2 ? 3.4f : 4.4f, .5f ), text );
}

void tube( Figure& f, Colour projectile, float radius ){
	f.m_yaw = -60;
	f.box( V( -6, 0, -9 ), V( 7, 6, 2 ), c_gunmetal );
	f.box( V( -6, 0, -5 ), V( 2, 4, 4 ), c_gunmetal );
	f.turn( Y, -18 );
	f.cylinder( X, V( -2, 0, 0 ), radius, 9, c_olive );
	f.cylinder( X, V( 9, 0, 0 ), radius * .7f, 3, projectile );
	f.cylinder( X, V( 14, 0, 0 ), radius * .7f, 2.2f, projectile, 0 );
	f.straight();
}

void ring( Figure& f, float radius, float z, Colour colour ){
	for ( int i = 0; i < 16; ++i ) {
		f.turn( Z, i * 22.5f );
		f.box( V( radius, 0, z ), V( radius * .09f, radius * .21f, radius * .07f ), colour );
	}
	f.straight();
}

void teleporter( Figure& f ){
	f.cylinder( Z, V( 0, 0, -6 ), 9, 1, c_gunmetal );
	ring( f, 7, -4, c_sky );
	ring( f, 6, 0, c_blue );
	ring( f, 5, 4, c_purple );
}

void ammoBox( Figure& f, float y ){
	f.box( V( 0, y, 0 ), V( 7, 4, 5 ), c_olive );
	f.box( V( 0, y, 5.4f ), V( 7.3f, 4.3f, .8f ), c_olive );
	f.box( V( 0, y, 7.2f ), V( 2.6f, .6f, .5f ), c_dark );
	f.box( V( 0, y - 4.1f, 0 ), V( 4.4f, .2f, 1.4f ), c_yellow );
}

void eye( Figure& f, int count ){
	f.m_yaw = -20;
	for ( int i = 0; i < count; ++i ) {
		const float z = count == 1 ? 0 : 5.5f - i * 11;
		f.ball( V( 0, 0, z ), V( 4, 9, 5 ), c_white );
		f.cylinder( X, V( 3.3f, 0, z ), 3, .9f, c_blue );
		f.cylinder( X, V( 3.8f, 0, z ), 1.5f, .8f, c_dark );
	}
}

void cabinet( Figure& f, Colour body ){
	f.m_yaw = -30;
	f.box( V( 0, 0, 30 ), V( 12, 18, 30 ), body );
	f.box( V( 12.3f, 0, 30 ), V( .4f, .4f, 28 ), c_dark );
	for ( const float s : { -1.f, 1.f } )
		f.box( V( 12.8f, s * 2.4f, 28 ), V( .8f, .6f, 3 ), c_steel );
}

void post( Figure& f, bool two ){
	f.m_yaw = -65;
	f.cylinder( Z, V( 0, 0, -1 ), .9f, 9, c_darkWood );
	for ( int i = 0; i <= int( two ); ++i ) {
		const float z = 5 - i * 5, s = i ? -1 : 1;
		f.box( V( s * 1.5f, -1.2f, z ), V( 5, .6f, 1.8f ), c_wood );
		f.triangle( V( s * 6.5f, -1.8f, z + s * 1.8f ), V( s * 6.5f, -1.8f, z - s * 1.8f ), V( s * 9, -1.8f, z ), c_wood );
	}
}

// ---- the classes ---------------------------------------------------------------------------------------

struct NamedFigure
{
	const char* name; ///< the beginning of the class names
	void ( *build )( Figure& f );
};

const NamedFigure c_figures[] = {
	{ "_skybox", []( Figure& f ){ f.ball( V( 0, 0, -2 ), V( 8, 8, 8 ), c_sky ); f.ball( V( 6, -2, 0 ), V( 2.6f, 4, 2 ), c_white ); f.ball( V( 6, -4.5f, -1 ), V( 2, 2.6f, 1.6f ), c_white ); } },
	{ "corona", []( Figure& f ){ burst( f, 8, c_white, c_yellow, 12 ); } },
	{ "dlight", []( Figure& f ){ bulb( f, 8, c_yellow ); for ( int i = 0; i < 5; ++i ) { f.turn( Y, -80 + i * 40.f, V( 0, 0, 2 ) ); f.box( V( 0, 0, 12.5f ), V( .7f, .7f, 2.4f ), c_orange ); } f.m_yaw = -80; } },
	{ "light", []( Figure& f ){ bulb( f, 8, c_yellow ); } },
	{ "lightJunior", []( Figure& f ){ bulb( f, 8, 0x8fe0a0 ); } },
	{ "func_timer", clock },

	{ "info_", []( Figure& f ){ marker( f, 8, c_green, false ); } },
	{ "info_notnull", []( Figure& f ){ marker( f, 8, c_green, true ); } },
	{ "info_limbo_camera", []( Figure& f ){ camera( f, false, c_red ); } },
	{ "info_player_", []( Figure& f ){ person( f, c_green ); } },
	{ "info_player_intermission", []( Figure& f ){ camera( f, true, c_gunmetal ); } },
	{ "info_train_spline_main", []( Figure& f ){
		for ( int i = -2; i <= 2; ++i )
			f.box( V( i * 4.f, 0, -1.5f ), V( 1, 7, .8f ), c_darkWood );
		for ( const float s : { -1.f, 1.f } )
			f.box( V( 0, s * 4.5f, 0 ), V( 10, .6f, .9f ), c_steel );
	} },
	{ "info_train_spline_control", []( Figure& f ){
		f.turn( Y, -25 );
		f.cylinder( X, V( 0, 0, 0 ), .6f, 10, c_steel );
		f.ball( V( 10, 0, 0 ), 2.6f, c_purple );
		f.ball( V( -10, 0, 0 ), 2.6f, c_purple );
		f.box( V( 0, 0, 0 ), V( 2, 2, 2 ), c_yellow );
		f.m_yaw = -70;
	} },

	{ "misc_", []( Figure& f ){ f.cylinder( Z, V( 0, 0, -7 ), 8, 2, c_grey ); f.box( V( 0, 0, 0 ), V( 4, 4, 5 ), c_orange ); f.ball( V( 0, 0, 8 ), 4, c_blue ); } },
	{ "misc_beam", []( Figure& f ){
		f.m_yaw = -75;
		for ( const float s : { -1.f, 1.f } ) {
			f.cylinder( Z, V( s * 9, 0, -3 ), 1.6f, 5, c_gunmetal );
			f.ball( V( s * 9, 0, 3.6f ), 2.4f, c_steel );
		}
		for ( int i = 0; i < 4; ++i ) {
			f.turn( Y, i % 2 ? 35.f : -35.f, V( -5.2f + i * 3.5f, 0, 3.6f ) );
			f.box( V( -5.2f + i * 3.5f, 0, 3.6f ), V( 2.2f, .5f, .5f ), c_sky );
		}
		f.straight();
	} },
	{ "misc_cabinet_health", []( Figure& f ){ cabinet( f, c_white ); cross( f, V( 12.6f, 0, 46 ), 7, c_red ); } },
	{ "misc_cabinet_supply", []( Figure& f ){
		cabinet( f, c_olive );
		for ( int i = -1; i <= 1; ++i ) {
			f.cylinder( Z, V( 13, i * 4.f, 44 ), 1.4f, 4, c_yellow );
			f.cylinder( Z, V( 13, i * 4.f, 50 ), 1.4f, 2, c_orange, 0 );
		}
	} },
	{ "misc_commandmap_marker", []( Figure& f ){
		f.box( V( 0, 0, 0 ), V( 10, 10, .6f ), c_paper );
		f.box( V( -2, 2, .7f ), V( 6, 1, .1f ), c_blue );
		f.box( V( 3, -4, .7f ), V( 1, 4, .1f ), c_green );
		f.cylinder( Z, V( 2, 2, 5 ), .3f, 4.5f, c_red, 3 );
		f.ball( V( 2, 2, 11 ), 3.6f, c_red );
	} },
	{ "misc_mg42", []( Figure& f ){
		gun( f, 14, c_darkWood, eBelt );
		f.cylinder( Z, V( 2, 0, -5 ), 1, 4, c_gunmetal );
		for ( int i = 0; i < 3; ++i ) {
			f.turn( Z, i * 120.f + 60, V( 2, 0, 0 ) );
			f.quad( V( 2, -.7f, -8 ), V( 10, -.7f, -18 ), V( 10, .7f, -18 ), V( 2, .7f, -8 ), c_gunmetal );
			f.quad( V( 2, .7f, -8.1f ), V( 10, .7f, -18.1f ), V( 10, -.7f, -18.1f ), V( 2, -.7f, -8.1f ), c_gunmetal );
			f.quad( V( 2, -.7f, -8 ), V( .8f, -.7f, -8 ), V( 8.8f, -.7f, -18 ), V( 10, -.7f, -18 ), c_gunmetal );
			f.quad( V( 2, .7f, -8 ), V( 10, .7f, -18 ), V( 8.8f, .7f, -18 ), V( .8f, .7f, -8 ), c_gunmetal );
		}
		f.straight();
	} },
	{ "misc_vis_dummy", []( Figure& f ){ eye( f, 1 ); } },
	{ "misc_vis_dummy_multiple", []( Figure& f ){ eye( f, 2 ); } },
	{ "misc_spawner", []( Figure& f ){ crate( f, 8, 0 ); for ( int axis : { Y, Z } ) f.box( V( 8.4f, 0, 0 ), V( .6f, axis == Y ? 5 : 1.5f, axis == Z ? 5 : 1.5f ), c_green ); f.m_yaw = -30; } },
	{ "misc_firetrails", []( Figure& f ){ f.m_yaw = -75; f.cylinder( X, V( 7, 0, 0 ), 5, 6, c_steel, 4 ); f.cylinder( X, V( -4, 0, 0 ), 1, 5, c_orange, 4.6f ); f.cylinder( X, V( -9, 0, 0 ), .1f, 6, c_yellow, 2.6f ); } },
	{ "misc_landmine", []( Figure& f ){ f.cylinder( Z, V( 0, 0, 0 ), 9, 2, c_olive ); f.cylinder( Z, V( 0, 0, 2.6f ), 6.4f, .8f, c_gunmetal ); f.cylinder( Z, V( 0, 0, 4.4f ), 1.6f, 1.4f, c_red ); } },
	{ "misc_portal_surface", []( Figure& f ){ f.m_yaw = -35; f.box( V( 0, 0, 0 ), V( 1, 7, 9 ), c_gunmetal ); f.box( V( .4f, 0, 0 ), V( 1, 5.6f, 7.6f ), c_sky ); f.box( V( 1.2f, -2, 3 ), V( .3f, 2, .5f ), c_white ); } },
	{ "misc_portal_camera", []( Figure& f ){ camera( f, false, c_blue ); } },
	{ "misc_teleporter", teleporter },

	{ "path_", []( Figure& f ){ post( f, false ); } },
	{ "path_corner_2", []( Figure& f ){ post( f, true ); } },

	{ "props_", []( Figure& f ){ crate( f, 16, 0 ); } },
	{ "props_box_", []( Figure& f ){ f.box( V( 0, 0, 0 ), V( 16, 16, 16 ), 0xc09a62 ); f.box( V( 0, 0, 0 ), V( 16.2f, 3, 16.2f ), 0xe2cc98 ); } },
	{ "props_chair", []( Figure& f ){ chair( f, 18, false, false ); } },
	{ "props_chair_side", []( Figure& f ){ chair( f, 14, false, true ); } },
	{ "props_chair_hiback", []( Figure& f ){ chair( f, 28, false, false ); } },
	{ "props_chair_chat", []( Figure& f ){ chair( f, 16, false, true ); } },
	{ "props_chair_chatarm", []( Figure& f ){ chair( f, 16, true, true ); } },
	{ "props_skyportal", []( Figure& f ){ f.m_yaw = -35; f.box( V( 0, 0, 0 ), V( 1, 10, 8 ), c_gunmetal ); f.box( V( .5f, 0, 0 ), V( 1, 8.8f, 6.8f ), c_sky ); f.ball( V( 1.6f, 1, 1 ), V( 1, 3.4f, 1.8f ), c_white ); f.ball( V( 1.6f, -2, 0 ), V( 1, 2.8f, 1.5f ), c_white ); } },
	{ "props_smokedust", []( Figure& f ){ puffs( f, 0x8c8a86, 9 ); } },
	{ "props_dust", []( Figure& f ){ puffs( f, 0xcdb890, 8 ); } },
	{ "props_gunsparks", []( Figure& f ){ burst( f, 8, c_white, c_yellow, 7 ); } },
	{ "props_flamebarrel", []( Figure& f ){ f.cylinder( Z, V( 0, 0, 15 ), 11, 15, c_gunmetal ); for ( const float z : { 1.f, 10.f, 20.f, 29.f } ) f.cylinder( Z, V( 0, 0, z ), 11.8f, 1, c_steel ); flame( f, 28, 18 ); } },

	{ "script_", []( Figure& f ){ paper( f, c_purple ); } },

	{ "shooter_", []( Figure& f ){ tube( f, c_red, 3.4f ); } },
	{ "shooter_grenade", []( Figure& f ){ tube( f, c_green, 4.4f ); } },
	{ "shooter_mortar", []( Figure& f ){
		f.m_yaw = -65;
		f.cylinder( Z, V( -4, 0, -11 ), 7, 1, c_gunmetal );
		f.turn( Y, 25, V( -4, 0, -10 ) );
		f.cylinder( Z, V( -4, 0, 0 ), 3, 10, c_olive );
		f.ball( V( -4, 0, 13 ), V( 2.6f, 2.6f, 4 ), c_red );
		f.straight();
	} },

	{ "target_", target },
	{ "target_delay", clock },
	{ "target_effect", []( Figure& f ){ burst( f, 8, c_sky, c_blue, 8 ); } },
	{ "target_explosion", []( Figure& f ){ burst( f, 8, c_yellow, c_orange, 14 ); } },
	{ "target_fog", []( Figure& f ){ puffs( f, 0xc8d4dc, 8 ); } },
	{ "target_smoke", []( Figure& f ){ puffs( f, 0x5e5e62, 9 ); } },
	{ "target_kill", []( Figure& f ){
		f.m_yaw = -20;
		f.ball( V( 0, 0, 2 ), V( 6, 6, 6 ), c_white );
		f.box( V( 2.4f, 0, -4.5f ), V( 2.8f, 3.2f, 2.4f ), c_white );
		for ( const float s : { -1.f, 1.f } )
			f.ball( V( 4.8f, s * 2.4f, 1.4f ), 1.7f, c_dark );
		for ( int i = -1; i <= 1; ++i )
			f.box( V( 5.2f, i * 1.6f, -5.2f ), V( .2f, .25f, 1.4f ), c_dark );
	} },
	{ "target_push", []( Figure& f ){ f.m_yaw = -65; f.box( V( -3, 0, 0 ), V( 7, 2, 2 ), c_green ); f.cylinder( X, V( 7, 0, 0 ), 5, 4, c_green, 0 ); } },
	{ "target_rumble", []( Figure& f ){ for ( const float s : { -1.f, 1.f } ) { f.turn( X, s * 14, V( 0, 0, 0 ) ); f.box( V( 0, s * 5, 0 ), V( 8, 4.2f, 1.8f ), s < 0 ? 0x8a6a48 : 0x9c7a54 ); } f.straight(); f.box( V( 0, 0, -2.4f ), V( 8, 1.2f, .8f ), c_orange ); } },
	{ "target_script_trigger", []( Figure& f ){ paper( f, c_orange ); } },
	{ "target_speaker", []( Figure& f ){
		f.m_yaw = -45;
		f.box( V( -5, 0, 0 ), V( 2.6f, 3.2f, 3.2f ), c_dark );
		f.cylinder( X, V( 0, 0, 0 ), 3, 3.4f, c_red, 8 );
		f.cylinder( X, V( 3.45f, 0, 0 ), 6.8f, .1f, c_dark );
		f.ball( V( 3.4f, 0, 0 ), 2, c_steel );
	} },
	{ "target_lock", []( Figure& f ){
		f.m_yaw = -30;
		f.box( V( 0, 0, -3 ), V( 2.6f, 6, 5 ), c_yellow );
		for ( const float s : { -1.f, 1.f } )
			f.cylinder( Z, V( 0, s * 3.8f, 4 ), 1.1f, 3, c_steel );
		f.cylinder( Y, V( 0, 0, 7 ), 1.1f, 4.6f, c_steel );
		f.cylinder( X, V( 2.6f, 0, -2 ), 1.4f, .3f, c_dark );
		f.box( V( 2.6f, 0, -4.4f ), V( .3f, .6f, 2 ), c_dark );
	} },
	{ "target_teleporter", teleporter },
	{ "target_print", []( Figure& f ){
		f.m_yaw = -25;
		f.box( V( 0, 0, 1.5f ), V( 1, 8, 5 ), c_white );
		f.triangle( V( 1, -5, -3.5f ), V( 1, -6, -8 ), V( 1, -1, -3.5f ), c_white );
		for ( int i = 0; i < 3; ++i )
			f.box( V( 1.1f, i == 2 ? -1.6f : 0, 4 - i * 2.5f ), V( .1f, i == 2 ? 4.2f : 5.8f, .5f ), c_blue );
	} },

	{ "team_", []( Figure& f ){ flag( f, -16, 32, c_white ); } },
	{ "team_CTF_redspawn", []( Figure& f ){ person( f, c_red ); } },
	{ "team_CTF_bluespawn", []( Figure& f ){ person( f, c_blue ); } },
	{ "team_CTF_redplayer", []( Figure& f ){ person( f, c_red ); } },
	{ "team_CTF_blueplayer", []( Figure& f ){ person( f, c_blue ); } },
	{ "team_CTF_redflag", []( Figure& f ){ flag( f, -16, 32, c_red ); } },
	{ "team_CTF_blueflag", []( Figure& f ){ flag( f, -16, 32, c_blue ); } },
	{ "team_WOLF_checkpoint", []( Figure& f ){ flag( f, 0, 128, c_green, .07f ); } },
	{ "team_WOLF_objective", []( Figure& f ){
		f.m_yaw = -35;
		for ( int i = 0; i < 3; ++i ) // gold bars
			f.box( V( 0, i * 7.f - 7, -6 ), V( 8, 2.9f, 2.4f ), c_yellow );
		for ( int i = 0; i < 2; ++i )
			f.box( V( 0, i * 7.f - 3.5f, -1 ), V( 8, 2.9f, 2.4f ), c_yellow );
		f.box( V( 0, 0, 4 ), V( 8, 2.9f, 2.4f ), c_yellow );
	} },

	{ "trigger_", []( Figure& f ){ f.box( V( 0, 0, -4 ), V( 7, 7, 3 ), c_gunmetal ); f.cylinder( Z, V( 0, 0, 1 ), 4.6f, 2.4f, c_red ); } },

	{ "weapon_", []( Figure& f ){ rifle( f ); } },
	{ "weapon_panzerfaust", []( Figure& f ){ f.m_yaw = -68; f.cylinder( X, V( -3, 0, 0 ), 1.5f, 12, c_olive ); f.cylinder( X, V( 10.5f, 0, 0 ), 1.5f, 1.6f, c_olive, 4 ); f.cylinder( X, V( 14.5f, 0, 0 ), 4, 2.6f, c_olive, 1 ); f.box( V( 0, 0, -3 ), V( .9f, .8f, 2.2f ), c_gunmetal ); f.box( V( 3, 0, 2.2f ), V( .3f, .4f, 1.4f ), c_gunmetal ); } },
	{ "weapon_thompson", []( Figure& f ){ gun( f, 11, c_wood, eBelow, 6.5f ); f.box( V( 8.5f, 0, -3 ), V( .9f, .9f, 1.8f ), c_wood ); } },
	{ "weapon_sten", []( Figure& f ){ gun( f, 11, c_gunmetal, eSide, 7 ); } },
	{ "weapon_mp40", []( Figure& f ){ gun( f, 11, c_dark, eBelow, 8 ); } },
	{ "weapon_mortar", []( Figure& f ){
		f.m_yaw = -65;
		f.cylinder( Z, V( -6, 0, -11 ), 5.4f, 1, c_gunmetal );
		f.turn( Y, 30, V( -6, 0, -10 ) );
		f.cylinder( Z, V( -6, 0, 2 ), 2.1f, 12, c_olive );
		f.straight();
		for ( const float s : { -1.f, 1.f } ) {
			f.turn( X, s * 18, V( 2, 0, 2 ) );
			f.cylinder( Z, V( 2, 0, -5.4f ), .7f, 7.4f, c_steel );
		}
		f.straight();
	} },
	{ "weapon_flamethrower", []( Figure& f ){
		f.m_yaw = -60;
		for ( const float s : { -1.f, 1.f } ) {
			f.cylinder( Z, V( -8, s * 3.6f, 0 ), 3.4f, 8, c_olive );
			f.ball( V( -8, s * 3.6f, 8 ), V( 3.4f, 3.4f, 2 ), c_olive );
		}
		f.box( V( -4, -2, -5 ), V( 4, .6f, .6f ), c_dark );
		f.cylinder( X, V( 6, -3, -5 ), 1, 8, c_gunmetal );
		f.box( V( 1, -3, -7 ), V( .9f, .8f, 1.8f ), c_gunmetal );
		f.cylinder( X, V( 16.5f, -3, -5 ), .6f, 2.6f, c_orange, 2 );
	} },
	{ "weapon_fg42", []( Figure& f ){ gun( f, 13, c_wood, eSide, 5 ); f.cylinder( X, V( 0, 0, 3.6f ), 1, 4, c_dark ); } },
	{ "weapon_mobile_mg42", []( Figure& f ){
		gun( f, 14, c_darkWood, eBelt );
		for ( const float s : { -1.f, 1.f } ) {
			f.turn( X, s * 28, V( 14, 0, 0 ) );
			f.cylinder( Z, V( 14, 0, -4.5f ), .5f, 4.5f, c_gunmetal );
		}
		f.straight();
	} },
	{ "weapon_kar43", []( Figure& f ){ gun( f, 12, c_wood, eBelow, 3 ); } },
	{ "weapon_garandRifle", []( Figure& f ){ gun( f, 14, c_wood, eNone ); } },
	{ "weapon_M1CarbineRifle", []( Figure& f ){ gun( f, 10, c_wood, eBelow, 3.4f ); } },
	{ "weapon_colt", []( Figure& f ){ pistol( f, 1.2f, c_darkWood ); } },
	{ "weapon_luger", []( Figure& f ){ pistol( f, 5, c_darkWood ); } },
	{ "weapon_magicammo", []( Figure& f ){ f.m_yaw = -60; ammoBox( f, 0 ); } },
	{ "weapon_magicammo2", []( Figure& f ){ f.m_yaw = -60; ammoBox( f, -5 ); ammoBox( f, 5 ); } },
	{ "ammo_", []( Figure& f ){ f.m_yaw = -60; ammoBox( f, 0 ); } },

	{ "item_", []( Figure& f ){ crate( f, 8, 0, c_olive, c_dark ); } },
	{ "item_health", []( Figure& f ){ healthBox( f, 8 ); } },
	{ "item_health_small", []( Figure& f ){ f.m_yaw = -45; f.cylinder( Y, V( 0, 0, 0 ), 4, 4, c_white ); f.cylinder( Y, V( 0, 0, 0 ), 4.1f, 1, c_red ); } },
	{ "item_health_large", []( Figure& f ){ healthBox( f, 8 ); f.box( V( -6, 0, 0 ), V( 1.4f, 9, 7 ), c_red ); } },
	{ "item_health_wall", []( Figure& f ){ healthBox( f, 8 ); f.box( V( -5.4f, 0, 0 ), V( 1, 12, 11 ), c_grey ); } },
	{ "item_health_turkey", []( Figure& f ){
		f.m_yaw = -60;
		f.cylinder( Z, V( 0, 0, -5 ), 11, .7f, c_white );
		f.ball( V( -1, 0, 0 ), V( 8, 6, 5 ), 0xb06a2c );
		for ( const float s : { -1.f, 1.f } ) {
			f.ball( V( 5, s * 5, -1 ), V( 4.6f, 2.4f, 2.4f ), 0x9c5a24 );
			f.cylinder( X, V( 10, s * 5, -1 ), .8f, 2, c_paper );
		}
	} },
	{ "item_health_breadandmeat", []( Figure& f ){
		f.m_yaw = -60;
		f.box( V( 0, 0, -5 ), V( 10, 8, .8f ), c_wood );
		f.ball( V( -1, 3, -1 ), V( 7, 3.4f, 3.2f ), 0xc98f45 );
		for ( int i = 0; i < 3; ++i )
			f.cylinder( X, V( -4 + i * 4.f, -4, -2.4f ), 2.2f, .9f, i % 2 ? 0xd88070 : 0xb84a40 );
	} },
};

const NamedFigure* find( const char* classname ){
	const NamedFigure* best = nullptr;
	for ( const NamedFigure& figure : c_figures ) {
		const std::size_t length = strlen( figure.name );
		if ( strncmp( classname, figure.name, length ) == 0 && ( best == nullptr || length > strlen( best->name ) ) )
			best = &figure;
	}
	return best;
}

/// the model for the 3D view
EntityFigure mesh( const NamedFigure& named ){
	Figure figure;
	named.build( figure );
	EntityFigure mesh;
	mesh.vertices.reserve( figure.m_triangles.size() * 3 );
	Vector3 mins( FLT_MAX, FLT_MAX, FLT_MAX ), maxs( -FLT_MAX, -FLT_MAX, -FLT_MAX );
	for ( const Figure::Triangle& triangle : figure.m_triangles ) {
		Vector3 normal = vector3_cross( triangle.points[1] - triangle.points[0], triangle.points[2] - triangle.points[0] );
		const float length = vector3_length( normal );
		if ( length < 1e-6f )
			continue;
		normal /= length;
		for ( const int i : { 0, 2, 1 } ) {
			const Vector3& p = triangle.points[i];
			const Colour c = triangle.colour;
			mesh.vertices.push_back( { { p[0], p[1], p[2] }, { normal[0], normal[1], normal[2] },
			                           { (unsigned char)( c >> 16 ), (unsigned char)( c >> 8 ), (unsigned char)c, 255 } } );
			for ( int axis = 0; axis < 3; ++axis ) {
				mins[axis] = std::min( mins[axis], p[axis] );
				maxs[axis] = std::max( maxs[axis], p[axis] );
			}
		}
	}
	mesh.bounds = aabb_for_minmax( mins, maxs );
	return mesh;
}

const EntityFigure* findMesh( const char* classname ){
	static std::unordered_map<const NamedFigure*, EntityFigure> meshes;
	const NamedFigure* named = find( classname );
	if ( named == nullptr )
		return nullptr;
	const auto found = meshes.find( named );
	return &( found != meshes.end() ? found : meshes.emplace( named, mesh( *named ) ).first )->second;
}

EntityFigures g_figures{ findMesh, true, true };

ToggleItem g_modelsItem( BoolExportCaller( g_figures.models ) );
ToggleItem g_seeThroughItem( BoolExportCaller( g_figures.seeThroughBoxes ) );

void toggleModels(){
	g_figures.models = !g_figures.models;
	g_modelsItem.update();
	UpdateAllWindows();
}

void toggleSeeThrough(){
	g_figures.seeThroughBoxes = !g_figures.seeThroughBoxes;
	g_seeThroughItem.update();
	UpdateAllWindows();
}

} // namespace

void EntityFigures_construct(){
	GlobalToggles_insert( "ShowEntityModels", makeCallbackF( toggleModels ), ToggleItem::AddCallbackCaller( g_modelsItem ) );
	GlobalToggles_insert( "ShowSeeThroughBoxes", makeCallbackF( toggleSeeThrough ), ToggleItem::AddCallbackCaller( g_seeThroughItem ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiEntityModels", BoolImportStringCaller( g_figures.models ), BoolExportStringCaller( g_figures.models ) );
	GlobalPreferenceSystem().registerPreference( "ImGuiSeeThroughBoxes", BoolImportStringCaller( g_figures.seeThroughBoxes ), BoolExportStringCaller( g_figures.seeThroughBoxes ) );
	GlobalEntityCreator().setFigures( &g_figures );
}

bool EntityFigure_exists( const char* classname ){
	return find( classname ) != nullptr;
}

std::vector<std::uint8_t> EntityFigure_draw( const char* classname, int size ){
	constexpr int c_samples = 3; // per pixel in each direction
	const int width = size * c_samples;
	std::vector<std::uint8_t> picture( size * size * 4, 0 );
	const NamedFigure* named = find( classname );
	if ( named == nullptr )
		return picture;
	Figure figure;
	named->build( figure );

	const float yaw = figure.m_yaw * 3.14159265f / 180, pitch = 24 * 3.14159265f / 180;
	const Vector3 towards( std::cos( yaw ) * std::cos( pitch ), std::sin( yaw ) * std::cos( pitch ), std::sin( pitch ) ); // the viewer
	const Vector3 right( -std::sin( yaw ), std::cos( yaw ), 0 );
	const Vector3 up = vector3_cross( towards, right );
	const Vector3 light = vector3_normalised( towards * .6f + up * .9f - right * .5f );

	// to the screen: x, y down, depth towards the viewer
	float low[2] = { FLT_MAX, FLT_MAX }, high[2] = { -FLT_MAX, -FLT_MAX };
	for ( Figure::Triangle& triangle : figure.m_triangles )
		for ( const Vector3& p : triangle.points ) {
			const float screen[2] = { float( vector3_dot( p, right ) ), float( -vector3_dot( p, up ) ) };
			for ( int i = 0; i < 2; ++i ) {
				low[i] = std::min( low[i], screen[i] );
				high[i] = std::max( high[i], screen[i] );
			}
		}
	const float scale = width * .9f / std::max( { high[0] - low[0], high[1] - low[1], .001f } );

	std::vector<float> depth( width * width, -FLT_MAX );
	std::vector<std::uint32_t> colours( width * width, 0 );
	for ( const Figure::Triangle& triangle : figure.m_triangles ) {
		const Vector3 normal = vector3_cross( triangle.points[1] - triangle.points[0], triangle.points[2] - triangle.points[0] );
		const float length = vector3_length( normal );
		if ( length < 1e-6f || vector3_dot( normal, towards ) <= 0 )
			continue;
		const float brightness = .5f + .55f * std::max( 0.f, float( vector3_dot( normal, light ) ) / length );
		std::uint32_t colour = 0xff000000;
		for ( const int shift : { 0, 8, 16 } )
			colour |= std::uint32_t( std::min( 255.f, ( triangle.colour >> shift & 255 ) * brightness ) ) << shift;
		Vector3 p[3];
		for ( int i = 0; i < 3; ++i )
			p[i] = Vector3( width / 2.f + ( vector3_dot( triangle.points[i], right ) - ( low[0] + high[0] ) / 2 ) * scale,
			                width / 2.f + ( -vector3_dot( triangle.points[i], up ) - ( low[1] + high[1] ) / 2 ) * scale,
			                vector3_dot( triangle.points[i], towards ) );
		const auto edge = []( const Vector3& a, const Vector3& b, float x, float y ){
			return ( b[0] - a[0] ) * ( y - a[1] ) - ( b[1] - a[1] ) * ( x - a[0] );
		};
		const float area = edge( p[0], p[1], p[2][0], p[2][1] );
		if ( std::fabs( area ) < 1e-6f )
			continue;
		const int x0 = std::max( 0, int( std::min( { p[0][0], p[1][0], p[2][0] } ) ) ), x1 = std::min( width - 1, int( std::max( { p[0][0], p[1][0], p[2][0] } ) ) );
		const int y0 = std::max( 0, int( std::min( { p[0][1], p[1][1], p[2][1] } ) ) ), y1 = std::min( width - 1, int( std::max( { p[0][1], p[1][1], p[2][1] } ) ) );
		for ( int y = y0; y <= y1; ++y )
			for ( int x = x0; x <= x1; ++x ) {
				const float a = edge( p[1], p[2], x + .5f, y + .5f ) / area, b = edge( p[2], p[0], x + .5f, y + .5f ) / area, c = 1 - a - b;
				if ( a < 0 || b < 0 || c < 0 )
					continue;
				const float z = a * p[0][2] + b * p[1][2] + c * p[2][2];
				if ( z > depth[y * width + x] ) {
					depth[y * width + x] = z;
					colours[y * width + x] = colour;
				}
			}
	}

	for ( int y = 0; y < size; ++y )
		for ( int x = 0; x < size; ++x ) {
			int sum[3] = {}, covered = 0;
			for ( int i = 0; i < c_samples * c_samples; ++i ) {
				const std::uint32_t colour = colours[( y * c_samples + i / c_samples ) * width + x * c_samples + i % c_samples];
				if ( colour == 0 )
					continue;
				++covered;
				sum[0] += colour >> 16 & 255;
				sum[1] += colour >> 8 & 255;
				sum[2] += colour & 255;
			}
			if ( covered == 0 )
				continue;
			std::uint8_t* pixel = &picture[( y * size + x ) * 4];
			for ( int i = 0; i < 3; ++i )
				pixel[i] = std::uint8_t( sum[i] / covered );
			pixel[3] = std::uint8_t( covered * 255 / ( c_samples * c_samples ) );
		}
	return picture;
}
