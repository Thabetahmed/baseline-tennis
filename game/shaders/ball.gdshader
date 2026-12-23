shader_type spatial;
varying vec3 n0;
void vertex() { n0 = normalize(VERTEX); }
float hash(vec3 p) { return fract(sin(dot(p, vec3(12.9898, 78.233, 37.719))) * 43758.5453); }
void fragment() {
	vec3 n = normalize(n0);
	float seam = abs(n.z * 0.95 + 0.70 * (n.x * n.x - n.y * n.y));
	float w = max(fwidth(seam), 0.02);
	float line = 1.0 - smoothstep(0.045, 0.045 + w * 1.5, seam);
	float fuzz = hash(floor(n * 60.0));
	float rim = pow(1.0 - clamp(dot(NORMAL, VIEW), 0.0, 1.0), 2.0);
	vec3 felt = vec3(0.62, 0.80, 0.045) * (0.86 + 0.28 * fuzz);
	ALBEDO = mix(felt, vec3(0.86, 0.88, 0.82), line);
	EMISSION = felt * (0.30 + 0.25 * rim); // keeps it readable against the crowd
	ROUGHNESS = 1.0;
	SPECULAR = 0.05;
}
