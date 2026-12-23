shader_type spatial;
render_mode unshaded, depth_draw_never, shadows_disabled, blend_mix;
// The soft dark patch where a shoe meets the ground. Strength comes from INSTANCE uniforms, so one material does for everybody.
instance uniform float strength = 0.5;
void fragment() {
	float r = length(UV - 0.5) * 2.0;
	ALBEDO = vec3(0.0, 0.004, 0.01);
	ALPHA = strength * pow(clamp(1.0 - r, 0.0, 1.0), 1.4);
}
