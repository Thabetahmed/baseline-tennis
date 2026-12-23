shader_type spatial;
render_mode diffuse_burley, specular_schlick_ggx;
// Real court markings drawn from their official dimensions, so lines stay sharp at any distance.
uniform vec3 inner : source_color = vec3(0.10, 0.27, 0.52);
uniform vec3 outer : source_color = vec3(0.09, 0.33, 0.30);
uniform int kind = 0; // 0 hard, 1 clay, 2 grass
uniform vec4 marks[12]; // ball marks: x, z, angle, strength
uniform sampler2D detail : filter_linear_mipmap_anisotropic, repeat_enable; // RG bumps, B patches, A height
uniform sampler2D lettering : filter_linear_mipmap_anisotropic, repeat_disable; // painted tournament name
uniform sampler2D scuffs : filter_linear_mipmap_anisotropic, repeat_disable; // slides and footprints, built up during play
varying vec3 wp;

float rect(vec2 p, vec2 lo, vec2 hi, vec2 aa) {
	vec2 c = (lo + hi) * 0.5, h = (hi - lo) * 0.5;
	vec2 d = (h - abs(p - c)) / aa + 0.5;
	return clamp(d.x, 0.0, 1.0) * clamp(d.y, 0.0, 1.0);
}
void vertex() { wp = (MODEL_MATRIX * vec4(VERTEX, 1.0)).xyz; }
void fragment() {
	vec2 p = wp.xz, a = abs(p);
	vec2 aa = max(fwidth(p), vec2(0.0005));
	vec4 d1 = texture(detail, p * 0.5), d2 = texture(detail, p.yx * 0.071 + 0.37);
	float big = d2.b - 0.5, small = d1.b - 0.5, h = d1.a - 0.5;
	float mid = texture(detail, p * 0.19 + 0.13).b - 0.5;
	float in_court = rect(a, vec2(-9.0), vec2(5.485, 11.885), aa);
	vec3 col = mix(outer, inner, in_court);
	vec4 sc = texture(scuffs, vec2(p.x / 20.0 + 0.5, p.y / 40.0 + 0.5));
	float rough, bump, base = smoothstep(2.2, 0.0, abs(a.y - 12.2)) * smoothstep(5.2, 1.0, a.x); // where players stand
	if (kind == 0) {
		col *= 1.0 + 0.10 * small + 0.16 * big + 0.10 * mid;
		col = mix(col, col * 1.18 + 0.008, base * 0.35 * (0.6 + big)); // polished by play
		rough = 0.50 + 0.10 * h + 0.10 * mid - 0.06 * base;
		bump = 0.35;
	} else if (kind == 1) {
		col *= 1.0 + 0.24 * small + 0.36 * big + 0.24 * mid;
		col = mix(col, col * vec3(0.80, 0.76, 0.74), base * (0.35 + big));
		col = mix(col, col * vec3(1.16, 1.18, 1.20) + 0.012, sc.g);
		col *= 1.0 - 0.45 * sc.r;
		rough = 0.95;
		bump = 0.9;
	} else {
		float stripe = smoothstep(-0.10, 0.10, sin(p.y * 1.32)); // mowing direction
		float fres = 1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0);
		col *= mix(0.80, 1.10, stripe) * (1.0 + 0.55 * h + 0.24 * big + 0.16 * mid);
		col = mix(col, col * vec3(1.25, 1.12, 0.60), clamp(0.35 + 1.4 * mid, 0.0, 1.0) * 0.35); // tired, yellower blades
		float wear = clamp(base * 1.15 * (0.62 + 1.3 * mid + 0.9 * small) + sc.r * 0.35, 0.0, 1.0);
		col = mix(col, vec3(0.30, 0.225, 0.105) * (1.0 + 0.5 * small + 0.3 * h), wear * 0.82);
		col += vec3(0.010, 0.016, 0.004) * fres;
		rough = 0.88;
		bump = 1.0 - 0.4 * wear;
	}
	// tournament name behind each baseline
	float along = (a.y - 14.05) / 2.4;
	vec2 lt = vec2(p.x / 9.6 + 0.5, p.y > 0.0 ? along : 1.0 - along); // both read the right way up on television
	if (lt.y > 0.0 && lt.y < 1.0 && lt.x > 0.0 && lt.x < 1.0) {
		float ink = texture(lettering, lt).r;
		float worn = kind == 0 ? 0.55 : (kind == 1 ? 0.22 : 0.0);
		col = mix(col, vec3(0.80, 0.84, 0.88), ink * worn * (0.9 + 0.5 * small));
	}
	float l = 0.0;
	l = max(l, rect(a, vec2(4.065, -1.0), vec2(4.115, 11.885), aa));
	l = max(l, rect(a, vec2(5.435, -1.0), vec2(5.485, 11.885), aa));
	l = max(l, rect(a, vec2(-1.0, 11.785), vec2(5.485, 11.885), aa));
	l = max(l, rect(a, vec2(-1.0, 6.35), vec2(4.115, 6.40), aa));
	l = max(l, rect(a, vec2(-1.0, -1.0), vec2(0.025, 6.40), aa));
	l = max(l, rect(a, vec2(-1.0, 11.685), vec2(0.025, 11.885), aa));
	float worn = kind == 0 ? 0.97 : clamp(0.90 + 0.6 * small + 0.5 * mid - (kind == 1 ? 0.5 * sc.g : 0.3 * base), 0.35, 1.0);
	col = mix(col, vec3(0.86, 0.87, 0.86) * (1.0 + 0.10 * small), l * worn);
	for (int i = 0; i < 12; i++) {
		if (marks[i].w > 0.0) {
			vec2 m = p - marks[i].xy;
			float c = cos(marks[i].z), s = sin(marks[i].z);
			m = vec2(m.x * c - m.y * s, m.x * s + m.y * c) / vec2(0.030, 0.052);
			float r = length(m) + 0.5 * small;
			float hit = smoothstep(1.15, 0.80, r), rim = smoothstep(0.35, 0.0, abs(r - 1.22));
			col = mix(col, kind == 1 ? inner * 0.46 : col * 0.50, hit * marks[i].w);
			if (kind == 1) col = mix(col, inner * 1.35, rim * 0.5 * marks[i].w);
		}
	}
	vec2 nn = (d1.rg - 0.5) * 2.0 * bump * clamp(1.4 - max(aa.x, aa.y) * 40.0, 0.0, 1.0);
	NORMAL = normalize((VIEW_MATRIX * vec4(normalize(vec3(nn.x, 1.0, nn.y)), 0.0)).xyz);
	ALBEDO = clamp(col, vec3(0.0), vec3(1.0));
	ROUGHNESS = clamp(rough, 0.05, 1.0);
	SPECULAR = kind == 0 ? 0.42 : 0.10;
}
