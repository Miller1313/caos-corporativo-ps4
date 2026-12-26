// Lighting: sun with soft shadows, sky/floor ambient, specular shine, rim light, fog,
// tone mapping and gamma. Everything is written out in main() on purpose: the PS4GL
// shader translator handles one function best.
uniform sampler2D u_tex;
uniform sampler2D u_shadow;
uniform vec4 u_color;      // rgb: tint, a: 1
uniform vec4 u_mat;        // x: shine strength, y: shininess, z: emissive, w: reflect floor
uniform vec4 u_sunDir;     // xyz: direction towards the sun
uniform vec4 u_sunColor;   // rgb: sun colour * intensity, w: ambient strength
uniform vec4 u_camPos;     // xyz: camera position
uniform vec4 u_shadowInfo; // x: 1/size, y: bias
uniform vec4 u_fog;        // rgb: fog colour, w: distance where it starts
varying vec4 v_world;
varying vec4 v_normal;
varying vec4 v_uv;
varying vec4 v_shadow;

void main()
{
	vec3 n = normalize(v_normal.xyz);
	vec3 l = u_sunDir.xyz;
	vec3 v = normalize(u_camPos.xyz - v_world.xyz);
	vec3 h = normalize(l + v);

	vec4 texel = texture2D(u_tex, v_uv.xy);
	if (texel.w < 0.5) discard;   // leaves, fences: cut-out texture parts
	vec3 albedo = texel.xyz * texel.xyz * u_color.xyz;

	// shadow: nine taps (soft edges), depth decoded from RGBA8
	vec3 sc = v_shadow.xyz / v_shadow.w * 0.5 + 0.5;
	float z = sc.z - u_shadowInfo.y;
	float sOff = u_shadowInfo.x * 0.9;
	float lit = step(z, dot(texture2D(u_shadow, sc.xy), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(-sOff, -sOff)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(0.0, -sOff)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(sOff, -sOff)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(-sOff, 0.0)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(sOff, 0.0)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(-sOff, sOff)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(0.0, sOff)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit + step(z, dot(texture2D(u_shadow, sc.xy + vec2(sOff, sOff)), vec4(1.0, 0.003921569, 0.0000153787, 0.0000000603)));
	lit = lit * 0.1111111;
	float inside = step(0.0, sc.x) * step(sc.x, 1.0) * step(0.0, sc.y) * step(sc.y, 1.0);
	lit = mix(1.0, lit, inside);

	float ndl = max(dot(n, l), 0.0);
	float spec = pow(max(dot(n, h), 0.0), u_mat.y) * u_mat.x * (u_mat.y + 8.0) * 0.04;
	float fres = pow(1.0 - max(dot(n, v), 0.0), 5.0);

	vec3 skyAmb = vec3(0.55, 0.62, 0.72);
	vec3 groundAmb = vec3(0.30, 0.26, 0.22);
	vec3 amb = mix(groundAmb, skyAmb, n.y * 0.5 + 0.5) * u_sunColor.w;

	vec3 c = albedo * (amb + u_sunColor.xyz * ndl * lit);
	c = c + u_sunColor.xyz * spec * lit * ndl;
	c = c + skyAmb * fres * (0.08 + u_mat.x * 0.35);
	// reflections: shiny things (floors, metal, glass, water, cars) mirror the sky and the ground around them
	vec3 rv = n * (2.0 * dot(n, v)) - v;
	vec3 env = mix(groundAmb * 0.9, u_fog.xyz * 1.15 + vec3(0.05, 0.06, 0.08), clamp(rv.y * 0.6 + 0.5, 0.0, 1.0));
	float refl = clamp(u_mat.x * (0.10 + 0.75 * fres), 0.0, 0.55);
	c = mix(c, env * (0.55 + 0.45 * lit) * u_sunColor.w * 1.6, refl);
	// sun glint on very shiny surfaces
	c = c + u_sunColor.xyz * pow(max(dot(rv, l), 0.0), 200.0) * u_mat.x * 1.5 * lit;
	c = c + albedo * u_mat.z * 4.0;

	// soft distance fog (big office hall)
	float dist = length(u_camPos.xyz - v_world.xyz);
	float fog = clamp((dist - u_fog.w) * 0.02, 0.0, 0.45);
	c = mix(c, u_fog.xyz, fog);

	// filmic-ish tone mapping and gamma
	c = c / (c + vec3(0.75, 0.75, 0.75)) * 1.45;
	c = sqrt(max(c, vec3(0.0, 0.0, 0.0)));
	gl_FragColor = vec4(c, 1.0);
}
