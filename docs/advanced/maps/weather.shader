// Shaders of the example map "weather"

// the tuft. The model weather_grass.obj uses it
textures/weather/grass
{
	qer_editorimage models/foliage/grassfoliage1.tga
	nopicmip
	cull disable
	distanceCull 512 1536 0.49
	sort seethrough
	surfaceparm pointlight
	surfaceparm trans
	surfaceparm nonsolid
	surfaceparm nomarks
	{
		map models/foliage/grassfoliage1.tga
		alphaFunc GE128
		rgbGen exactVertex
		alphaGen vertex
	}
}

// the meadow: ground with tufts on it
textures/weather/meadow
{
	qer_editorimage textures/temperate_sd/grass_dense1.tga
	surfaceparm grasssteps
	surfaceparm landmine
	q3map_foliage models/weather/weather_grass.obj 1.0 64 0.5 2
	{
		map textures/temperate_sd/grass_dense1.tga
		rgbGen identity
	}
	{
		map $lightmap
		blendFunc filter
		rgbGen identity
	}
}
