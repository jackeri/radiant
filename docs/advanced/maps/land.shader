// Shaders of the example map "land"

// sand where the ground is flat, rock where it is steep
textures/land/sand_rock
{
	qer_editorimage textures/desert_sd/sand_wave_desert.tga
	q3map_nonplanar
	q3map_shadeangle 120
	q3map_alphaMod dotProduct2scale ( 0 0 1 0.55 0.85 )
	{
		map textures/temperate_sd/rock_grayvar.tga
		rgbGen identity
	}
	{
		map textures/desert_sd/sand_wave_desert.tga
		blendFunc blend
		rgbGen identity
		alphaGen vertex
	}
	{
		map $lightmap
		blendFunc filter
		rgbGen identity
	}
}

// brushes that change the blending: 0 = only rock, 100 = only sand
textures/land/blend_0
{
	qer_editorimage textures/common/trigger.tga
	qer_trans 0.40
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	q3map_alphaMod volume
	q3map_alphaMod set 0
}

textures/land/blend_50
{
	qer_editorimage textures/common/trigger.tga
	qer_trans 0.40
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	q3map_alphaMod volume
	q3map_alphaMod set 0.5
}

textures/land/blend_100
{
	qer_editorimage textures/common/trigger.tga
	qer_trans 0.40
	surfaceparm nodraw
	surfaceparm nonsolid
	surfaceparm trans
	q3map_alphaMod volume
	q3map_alphaMod set 1
}
