shader_type spatial;
render_mode cull_disabled, diffuse_burley;
// One fabric for every kit: a painted mask picks the colours, the baked folds give the shape.
uniform sampler2D mask : filter_linear_mipmap_anisotropic;
uniform sampler2D folds : hint_normal, filter_linear_mipmap_anisotropic;
uniform sampler2D shade : filter_linear_mipmap_anisotropic;
uniform vec3 main_col : source_color = vec3(0.2, 0.5, 0.9);
uniform vec3 second_col : source_color = vec3(0.1);
uniform vec3 accent_col : source_color = vec3(1.0);
uniform vec3 shorts_col : source_color = vec3(0.1);
void fragment() {
	vec3 m = texture(mask, UV).rgb;
	vec3 c = mix(mix(main_col, second_col, m.g), shorts_col, step(0.5, m.b));
	c = mix(c, accent_col, m.r);
	float ao = texture(shade, UV).r;
	vec2 weave = sin(UV * 2600.0), w = fwidth(UV * 2600.0);
	float detail = weave.x * weave.y * clamp(1.0 - max(w.x, w.y) * 0.5, 0.0, 1.0);
	ALBEDO = c * mix(0.55, 1.0, ao) * (1.0 + 0.08 * detail);
	NORMAL_MAP = texture(folds, UV).rgb;
	NORMAL_MAP_DEPTH = 1.5;
	if (!FRONT_FACING) { NORMAL = -NORMAL; ALBEDO *= 0.45; }
	ROUGHNESS = 0.82;
	SPECULAR = 0.25;
	RIM = 0.25;
	RIM_TINT = 0.7;
	AO = ao;
	AO_LIGHT_AFFECT = 0.35;
}
