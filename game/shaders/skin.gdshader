shader_type spatial;
render_mode sss_mode_skin, specular_schlick_ggx;
uniform sampler2D albedo_tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 tint : source_color = vec3(1.0);
uniform float sweat = 0.3;
float hash(vec2 p) { p = fract(p * vec2(123.34, 456.21)); p += dot(p, p + 45.32); return fract(p.x * p.y); }
float noise(vec2 p) {
	vec2 i = floor(p), f = fract(p);
	f = f * f * (3.0 - 2.0 * f);
	return mix(mix(hash(i), hash(i + vec2(1, 0)), f.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), f.x), f.y);
}
void fragment() {
	vec3 c = texture(albedo_tex, UV).rgb;
	ALBEDO = c * tint;
	float n = noise(UV * 900.0), m = noise(UV * 40.0);
	ROUGHNESS = mix(0.58, 0.36, sweat * m) + 0.10 * n;
	SPECULAR = 0.45;
	SSS_STRENGTH = 0.28;
}
