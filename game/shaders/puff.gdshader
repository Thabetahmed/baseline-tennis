shader_type spatial;
render_mode blend_mix, depth_draw_never, cull_disabled, shadows_disabled, diffuse_lambert_wrap;
// Soft dust that always faces the camera.
uniform vec4 tint : source_color = vec4(0.7, 0.4, 0.2, 0.5);
varying float life;
void vertex() {
	float s = length(MODEL_MATRIX[0].xyz);
	MODELVIEW_MATRIX = VIEW_MATRIX * mat4(INV_VIEW_MATRIX[0] * s, INV_VIEW_MATRIX[1] * s, INV_VIEW_MATRIX[2] * s, MODEL_MATRIX[3]);
	MODELVIEW_NORMAL_MATRIX = mat3(MODELVIEW_MATRIX);
	life = COLOR.a;
}
void fragment() {
	vec2 q = UV * 2.0 - 1.0;
	float r = length(q) + 0.12 * sin(q.x * 7.0 + q.y * 5.0);
	ALBEDO = tint.rgb;
	ALPHA = smoothstep(1.0, 0.15, r) * tint.a * life;
	NORMAL = normalize(vec3(q * 0.6, 1.0));
	ROUGHNESS = 1.0;
	SPECULAR = 0.0;
}
