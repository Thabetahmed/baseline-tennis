shader_type spatial;
render_mode cull_disabled, diffuse_burley, alpha_to_coverage;
uniform sampler2D tex : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec3 tint : source_color = vec3(0.2, 0.12, 0.07);
uniform float bright = 2.0;
uniform float cutoff = 0.45;
void fragment() {
	vec4 t = texture(tex, UV);
	float l = dot(t.rgb, vec3(0.299, 0.587, 0.114));
	ALBEDO = tint * clamp(0.35 + l * bright, 0.0, 2.2);
	ALPHA = t.a;
	ALPHA_SCISSOR_THRESHOLD = cutoff;
	ALPHA_ANTIALIASING_EDGE = 0.3;
	ALPHA_TEXTURE_COORDINATE = UV * vec2(textureSize(tex, 0));
	ROUGHNESS = 0.5;
	SPECULAR = 0.35;
	ANISOTROPY = 0.6;
}
