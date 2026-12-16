// the outlines in the 3D view: see outline_fp.glsl

varying vec3	var_position;	// as seen from the eye

void	main()
{
	gl_Position = ftransform();
	gl_FrontColor = gl_Color;
	var_position = ( gl_ModelViewMatrix * gl_Vertex ).xyz;
}
