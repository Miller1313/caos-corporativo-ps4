// Menus and HUD: pixel coordinates (1920x1080), texture from the font atlas, colour per vertex.
attribute vec2 a_pos;
attribute vec2 a_uv;
attribute vec4 a_col;
uniform vec4 u_screen;   // x: 2/width, y: 2/height
varying vec4 v_uv;
varying vec4 v_col;

void main()
{
	gl_Position = vec4(a_pos.x * u_screen.x - 1.0, 1.0 - a_pos.y * u_screen.y, 0.0, 1.0);
	v_uv = vec4(a_uv, 0.0, 0.0);
	v_col = a_col;
}
