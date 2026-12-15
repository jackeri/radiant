// the editing grid on brush faces: see facegrid_fp.glsl

uniform mat4	u_local_to_world;
uniform vec3	u_origin;	// a crossing of major lines near the viewer: keeps the coordinates small, thus exact
uniform float	u_grid;

varying vec2	var_grid;	// position on the face in grid units

void	main()
{
	gl_Position = ftransform();

	vec3 position = ( ( u_local_to_world * gl_Vertex ).xyz - u_origin ) / u_grid;
	// the lines of the two axes the face lies along; the factors settle faces at 45 degrees
	vec3 normal = abs( mat3( u_local_to_world[0].xyz, u_local_to_world[1].xyz, u_local_to_world[2].xyz ) * gl_Normal ) * vec3( 1.0, 1.001, 1.002 );
	if ( normal.z >= normal.x && normal.z >= normal.y )
		var_grid = position.xy;
	else if ( normal.y >= normal.x )
		var_grid = position.xz;
	else
		var_grid = position.yz;
}
