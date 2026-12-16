// Shaders of the example map "machines"

// the lamp over the vault: plain colours, no pictures needed
textures/machines/lamp_red
{
	qer_editorimage textures/common/trigger.tga
	surfaceparm nolightmap
	surfaceparm nomarks
	{
		map $whiteimage
		rgbGen const ( 0.8 0.1 0.05 )
	}
}

textures/machines/lamp_green
{
	qer_editorimage textures/common/trigger.tga
	surfaceparm nolightmap
	surfaceparm nomarks
	{
		map $whiteimage
		rgbGen const ( 0.1 0.8 0.15 )
	}
}
