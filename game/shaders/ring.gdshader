shader_type spatial;
render_mode unshaded, depth_draw_never, shadows_disabled, blend_mix;
uniform vec4 color : source_color = vec4(1.0);
uniform float inner = 0.8;
uniform float fill = 0.0;
void fragment() {
	float r = length(UV - 0.5) * 2.0, w = fwidth(r);
	float a = smoothstep(1.0, 1.0 - 2.0 * w, r) * max(smoothstep(inner - w, inner + w, r), fill);
	ALBEDO = color.rgb;
	ALPHA = a * color.a;
}
