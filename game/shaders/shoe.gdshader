shader_type spatial;
render_mode cull_disabled;
uniform sampler2D tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 accent : source_color = vec3(0.8, 1.0, 0.2);
uniform float lift = 0.75;
void fragment() {
	vec3 c = texture(tex, UV).rgb;
	float l = dot(c, vec3(0.299, 0.587, 0.114)), green = clamp((c.g - max(c.r, c.b)) * 9.0, 0.0, 1.0);
	c = mix(vec3(l), vec3(1.0), 0.0);
	c = mix(c, 0.10 + c * 1.15, lift); // white uppers, dark sole
	ALBEDO = mix(c, accent * (0.35 + 1.4 * l), green);
	ROUGHNESS = 0.55;
}
