// Particles: soft sprites from the atlas, already facing the camera (built on the CPU).
attribute vec3 a_pos;
attribute vec2 a_uv;
attribute vec4 a_col;
uniform mat4 u_mvp;
varying vec4 v_uv;
varying vec4 v_col;

void main()
{
	gl_Position = u_mvp * vec4(a_pos, 1.0);
	v_uv = vec4(a_uv, 0.0, 0.0);
	v_col = a_col;
}
