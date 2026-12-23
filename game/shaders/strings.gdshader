shader_type spatial;
render_mode cull_disabled, shadows_disabled;
uniform vec3 logo : source_color = vec3(0.1);
void fragment() {
	// 16 x 19 string bed, thinned out softly when it is far away; UV is centred, in metres
	vec2 g = UV / vec2(0.0145, 0.0165), w = fwidth(g);
	vec2 d = abs(fract(g) - 0.5);
	vec2 t = clamp((0.075 + w * 0.5 - (0.5 - d)) / max(w, vec2(1e-4)), 0.0, 1.0);
	float cover = max(t.x, t.y);
	cover = mix(cover, 0.26, clamp(max(w.x, w.y) * 1.4 - 0.4, 0.0, 1.0));
	vec2 q = UV / vec2(0.055, 0.075);
	float ring = 1.0 - smoothstep(0.10, 0.16, abs(length(q) - 0.8));
	ring = max(ring, (1.0 - smoothstep(0.08, 0.13, abs(q.x))) * step(abs(q.y), 0.8));
	ALBEDO = mix(vec3(0.90, 0.92, 0.88), logo, ring);
	ALPHA = cover * 0.95;
	ROUGHNESS = 0.4;
}
