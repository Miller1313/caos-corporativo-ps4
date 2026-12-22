// Main pass: world position, normal, texture coordinates and shadow-map position.
attribute vec3 a_pos;
attribute vec3 a_normal;
attribute vec2 a_uv;
uniform mat4 u_mvp;
uniform mat4 u_model;
uniform mat4 u_lightMvp;
uniform vec4 u_uvScale;
varying vec4 v_world;
varying vec4 v_normal;
varying vec4 v_uv;
varying vec4 v_shadow;

void main()
{
	vec4 w = u_model * vec4(a_pos, 1.0);
	vec4 n = u_model * vec4(a_normal, 0.0);
	v_world = w;
	v_normal = vec4(n.xyz, 0.0);
	v_uv = vec4(a_uv.x * u_uvScale.x, a_uv.y * u_uvScale.y, 0.0, 0.0);
	v_shadow = u_lightMvp * vec4(a_pos, 1.0);
	gl_Position = u_mvp * vec4(a_pos, 1.0);
}
