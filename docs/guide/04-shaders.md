# Shaders

A texture is a picture. A *shader* is a short text that says what the game and the compiler do with it: glow, let light
through, sound like metal, be a sky. A plain wall needs none.

## Your own textures

1. Make a folder of your own in `etmain/textures` of your home path, such as `etmain/textures/mymap`. Use the name of
   the map, so nobody else has the same.
2. Put pictures in it, as `.tga` or `.jpg`. Their sides must be 64, 128, 256, 512 or 1024; they need not be square.
3. Press **Refresh** in the texture browser. The folder `mymap` appears.

Use small letters and no spaces in all names. Windows does not care, but game servers on Linux do.

> **Keep in mind:** Other players do not have your files. They go into the `.pk3` together with the map.
> See [Release a map](../game/08-release.md).

## Your own shader

1. Make a text file `etmain/scripts/mymap.shader`.
2. Make a text file `etmain/scripts/shaderlist.txt` with one line: `mymap`. If the file exists, add the line to it.
3. Write the shader, for example one of those below.
4. Press **Refresh** in the texture browser.

The list is for the editor and the compiler: they read only the shader files that are named in a `shaderlist.txt`. Yours
is added to that of the game. The game itself reads all files, so leave the list out of the `.pk3`.

**Shift+click** a texture to edit its shader in the editor.

> **Keep in mind:** Name the file after your map. If the game has a shader file of the same name, such as `skies.shader`
> or `terrain.shader`, yours replaces it, and all shaders in it are gone.

### The parts of a shader

```
textures/mymap/floor
{
	qer_editorimage textures/mymap/floor.tga
	surfaceparm metalsteps
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/mymap/floor.tga
		blendFunc filter
	}
}
```

- The first line is the **name**. Faces use it like a texture. Never take a name that the game has: you would change the
  other maps too.
- `qer_...` is for the editor: here, the picture in the browser.
- `surfaceparm` is for the compiler: what the surface is.
- Each inner pair of braces is a **stage**, one picture. They are laid on each other in order. Here that is the light,
  then the picture multiplied with it (`filter`). This is what the game does for any plain texture.

After a change of `surfaceparm` or a `q3map_` line, compile again. Other changes show when the map is loaded again.

### Grating

Holes where the picture's alpha channel is dark. It needs a `.tga` with alpha.

```
textures/mymap/grating
{
	qer_editorimage textures/mymap/grating.tga
	surfaceparm trans
	surfaceparm alphashadow
	surfaceparm metalsteps
	cull none
	nomipmaps
	{
		map textures/mymap/grating.tga
		alphaFunc GE128
		depthWrite
		rgbGen identity
	}
	{
		map $lightmap
		rgbGen identity
		blendFunc filter
		depthFunc equal
	}
}
```

`alphashadow` gives it a shadow with holes, `cull none` shows it from both sides.

### A lamp that lights the room

```
textures/mymap/lamp
{
	qer_editorimage textures/mymap/lamp.tga
	surfaceparm nomarks
	q3map_surfacelight 2000
	{
		map $lightmap
		rgbGen identity
	}
	{
		map textures/mymap/lamp.tga
		blendFunc filter
	}
	{
		map textures/mymap/lamp.tga
		blendFunc add
	}
}
```

The whole face gives light in the colour of the picture. The last stage adds the picture once more without the light, so
it glows. Bigger faces give more light for the same number.

### Something that moves

```
textures/mymap/stream
{
	qer_editorimage textures/mymap/stream.tga
	qer_trans 0.6
	surfaceparm water
	surfaceparm trans
	surfaceparm nonsolid
	cull none
	{
		map textures/mymap/stream.tga
		blendFunc blend
		alphaGen const 0.6
		rgbGen identity
		tcMod scroll 0.1 0.02
	}
}
```

`tcMod scroll` moves the picture by that share of its size per second.

## Useful surfaceparms

| Word | Effect |
|---|---|
| `metalsteps`, `woodsteps`, `grasssteps`, `gravelsteps`, `carpetsteps`, `snowsteps`, `roofsteps` | Sound of steps |
| `nosteps` | No sound |
| `nomarks` | No bullet holes |
| `noimpact` | Shots vanish, as in the sky |
| `slick` | Slippery |
| `nodamage` | Falling on it does not hurt |
| `landmine` | Land mines can be laid here |
| `nodraw` | Not drawn |
| `nonsolid` | Walk through it |
| `trans` | Can be seen through: does not hide what is behind |
| `detail` | Always detail |

## More

The reference explains every word: [shader keywords](../reference/01-shader-keywords.md), [compiler
keywords](../reference/02-compiler-keywords.md) and [surface parameters](../reference/03-surface-parameters.md). To learn, open the shaders of the game: **Shift+click** any
texture with a dashed frame.
