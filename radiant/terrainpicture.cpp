/*
   Pictures of heights: the ground of terrain as shades of grey, dark for low and light for high, north at the top.
   Other programs make and change them. Written as PNG with 16 bits; read in several formats.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "terrain.h"

#include "os/path.h"
#include "stream/filestream.h"

#include <zlib.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string_view>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_TGA
#define STBI_ONLY_BMP
#define STBI_ONLY_PNM
#define STBI_NO_STDIO
#define STBI_NO_LINEAR
#define STBI_NO_HDR
#define STBI_MAX_DIMENSIONS 16384
#pragma GCC diagnostic push // vendored code, kept unchanged
#pragma GCC diagnostic ignored "-Wcast-qual"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wunused-function"
#include "stb/stb_image.h"
#pragma GCC diagnostic pop

namespace
{
constexpr std::string_view c_signature( "\x89PNG\r\n\x1a\n", 8 );
constexpr std::string_view c_textKey( "Radiant heights\0", 16 ); ///< of the text in the PNG with the heights of black and white

std::uint32_t number32( const std::string& bytes, std::size_t at ){
	std::uint32_t value = 0;
	for ( std::size_t i = 0; i < 4; ++i )
		value = value << 8 | std::uint8_t( bytes[at + i] );
	return value;
}

void append32( std::string& bytes, std::uint32_t value ){
	for ( int shift = 24; shift >= 0; shift -= 8 )
		bytes += char( value >> shift & 255 );
}

void appendChunk( std::string& png, std::string_view type, std::string_view data ){
	append32( png, data.size() );
	const std::size_t start = png.size();
	png += type;
	png += data;
	append32( png, crc32( 0, reinterpret_cast<const Bytef*>( png.data() + start ), png.size() - start ) );
}

/// the heights that TerrainPicture::save() put in the PNG
std::optional<std::pair<int, int>> savedHeights( const std::string& bytes ){
	if ( !bytes.starts_with( c_signature ) )
		return {};
	for ( std::size_t at = c_signature.size(); at + 12 <= bytes.size(); ) {
		const std::size_t length = number32( bytes, at );
		if ( length > bytes.size() - at - 12 )
			return {};
		const std::string_view data( bytes.data() + at + 8, length );
		if ( std::string_view( bytes.data() + at + 4, 4 ) == "tEXt" && data.starts_with( c_textKey ) ) {
			const std::string text( data.substr( c_textKey.size() ) );
			char* end;
			const long black = std::strtol( text.c_str(), &end, 10 );
			const long white = std::strtol( end, &end, 10 );
			constexpr long limit = 1 << 20;
			if ( *end != '\0' || std::abs( black ) > limit || std::abs( white ) > limit )
				return {};
			return std::pair<int, int>( black, white );
		}
		at += length + 12;
	}
	return {};
}

/// The values at \p count + 1 places with equal steps, the first and last at the ends of \p size values from \p first on.
/// Where the steps are larger than one value it is the mean of those around, so that no single one sticks out.
struct Resample
{
	struct Part
	{
		int from;
		std::vector<double> weights;
	};
	std::vector<Part> parts;

	Resample( double first, double size, int limit, int count ){
		const double step = ( size - 1 ) / count, radius = std::max( step, 1. );
		for ( int i = 0; i <= count; ++i ) {
			const double middle = first + i * step;
			const int from = std::clamp( int( std::floor( middle - radius ) ), 0, limit - 1 );
			const int to = std::clamp( int( std::ceil( middle + radius ) ), 0, limit - 1 );
			Part part{ from, {} };
			double sum = 0;
			for ( int j = from; j <= to; ++j )
				sum += part.weights.emplace_back( std::max( 0., 1 - std::fabs( j - middle ) / radius ) );
			for ( double& weight : part.weights )
				weight /= sum;
			parts.push_back( std::move( part ) );
		}
	}
};
} // namespace

std::string TerrainPicture::load( const char* filename ){
	std::string bytes;
	{
		FileInputStream file( filename );
		if ( file.failed() )
			return "The file cannot be opened.";
		std::vector<FileInputStream::byte_type> buffer( 1 << 16 );
		while ( const std::size_t length = file.read( buffer.data(), buffer.size() ) )
			bytes.append( reinterpret_cast<const char*>( buffer.data() ), length );
	}
	return read( bytes, filename );
}

std::string TerrainPicture::read( const std::string& bytes, const char* filename ){
	const auto* data = reinterpret_cast<const stbi_uc*>( bytes.data() );
	heights.reset();
	const char* extension = path_get_extension( filename );
	if ( extension_equal( extension, "raw" ) || extension_equal( extension, "r16" ) ) { // only numbers: 16 bits, low byte first
		const std::size_t count = bytes.size() / 2;
		const std::size_t side = std::lround( std::sqrt( double( count ) ) );
		if ( side < 2 || side > STBI_MAX_DIMENSIONS || side * side * 2 != bytes.size() )
			return "A .raw or .r16 file must be a square picture with 16 bits for each point.";
		width = height = side;
		deep = true;
		values.resize( count );
		for ( std::size_t i = 0; i < count; ++i )
			values[i] = data[i * 2] | data[i * 2 + 1] << 8;
	}
	else {
		int channels;
		deep = stbi_is_16_bit_from_memory( data, bytes.size() );
		stbi_us* pixels = stbi_load_16_from_memory( data, bytes.size(), &width, &height, &channels, 1 );
		if ( pixels == nullptr )
			return std::string( "The picture cannot be read: " ) + stbi_failure_reason() + '.';
		values.assign( pixels, pixels + std::size_t( width ) * height );
		stbi_image_free( pixels );
		if ( width < 2 || height < 2 )
			return "The picture is too small.";
		heights = savedHeights( bytes );
	}
	const auto [low, high] = std::ranges::minmax( values );
	darkest = low;
	lightest = high;
	return {};
}

bool TerrainPicture::save( const char* filename ) const {
	std::string png( c_signature );
	std::string header;
	append32( header, width );
	append32( header, height );
	header += std::string_view( "\x10\0\0\0\0", 5 ); // 16 bits, grey
	appendChunk( png, "IHDR", header );
	if ( heights )
		appendChunk( png, "tEXt", std::string( c_textKey ) + std::to_string( heights->first ) + ' ' + std::to_string( heights->second ) );

	std::string lines;
	for ( int y = 0; y < height; ++y ) {
		lines += '\0'; // not filtered
		for ( int x = 0; x < width; ++x ) {
			const std::uint16_t value = values[std::size_t( y ) * width + x];
			lines += char( value >> 8 );
			lines += char( value & 255 );
		}
	}
	uLongf length = compressBound( lines.size() );
	std::string packed( length, '\0' );
	if ( compress2( reinterpret_cast<Bytef*>( packed.data() ), &length, reinterpret_cast<const Bytef*>( lines.data() ), lines.size(), Z_BEST_COMPRESSION ) != Z_OK )
		return false;
	packed.resize( length );
	appendChunk( png, "IDAT", packed );
	appendChunk( png, "IEND", {} );

	FileOutputStream file( filename );
	return !file.failed() && file.write( reinterpret_cast<const FileOutputStream::byte_type*>( png.data() ), png.size() ) == png.size();
}

TerrainPicture TerrainData::picture( int base ) const {
	TerrainPicture picture;
	picture.width = columns + 1;
	picture.height = rows + 1;
	picture.deep = true;
	const auto [low, high] = std::ranges::minmax( heights );
	picture.heights = { base + low, base + high };
	picture.lightest = high != low ? 65535 : 0;
	for ( int y = rows; y >= 0; --y )
		for ( int x = 0; x <= columns; ++x )
			picture.values.push_back( high != low ? std::lround( double( height( x, y ) - low ) / ( high - low ) * 65535 ) : 0 );
	return picture;
}

bool TerrainData::fits( const TerrainPicture& picture ) const {
	const double ratio = double( picture.width - 1 ) * rows / ( double( picture.height - 1 ) * columns );
	return ratio > .99 && ratio < 1.01;
}

void TerrainData::setHeights( const TerrainPicture& picture, int low, int high, bool cut ){
	double width = picture.width, height = picture.height;
	if ( cut ) { // the middle part with the proportions of the ground
		const double step = std::min( ( width - 1 ) / columns, ( height - 1 ) / rows );
		width = step * columns + 1;
		height = step * rows + 1;
	}
	const Resample across( ( picture.width - width ) / 2, width, picture.width, columns );
	const Resample down( ( picture.height - height ) / 2, height, picture.height, rows );
	const double range = std::max( picture.lightest - picture.darkest, 1 );

	std::vector<double> lines( std::size_t( columns + 1 ) * picture.height ); // as wide as the ground, as high as the picture
	for ( int y = 0; y < picture.height; ++y )
		for ( int x = 0; x <= columns; ++x ) {
			const Resample::Part& part = across.parts[x];
			const std::uint16_t* values = &picture.values[std::size_t( y ) * picture.width + part.from];
			double sum = 0;
			for ( std::size_t i = 0; i < part.weights.size(); ++i )
				sum += part.weights[i] * values[i];
			lines[std::size_t( y ) * ( columns + 1 ) + x] = sum;
		}
	for ( int y = 0; y <= rows; ++y ) {
		const Resample::Part& part = down.parts[rows - y]; // north is at the top
		for ( int x = 0; x <= columns; ++x ) {
			double sum = 0;
			for ( std::size_t i = 0; i < part.weights.size(); ++i )
				sum += part.weights[i] * lines[( part.from + i ) * ( columns + 1 ) + x];
			this->height( x, y ) = std::clamp<int>( std::lround( low + ( sum - picture.darkest ) / range * ( high - low ) ), -c_maxHeight, c_maxHeight );
		}
	}
}
