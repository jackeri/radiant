/*
   bobToolz dialogs as plugin forms (see dialogs-form.h). Qt's tabs (Aperture Door Builder) are radio
   buttons here, followed by the chosen tab's fields.

   This file is part of radiant-imgui (GPL, see LICENSE).
 */

#include "dialogs-form.h"

#include "../funchandlers.h"
#include "../lists.h"
#include "../misc.h"

#include <cstring>
#include <vector>

namespace
{

int runForm( const char* title, const std::function<int( UIForm& )>& draw ){
	return GlobalRadiant().m_pfnFormDialog( title, draw );
}

/// copies \p text into a char array, cut to its size (Qt: the entry's maximum length)
template<std::size_t N>
void copyTo( char ( &target )[N], const CopiedString& text ){
	strncpy( target, text.c_str(), N - 1 );
	target[N - 1] = '\0';
}

/// an entry for a double, through the form's float entry
bool doubleEntry( UIForm& form, const char* label, double& value, double min, double max, float step = 1, const char* format = "%.2f" ){
	float f = value;
	const bool changed = form.floatEntry( label, f, min, max, step, format );
	value = f;
	return changed;
}

std::vector<CopiedString> loadList( const char* name ){
	char buffer[256];
	std::vector<CopiedString> list;
	LoadExclusionList( GetFilename( buffer, name ), list );
	return list;
}

/// the buttons \p labels in a row: the result of the one clicked, else 0
int buttonRow( UIForm& form, std::initializer_list<std::pair<const char*, int>> buttons ){
	int result = 0;
	bool first = true;
	for ( const auto& [label, value] : buttons ) {
		if ( !first )
			form.sameLine();
		first = false;
		if ( form.button( label ) )
			result = value;
	}
	return result;
}

} // namespace

bool FormIntersectBox( IntersectRS* rs ){
	int brushes = BRUSH_OPT_WHOLE_MAP;
	bool detail = false, duplicates = false;
	const int ret = runForm( "Intersect", [&]( UIForm& form ){
		form.radio( "Use Whole Map", brushes, BRUSH_OPT_WHOLE_MAP );
		form.radio( "Use Selected Brushes", brushes, BRUSH_OPT_SELECTED );
		form.separator();
		form.checkbox( "Include Detail Brushes", detail );
		form.checkbox( "Select Duplicate Brushes Only", duplicates );
		return form.okCancel();
	} );
	if ( ret != eIDOK )
		return false;
	rs->nBrushOptions = brushes;
	rs->bUseDetail = detail;
	rs->bDuplicateOnly = duplicates;
	return true;
}

bool FormPolygonBox( PolygonRS* rs ){
	int sides = 6, border = 16;
	bool useBorder = false, inverse = false, alignTop = false;
	const int ret = runForm( "Polygon Builder", [&]( UIForm& form ){
		form.intEntry( "Number Of Sides", sides, 3, 128 );
		form.beginDisabled( !useBorder );
		form.intEntry( "Border Width", border, 8, 256 );
		form.endDisabled();
		if ( form.checkbox( "Use Border", useBorder ) && useBorder ) // either of border or inverse may be used
			inverse = false;
		if ( form.checkbox( "Inverse Polygon", inverse ) && inverse )
			useBorder = false;
		form.checkbox( "Align Top Edge", alignTop );
		return form.okCancel();
	} );
	if ( ret != eIDOK )
		return false;
	rs->nSides = sides;
	rs->nBorderWidth = border;
	rs->bUseBorder = useBorder;
	rs->bInverse = inverse;
	rs->bAlignTop = alignTop;
	return true;
}

bool FormBuildStairsBox( BuildStairsRS* rs ){
	int height = 8, direction = MOVE_NORTH, style = STYLE_ORIGINAL;
	bool detail = false;
	CopiedString mainTexture( rs->mainTexture ), riserTexture;
	const int ret = runForm( "Stair Builder", [&]( UIForm& form ){
		form.intEntry( "Stair Height", height, 1, 1024 );
		form.separator( "Direction" );
		form.radio( "North", direction, MOVE_NORTH );
		form.sameLine();
		form.radio( "South", direction, MOVE_SOUTH );
		form.sameLine();
		form.radio( "East", direction, MOVE_EAST );
		form.sameLine();
		form.radio( "West", direction, MOVE_WEST );
		form.separator( "Style" );
		form.radio( "Original", style, STYLE_ORIGINAL );
		form.sameLine();
		form.radio( "Bob's Style", style, STYLE_BOB );
		form.sameLine();
		form.radio( "Corner Style", style, STYLE_CORNER );
		form.beginDisabled( style != STYLE_BOB );
		form.checkbox( "Use Detail Brushes", detail );
		form.endDisabled();
		form.separator();
		form.nextWidth( 20 );
		form.textEntry( "Main Texture", mainTexture );
		form.nextWidth( 20 );
		form.textEntry( "Riser Texture", riserTexture );
		return form.okCancel();
	} );
	if ( ret != eIDOK )
		return false;
	rs->stairHeight = height;
	rs->direction = direction;
	rs->style = style;
	rs->bUseDetail = detail; // as Qt: a disabled check box keeps its state
	copyTo( rs->mainTexture, mainTexture );
	copyTo( rs->riserTexture, riserTexture );
	return true;
}

bool FormDoorsBox( DoorRS* rs ){
	static const std::vector<CopiedString> mainTextures = loadList( "bt/door-tex.txt" );
	static const std::vector<CopiedString> trimTextures = loadList( "bt/door-tex-trim.txt" );
	CopiedString mainTexture( rs->mainTexture ), trimTexture;
	bool mainH = true, mainV = true, trimH = true, trimV = false;
	int orientation = DIRECTION_NS;
	const int ret = runForm( "Door Builder", [&]( UIForm& form ){
		form.nextWidth( 20 );
		form.comboEntry( "Door Front/Back Texture", mainTexture, mainTextures );
		form.checkbox( "Scale Main Texture Horizontally", mainH );
		form.checkbox( "Scale Main Texture Vertically", mainV );
		form.nextWidth( 20 );
		form.comboEntry( "Door Trim Texture", trimTexture, trimTextures );
		form.checkbox( "Scale Trim Texture Horizontally", trimH );
		form.checkbox( "Scale Trim Texture Vertically", trimV );
		form.separator( "Orientation" );
		form.radio( "North - South", orientation, DIRECTION_NS );
		form.sameLine();
		form.radio( "East - West", orientation, DIRECTION_EW );
		return form.okCancel();
	} );
	if ( ret != eIDOK )
		return false;
	copyTo( rs->mainTexture, mainTexture );
	copyTo( rs->trimTexture, trimTexture );
	rs->bScaleMainH = mainH;
	rs->bScaleMainV = mainV;
	rs->bScaleTrimH = trimH;
	rs->bScaleTrimV = trimV;
	rs->nOrientation = orientation;
	return true;
}

bool FormApertureDoorsBox( ApertureDoorRS* rs ){
	static const std::vector<CopiedString> mainTextures = loadList( "bt/door-tex.txt" );
	static const std::vector<CopiedString> trimTextures = loadList( "bt/door-tex-trim.txt" );
	ApertureDoorRS v = *rs;
	CopiedString textureMain( v.textureMain.get_short() ), textureTrim( v.textureTrim.get_short() );
	CopiedString innerMain( v.innerTextureMain.get_short() ), innerTrim( v.innerTextureTrim.get_short() );
	int fromWinding = v.fromWinding, sloped = v.slopedSegments, inner = int( v.innerType );
	int silence = int( v.silenceType ), speedUse = v.speedUse;
	int silenceOffset[3] = { int( v.silenceBrushesOffset[0] ), int( v.silenceBrushesOffset[1] ), int( v.silenceBrushesOffset[2] ) };

	const int ret = runForm( "Aperture Door Builder", [&]( UIForm& form ){
		form.radio( "From params", fromWinding, 0 );
		form.sameLine();
		form.radio( "From winding", fromWinding, 1 );
		if ( fromWinding == 0 ) {
			form.intEntry( "Number Of Segments", v.segments, 3, 256 );
			form.checkbox( "Offset Start Angle", v.offsetStartAngle );
		}
		form.separator();
		form.nextWidth( 20 );
		form.comboEntry( "Main Texture", textureMain, mainTextures );
		form.nextWidth( 20 );
		form.comboEntry( "Trim Texture", textureTrim, trimTextures );

		form.separator();
		form.radio( "Normal segments", sloped, 0 );
		form.sameLine();
		form.radio( "Sloped segments", sloped, 1 );
		if ( sloped == 0 ) {
			form.radio( "No extra layer", inner, int( ApertureDoorRS::Inner::none ) );
			form.sameLine();
			form.radio( "Segmented", inner, int( ApertureDoorRS::Inner::segmented ) );
			form.sameLine();
			form.radio( "Sloped", inner, int( ApertureDoorRS::Inner::sloped ) );
			if ( inner != int( ApertureDoorRS::Inner::none ) ) {
				form.nextWidth( 20 );
				form.comboEntry( "Main Texture##inner", innerMain, mainTextures );
				form.nextWidth( 20 );
				form.comboEntry( "Trim Texture##inner", innerTrim, trimTextures );
				doubleEntry( form, "Depth1##inner", v.innerDepth1, 0, 999999 );
				doubleEntry( form, "Depth2##inner", v.innerDepth2, 0, 999999 );
			}
		}
		else {
			form.checkbox( "Round outline", v.slopedSegmentsRoundize );
			doubleEntry( form, "Depth1##sloped", v.slopedDepth1, 0, 999999 );
			doubleEntry( form, "Depth2##sloped", v.slopedDepth2, 0, 999999 );
		}

		form.separator();
		form.radio( "Silence: no", silence, int( ApertureDoorRS::Silence::none ) );
		form.sameLine();
		form.radio( "Brush", silence, int( ApertureDoorRS::Silence::brush ) );
		if ( silence == int( ApertureDoorRS::Silence::brush ) ) {
			form.label( "Offset" );
			form.intEntry( "X##silence", silenceOffset[0], -999999, 999999, 256 );
			form.sameLine();
			form.intEntry( "Y##silence", silenceOffset[1], -999999, 999999, 256 );
			form.sameLine();
			form.intEntry( "Z##silence", silenceOffset[2], -999999, 999999, 256 );
		}

		form.separator();
		form.radio( "Open time", speedUse, 0 );
		form.sameLine();
		form.radio( "Open speed", speedUse, 1 );
		if ( speedUse == 0 )
			doubleEntry( form, "Time", v.time, 0.001, 256, 0.1f, "%.3f" );
		else
			doubleEntry( form, "Speed", v.speed, -1, 999999 ); // negative speed = infinite speed

		form.separator();
		form.checkbox( "Set distance", v.distanceSet );
		form.sameLine();
		form.beginDisabled( !v.distanceSet );
		doubleEntry( form, "##distance", v.distance, -999999, 999999 );
		form.endDisabled();
		doubleEntry( form, "Open Angle *", v.openAngle, -180, 180, 1, "%.3f" );
		form.tooltip( "0 = seamless\n180 = seamless reverted\n90 = radially\n<0 = overlapping" );
		form.checkbox( "Health", v.health );
		doubleEntry( form, "Wait", v.wait, -1, 999999 );
		return form.okCancel();
	} );
	if ( ret != eIDOK )
		return false;
	const auto texture = []( const CopiedString& name ){ // Qt: the entry's maximum length
		return std::string( name.c_str() ).substr( 0, TexturePath::max_prefixless_length );
	};
	v.fromWinding = fromWinding;
	v.textureMain = texture( textureMain ).c_str();
	v.textureTrim = texture( textureTrim ).c_str();
	v.innerType = ApertureDoorRS::Inner( inner );
	v.innerTextureMain = texture( innerMain ).c_str();
	v.innerTextureTrim = texture( innerTrim ).c_str();
	v.slopedSegments = sloped;
	v.speedUse = speedUse;
	v.silenceType = ApertureDoorRS::Silence( silence );
	for ( int i = 0; i < 3; ++i )
		v.silenceBrushesOffset[i] = silenceOffset[i];
	*rs = v;
	return true;
}

EMessageBoxReturn FormPathPlotterBox( PathPlotterRS* rs ){
	int points = 50;
	float multiplier = 3, gravity = -800;
	bool noUpdate = false, showExtra = false;
	const int ret = runForm( "Path Plotter", [&]( UIForm& form ){
		form.intEntry( "Number Of Points", points, 1, 200 );
		form.floatEntry( "Distance Multiplier", multiplier, 1, 10, 1, "%.2f" );
		form.tooltip( "Path Distance = dist(start -> apex) * multiplier" );
		form.floatEntry( "Gravity", gravity, -10000, -1, 1, "%.2f" );
		form.checkbox( "No Dynamic Update", noUpdate );
		form.checkbox( "Show Bounding Lines", showExtra );
		return buttonRow( form, { { "Enable", eIDYES }, { "Disable", eIDNO }, { "Cancel", eIDCANCEL } } );
	} );
	if ( ret == eIDYES ) {
		rs->nPoints = points;
		rs->fMultiplier = multiplier;
		rs->fGravity = gravity;
		rs->bNoUpdate = noUpdate;
		rs->bShowExtra = showExtra;
	}
	return EMessageBoxReturn( ret );
}

EMessageBoxReturn FormCTFColourChangeBox(){
	return EMessageBoxReturn( runForm( "CTF Colour Changer", []( UIForm& form ){
		return buttonRow( form, { { "Red->Blue", eIDOK }, { "Blue->Red", eIDYES }, { "Cancel", eIDCANCEL } } );
	} ) );
}

EMessageBoxReturn FormResetTextureBox( ResetTextureRS* rs ){
	bool names = false, scale[2] = { false, false }, shift[2] = { false, false }, rotation = false;
	CopiedString oldName( rs->textureName ), newName( rs->newTextureName );
	float scaleValue[2] = { .5f, .5f }, shiftValue[2] = { 0, 0 }, rotationValue = 0;
	const CopiedString current( GetCurrentTexture() );
	const int ret = runForm( "Texture Reset", [&]( UIForm& form ){
		form.label( StringStream<128>( "Currently Selected Texture:   ", current.c_str() ) );
		form.beginGroup( "Reset Texture Names", &names );
		form.nextWidth( 20 );
		form.textEntry( "Old Name", oldName );
		form.nextWidth( 20 );
		form.textEntry( "New Name", newName );
		form.endGroup();
		const auto value = [&form]( const char* title, bool& enabled, float& v, float min, float max, float step, const char* format ){
			form.beginGroup( title, &enabled );
			form.floatEntry( StringStream<64>( "##", title ), v, min, max, step, format );
			form.endGroup();
		};
		value( "New Horizontal Scale", scale[0], scaleValue[0], -1024, 1024, .25f, "%.3f" );
		value( "New Vertical Scale", scale[1], scaleValue[1], -1024, 1024, .25f, "%.3f" );
		value( "New Horizontal Shift", shift[0], shiftValue[0], -999999, 999999, 1, "%.2f" );
		value( "New Vertical Shift", shift[1], shiftValue[1], -999999, 999999, 1, "%.2f" );
		value( "New Rotation Value", rotation, rotationValue, -360, 360, 1, "%.2f" );
		form.separator();
		return buttonRow( form, { { "Use Selected Brushes", eIDOK }, { "Use All Brushes", eIDYES }, { "Cancel", eIDCANCEL } } );
	} );
	if ( ret == eIDCANCEL )
		return eIDCANCEL;
	if ( ( rs->bResetTextureName = names ) ) {
		copyTo( rs->textureName, oldName );
		copyTo( rs->newTextureName, newName );
	}
	for ( int i = 0; i < 2; ++i ) {
		if ( ( rs->bResetScale[i] = scale[i] ) )
			rs->fScale[i] = scaleValue[i];
		if ( ( rs->bResetShift[i] = shift[i] ) )
			rs->fShift[i] = shiftValue[i];
	}
	if ( ( rs->bResetRotation = rotation ) )
		rs->rotation = rotationValue;
	return EMessageBoxReturn( ret );
}

bool FormMakeChainBox( MakeChainRS* rs ){
	int count = 1;
	CopiedString name;
	const int ret = runForm( "Make Chain", [&]( UIForm& form ){
		form.intEntry( "Number of elements in chain", count, 1, 1000 );
		form.nextWidth( 16 );
		form.textEntry( "Basename for chain's targetnames", name );
		return form.okCancel();
	} );
	if ( ret != eIDOK )
		return false;
	rs->linkNum = count;
	copyTo( rs->linkName, name );
	return true;
}
