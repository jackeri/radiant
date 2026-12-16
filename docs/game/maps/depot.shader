// The command map of depot: the large one, and the round one on the screen.

levelshots/depot_cc_trans
{
	nopicmip
	nocompress
	nomipmaps
	{
		clampmap levelshots/depot_cc.tga
		blendfunc blend
		rgbGen identity
		alphaGen vertex
	}
}

levelshots/depot_cc_automap
{
	nopicmip
	nocompress
	nomipmaps
	{
		clampmap levelshots/depot_cc.tga
		depthFunc equal
		rgbGen identity
	}
}
