shader_type spatial;
render_mode cull_disabled, shadows_disabled;
void fragment() {
	vec2 g = UV / 0.045, w = fwidth(g);
	vec2 d = abs(fract(g - 0.5) - 0.5);
	vec2 t = clamp((0.055 + w * 0.5 - d) / max(w, vec2(1e-4)), 0.0, 1.0);
	float cover = max(t.x, t.y);
	cover = mix(cover, 0.28, clamp(max(w.x, w.y) * 1.4 - 0.4, 0.0, 1.0)); // far away it reads as a veil
	ALBEDO = vec3(0.025);
	ALPHA = cover * 0.92;
	ROUGHNESS = 0.9;
}
