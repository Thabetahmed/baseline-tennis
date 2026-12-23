shader_type spatial;
render_mode diffuse_burley;
// Courtside LED boards and big screens: a picture shown through a grid of lamps.
uniform sampler2D picture : source_color, filter_linear_mipmap_anisotropic, repeat_enable;
uniform vec2 lamps = vec2(1024.0, 64.0);
uniform vec4 window = vec4(0.0, 0.0, 1.0, 1.0); // offset, size
uniform float power = 1.0;
void fragment() {
	vec2 uv = window.xy + UV * window.zw;
	vec3 c = texture(picture, uv).rgb;
	vec2 g = UV * lamps, w = fwidth(g);
	vec2 d = abs(fract(g) - 0.5);
	float dot_ = smoothstep(0.52, 0.30, length(d));
	float near = clamp(1.0 - max(w.x, w.y) * 1.6, 0.0, 1.0);
	ALBEDO = vec3(0.012);
	EMISSION = c * power * mix(1.0, dot_ * 1.9, near);
	ROUGHNESS = 0.35;
}
