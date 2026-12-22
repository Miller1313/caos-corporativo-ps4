// Flat 2D shapes on top of the picture (score lights).
attribute vec2 a_pos;
uniform vec4 u_rect;   // x, y, w, h in -1..1 screen space

void main()
{
	gl_Position = vec4(u_rect.x + a_pos.x * u_rect.z, u_rect.y + a_pos.y * u_rect.w, 0.0, 1.0);
}
