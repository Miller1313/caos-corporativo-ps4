// Packs the depth (0..1) into the four 8-bit channels of the shadow map.
varying vec4 v_depth;

void main()
{
	vec4 enc = fract(vec4(1.0, 255.0, 65025.0, 16581375.0) * v_depth.x);
	enc = enc - enc.yzww * vec4(0.003921569, 0.003921569, 0.003921569, 0.0);
	gl_FragColor = enc;
}
