uniform sampler2D u_tex;
varying vec4 v_uv;
varying vec4 v_col;

void main()
{
	vec4 tx = texture2D(u_tex, v_uv.xy);
	gl_FragColor = vec4(v_col.xyz, v_col.w * tx.w);
}
