// Shaders of the example map "twoskies"

// real fog, for a brush that fills the pit
textures/twoskies/pit_fog
{
	qer_editorimage textures/sfx/fog_grey1.tga
	qer_trans 0.50
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	surfaceparm fog
	fogparms ( 0.42 0.45 0.45 ) 384
}

// painted fog: the wall, its light, then a colour that gets stronger with the alpha
textures/twoskies/wall_fog
{
	qer_editorimage textures/egypt_walls_sd/stucco01.tga
	surfaceparm nomarks
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/egypt_walls_sd/stucco01.tga
		blendFunc filter
		rgbGen identity
	}
	{
		map $whiteimage
		blendFunc blend
		rgbGen const ( 0.42 0.45 0.45 )
		alphaGen vertex
	}
}

// the bottom of the pit: only the colour of the fog
textures/twoskies/bottom_fog
{
	qer_editorimage textures/sfx/fog_grey1.tga
	surfaceparm nolightmap
	surfaceparm nomarks
	{
		map $whiteimage
		rgbGen const ( 0.42 0.45 0.45 )
	}
}

// a brush with this takes the painted fog away from all points inside it
textures/twoskies/no_fog
{
	qer_editorimage textures/common/trigger.tga
	qer_trans 0.40
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	q3map_alphaMod volume
	q3map_alphaMod set 0
}
