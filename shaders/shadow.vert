// Shadow pass: draws the scene from the sun and stores the depth.
attribute vec3 a_pos;
attribute vec3 a_normal;
attribute vec2 a_uv;
uniform mat4 u_lightMvp;
varying vec4 v_depth;

void main()
{
	vec4 p = u_lightMvp * vec4(a_pos, 1.0);
	gl_Position = p;
	v_depth = vec4(p.z / p.w * 0.5 + 0.5, 0.0, 0.0, 0.0);
}
