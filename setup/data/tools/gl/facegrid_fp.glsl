// the editing grid on brush faces: light lines with a dark edge, to show on any texture

varying vec2	var_grid;
uniform float	u_strength;

// x: the line, y: its edge; faded out where the lines get dense
vec2	gridLines( vec2 position )
{
	vec2 perPixel = max( sqrt( dFdx( position ) * dFdx( position ) + dFdy( position ) * dFdy( position ) ), vec2( 1e-6 ) );
	vec2 pixels = abs( fract( position - 0.5 ) - 0.5 ) / perPixel;
	vec2 fade = smoothstep( 5.0, 18.0, 1.0 / perPixel );
	vec2 line = clamp( 1.25 - pixels, 0.0, 1.0 ) * fade;
	vec2 edge = clamp( 2.5 - pixels, 0.0, 1.0 ) * fade;
	return vec2( max( line.x, line.y ), max( edge.x, edge.y ) );
}

void	main()
{
	vec2 lines = max( gridLines( var_grid ) * 0.3, gridLines( var_grid / 8.0 ) * 0.6 );
	float dark = lines.y * 0.7 * ( 1.0 - lines.x );
	float alpha = lines.x + dark;
	gl_FragColor = vec4( vec3( lines.x / max( alpha, 1e-6 ) ), alpha * u_strength );
}
