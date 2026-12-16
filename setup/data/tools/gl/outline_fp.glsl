// the outlines in the 3D view: fainter with the distance, where they get dense

uniform float	u_far;	// the strength that is left far away, 1: no fading

varying vec3	var_position;

void	main()
{
	// by the logarithm: doubling the distance halves the size on the screen, wherever it starts
	float fade = clamp( log2( max( length( var_position ), 1.0 ) / 384.0 ) / 3.0, 0.0, 1.0 ); // 384 to 3072 units
	gl_FragColor = vec4( gl_Color.rgb, gl_Color.a * mix( 1.0, u_far, fade ) );
}
