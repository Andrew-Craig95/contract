shader_type canvas_item;
// A rifle scope: black tube, lit rim, fine cross with range marks, and an eye shadow that swims as you swing.

uniform float aspect = 1.78;
uniform float height = 900.0;
uniform float blur = 0.0;     // 0 standing still, 1 walking
uniform float dark = 0.0;     // still coming up to the eye
uniform vec2 drift = vec2(0.0);

const float RIM = 0.455;      // radius of the glass, in screen heights

float line(float d, float half_width, float soft) {
	return 1.0 - smoothstep(half_width, half_width + soft, abs(d));
}

void fragment() {
	vec2 p = (UV - 0.5) * vec2(aspect, 1.0);
	float px = 1.0 / height;
	float r = length(p);
	float soft = px * (0.8 + blur * 7.0);
	float ink = 1.0 / (1.0 + blur * 1.6);

	// Fine cross, thick posts from the outside in, a gap at the very middle for the dot
	float thin = max(line(p.x, px * 0.7, soft), line(p.y, px * 0.7, soft)) * step(0.008, r);
	float posts = max(line(p.y, px * 3.2, soft) * step(0.2, abs(p.x)), line(p.x, px * 3.2, soft) * step(0.2, p.y));
	float marks = 0.0;
	for (int i = 1; i <= 4; i++) {
		float at = float(i) * 0.04;
		marks = max(marks, line(abs(p.x) - at, px * 0.7, soft) * step(abs(p.y), i == 2 || i == 4 ? 0.010 : 0.006));
		marks = max(marks, line(p.y - at, px * 0.7, soft) * step(abs(p.x), i == 2 || i == 4 ? 0.010 : 0.006));
	}
	float cross_ink = clamp(max(max(thin * 0.9, posts), marks), 0.0, 1.0) * ink;
	float dot_ink = (1.0 - smoothstep(px * 1.6, px * 2.8 + soft * 0.5, r)) * ink;

	// Shadow from the eye not sitting dead centre behind the glass
	float eye = smoothstep(0.30, RIM + 0.03, length(p - drift * 1.6));
	float shade = max(eye * eye * 0.96, dark);

	vec3 colour = vec3(0.0);
	float alpha = max(shade, 0.05);                   // the glass itself takes a little light
	colour = mix(vec3(0.02, 0.05, 0.06), vec3(0.0), shade);
	alpha = max(alpha, cross_ink);
	colour = mix(colour, vec3(0.01), cross_ink);
	alpha = max(alpha, dot_ink);
	colour = mix(colour, vec3(1.0, 0.12, 0.08), dot_ink * (1.0 - dark));

	// The tube
	float tube = smoothstep(RIM - px, RIM + px, r);
	float edge = smoothstep(RIM, RIM + 0.004, r) * (1.0 - smoothstep(RIM + 0.004, RIM + 0.03, r));
	float light = 0.10 + 0.16 * clamp(dot(normalize(p + vec2(1e-5)), normalize(vec2(-0.6, -0.8))), 0.0, 1.0);
	colour = mix(colour, vec3(light) * edge * vec3(0.9, 0.95, 1.0), tube);
	alpha = max(alpha, tube);
	COLOR = vec4(colour, alpha);
}
