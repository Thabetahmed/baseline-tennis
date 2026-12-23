shader_type spatial;
render_mode diffuse_burley;
// Thousands of seated people. CUSTOM0 moves a body to a standing cheer, CUSTOM1 to clapping hands.
uniform float excite = 0.0;
uniform float flashes = 0.0; // phone cameras at night
varying vec3 tint;
varying float occ;
varying flat float spark;
void vertex() {
	float ph = INSTANCE_CUSTOM.x * 6.283, k = INSTANCE_CUSTOM.y, r = fract(k * 7.31), q = fract(k * 13.7);
	float e = excite * (0.65 + 0.7 * r);
	float up = smoothstep(0.62, 0.95, e) * step(q, 0.75);
	float clap = smoothstep(0.10, 0.30, e) * (1.0 - up) * (0.84 + 0.16 * sin(TIME * (17.0 + 7.0 * r) + ph));
	VERTEX += CUSTOM0.xyz * up + CUSTOM1.xyz * clap;
	VERTEX.y += abs(sin(TIME * (6.0 + 3.0 * r) + ph)) * 0.13 * up;
	float sway = sin(TIME * (0.5 + r) + ph) * 0.018 + sin(TIME * 0.23 + ph * 3.0) * 0.02;
	VERTEX.x += sway * max(VERTEX.y - 0.4, 0.0);
	// UV.x says which part this is: 0 shirt, 0.25 legs, 0.5 skin, 0.75 hair, 1 shoes
	float n1 = fract(k * 5.1), n2 = fract(k * 9.1), n3 = fract(k * 3.7);
	vec3 skin = mix(vec3(0.17, 0.085, 0.05), vec3(0.62, 0.40, 0.29), smoothstep(0.0, 0.55, n1));
	vec3 hair = mix(vec3(0.012, 0.010, 0.010), vec3(0.20, 0.11, 0.04), n3 * n3);
	if (n2 > 0.90) hair = vec3(0.32, 0.31, 0.30);
	if (n3 > 0.80) hair = mix(vec3(0.75, 0.76, 0.78), COLOR.rgb, step(0.92, n3)); // caps
	vec3 legs = n2 < 0.45 ? vec3(0.035, 0.05, 0.10) : (n2 < 0.7 ? vec3(0.03) : (n2 < 0.88 ? vec3(0.26, 0.20, 0.13) : skin));
	tint = COLOR.rgb;
	if (UV.x > 0.9) tint = vec3(0.12); else if (UV.x > 0.7) tint = hair; else if (UV.x > 0.4) tint = skin; else if (UV.x > 0.2) tint = legs;
	else if (n1 > 0.78) tint *= 0.55 + 0.45 * step(0.5, fract(VERTEX.y * 9.0)); // striped shirts
	occ = mix(0.35, 1.0, smoothstep(0.10, 0.85, VERTEX.y));
	spark = step(0.99985 - 0.0006 * excite, fract(sin(dot(vec2(floor(TIME * 9.0), k * 91.7), vec2(12.9898, 78.233))) * 43758.5453)) * flashes * step(0.4, UV.x) * step(UV.x, 0.6);
}
void fragment() {
	ALBEDO = tint * occ;
	ROUGHNESS = 0.9;
	SPECULAR = 0.15;
	AO = occ;
	AO_LIGHT_AFFECT = 0.5;
	EMISSION = vec3(0.85, 0.92, 1.0) * spark * 30.0;
}
