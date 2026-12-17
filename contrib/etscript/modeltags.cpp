/*
   The tags of MD3 and MDC models: named places on a model where other things are attached.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "modeltags.h"
#include "mapscript.h"

#include "ifilesystem.h"
#include "math/pi.h"

#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <string_view>

Matrix4 rotationForAngles( const Vector3& angles ){
	const double pitch = degrees_to_radians( angles[0] ), yaw = degrees_to_radians( angles[1] ), roll = degrees_to_radians( angles[2] );
	const double sp = std::sin( pitch ), cp = std::cos( pitch );
	const double sy = std::sin( yaw ), cy = std::cos( yaw );
	const double sr = std::sin( roll ), cr = std::cos( roll );
	return Matrix4( cp * cy, cp * sy, -sp, 0,
	                sr * sp * cy - cr * sy, sr * sp * sy + cr * cy, sr * cp, 0,
	                cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp, 0,
	                0, 0, 0, 1 );
}

namespace
{
/// little endian numbers from a file that may be cut off or wrong
class Bytes
{
	const std::string_view m_data;
public:
	explicit Bytes( std::string_view data ) : m_data( data ){
	}
	bool holds( std::int64_t offset, std::int64_t size ) const {
		return offset >= 0 && size >= 0 && offset + size <= static_cast<std::int64_t>( m_data.size() );
	}
	std::uint32_t number( std::size_t offset, int bytes ) const {
		std::uint32_t value = 0;
		for ( int i = 0; i < bytes; ++i )
			value |= static_cast<std::uint32_t>( static_cast<unsigned char>( m_data[offset + i] ) ) << ( 8 * i );
		return value;
	}
	std::int32_t integer( std::size_t offset ) const {
		return static_cast<std::int32_t>( number( offset, 4 ) );
	}
	float shortInteger( std::size_t offset ) const {
		return static_cast<std::int16_t>( number( offset, 2 ) );
	}
	float real( std::size_t offset ) const {
		return std::bit_cast<float>( number( offset, 4 ) );
	}
	std::string name( std::size_t offset ) const {
		const std::string_view text = m_data.substr( offset, 64 );
		return lowercase( text.substr( 0, text.find( '\0' ) ) );
	}
	bool starts( std::string_view identifier ) const {
		return m_data.starts_with( identifier );
	}
};

constexpr int c_nameSize = 64;
constexpr int c_maxTags = 1024;

Vector3 normalised( const Vector3& axis, const Vector3& otherwise ){
	const float length = std::sqrt( vector3_dot( axis, axis ) );
	return length > 0.0001f ? axis / length : otherwise;
}
}

const ModelTags::Tags& ModelTags::load( const std::string& model ){
	const auto [entry, isNew] = m_models.try_emplace( model );
	Tags& tags = entry->second;
	if ( !isNew )
		return tags;

	// the game takes either kind for the other
	void* buffer = nullptr;
	std::size_t size = GlobalFileSystem().loadFile( model.c_str(), &buffer );
	if ( buffer == nullptr && model.size() > 4 ) {
		const bool md3 = model.ends_with( ".md3" );
		if ( md3 || model.ends_with( ".mdc" ) )
			size = GlobalFileSystem().loadFile( ( model.substr( 0, model.size() - 4 ) + ( md3 ? ".mdc" : ".md3" ) ).c_str(), &buffer );
	}
	if ( buffer == nullptr )
		return tags;

	const Bytes bytes( std::string_view( static_cast<const char*>( buffer ), size ) );
	const int header = 8 + c_nameSize + 4; // identifier, version, name, flags
	if ( bytes.holds( 0, header + 32 ) && bytes.starts( "IDP3" ) ) {
		const std::int64_t frames = bytes.integer( header ), count = bytes.integer( header + 4 );
		const std::int64_t offset = bytes.integer( header + 20 ); // after the numbers of surfaces and skins, and ofsFrames
		constexpr int tagSize = c_nameSize + 12 * 4;
		if ( frames > 0 && count > 0 && count <= c_maxTags && bytes.holds( offset, count * tagSize ) ) {
			for ( int i = 0; i < count; ++i ) {
				const std::size_t tag = offset + i * tagSize;
				const auto vector = [&]( int n ){
					const std::size_t at = tag + c_nameSize + n * 12;
					return Vector3( bytes.real( at ), bytes.real( at + 4 ), bytes.real( at + 8 ) );
				};
				const Vector3 origin = vector( 0 );
				const Vector3 x = normalised( vector( 1 ), g_vector3_axis_x );
				const Vector3 y = normalised( vector( 2 ), g_vector3_axis_y );
				const Vector3 z = normalised( vector( 3 ), g_vector3_axis_z );
				tags.try_emplace( bytes.name( tag ), x[0], x[1], x[2], 0.f, y[0], y[1], y[2], 0.f, z[0], z[1], z[2], 0.f,
				                  origin[0], origin[1], origin[2], 1.f );
			}
		}
	}
	else if ( bytes.holds( 0, header + 32 ) && bytes.starts( "IDPC" ) ) {
		const std::int64_t frames = bytes.integer( header ), count = bytes.integer( header + 4 );
		const std::int64_t names = bytes.integer( header + 20 ), places = bytes.integer( header + 24 );
		constexpr int placeSize = 6 * 2;
		if ( frames > 0 && count > 0 && count <= c_maxTags && bytes.holds( names, count * c_nameSize ) && bytes.holds( places, count * placeSize ) ) {
			for ( int i = 0; i < count; ++i ) {
				const std::size_t place = places + i * placeSize;
				const auto vector = [&]( std::size_t at, float scale ){
					return Vector3( bytes.shortInteger( at ), bytes.shortInteger( at + 2 ), bytes.shortInteger( at + 4 ) ) * scale;
				};
				Matrix4 transform = rotationForAngles( vector( place + 6, 360.f / 32700.f ) );
				transform.t().vec3() = vector( place, 1.f / 64.f );
				tags.try_emplace( bytes.name( names + i * c_nameSize ), transform );
			}
		}
	}
	GlobalFileSystem().freeFile( buffer );
	return tags;
}

const Matrix4* ModelTags::find( const std::string& model, const std::string& tag ){
	const Tags& tags = load( model );
	const auto found = tags.find( lowercase( tag ) );
	return found != tags.end() ? &found->second : nullptr;
}
