#include "sfx.h"
#include <random>

constexpr int RATE = 44100;
using Buf = std::vector<float>;
static std::mt19937 g(11);
static float rnd() { return (float)(int32_t)g() * (1.f / 2147483648.f); }
static float u01() { return (rnd() + 1) * .5f; }

struct Biquad { // band-pass
	float b0, a1, a2, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
	Biquad(float f, float q) {
		float w = 2 * (float)PI_ * f / RATE, al = std::sin(w) / (2 * q), a0 = 1 + al;
		b0 = al / a0;
		a1 = -2 * std::cos(w) / a0;
		a2 = (1 - al) / a0;
	}
	float operator()(float x) {
		float y = b0 * (x - x2) - a1 * y1 - a2 * y2;
		x2 = x1, x1 = x, y2 = y1, y1 = y;
		return y;
	}
};

static void ring(Buf &b, float f, float amp, float decay, float glide = 0) {
	float ph = 0, env = amp, k = std::exp(-1.f / RATE / decay), g2 = glide, gk = std::exp(-60.f / RATE);
	for (size_t i = 0; i < b.size() && env > 1e-5f; i++, env *= k, g2 *= gk) {
		ph += 2 * (float)PI_ * (f + g2) / RATE;
		b[i] += std::sin(ph) * env;
	}
}
static void noise(Buf &b, float f, float q, float amp, float decay, float attack = 0.0004f) {
	Biquad bp(f, q);
	float env = amp, k = std::exp(-1.f / RATE / decay);
	for (size_t i = 0; i < b.size() && env > 1e-5f; i++, env *= k) b[i] += bp(rnd()) * env * std::min(1.f, (float)i / RATE / attack);
}
/// Cheap stadium reflections.
static void echo(Buf &b, float amount) {
	Buf dry = b;
	const float D[] = { .031f, .047f, .071f, .098f, .137f, .181f };
	for (float d : D) {
		size_t n = (size_t)(d * RATE);
		float lp = 0, gain = amount * std::exp(-d * 9);
		for (size_t i = n; i < b.size(); i++) {
			lp += .25f * (dry[i - n] - lp);
			b[i] += lp * gain;
		}
	}
}
static Ref<AudioStreamWAV> wav(Buf &b, float peak, bool loop = false) {
	float m = 1e-6f;
	for (float x : b) m = std::max(m, std::fabs(x));
	PackedByteArray d;
	d.resize(b.size() * 2);
	uint8_t *w = d.ptrw();
	size_t fade = loop ? 0 : std::min<size_t>(400, b.size() / 4);
	for (size_t i = 0; i < b.size(); i++) {
		float x = b[i] / m * peak;
		if (fade && b.size() - i < fade) x *= (float)(b.size() - i) / fade;
		int16_t s = (int16_t)(std::max(-1.f, std::min(1.f, x)) * 32000);
		w[i * 2] = (uint8_t)(s & 0xff);
		w[i * 2 + 1] = (uint8_t)((s >> 8) & 0xff);
	}
	Ref<AudioStreamWAV> a;
	a.instantiate();
	a->set_format(AudioStreamWAV::FORMAT_16_BITS);
	a->set_mix_rate(RATE);
	a->set_data(d);
	if (loop) {
		a->set_loop_mode(AudioStreamWAV::LOOP_FORWARD);
		a->set_loop_end((int)b.size());
	}
	return a;
}
static Buf secs(float s) { return Buf((size_t)(s * RATE), 0.f); }

static Buf claps(float len, int count, float peak_at) {
	Buf b = secs(len);
	for (int c = 0; c < count; c++) {
		float t = std::min(len * .93f, len * std::pow(u01(), 1.5f) * .9f + peak_at * u01());
		Biquad bp(700 + 1700 * u01(), 1.1f + 1.2f * u01());
		size_t at = (size_t)(t * RATE), n = 520;
		float amp = (.25f + .75f * u01() * u01()) * std::exp(-t / (len * .42f));
		for (size_t i = 0; i < n && at + i < b.size(); i++, amp *= .99095f) b[at + i] += bp(rnd()) * amp;
	}
	return b;
}
/// A crowd of voices through vowel formants.
static void voices_into(Buf &b, int count, float f0, float glide, float f1, float f2, float attack, float decay, float amp) {
	Buf raw(b.size(), 0.f), env(b.size());
	for (size_t i = 0; i < env.size(); i++) env[i] = std::min(1.f, (float)i / RATE / attack) * std::exp(-(float)i / RATE / decay);
	for (int v = 0; v < count; v++) {
		float f = f0 * (.72f + .75f * u01()), ph = u01(), vib = 4 + 2 * u01(), vp = u01() * 6, inc = 0;
		size_t start = (size_t)(u01() * .14f * RATE);
		for (size_t i = 0; start + i < b.size(); i++) {
			if (i % 128 == 0) { // pitch only needs updating a few hundred times a second
				float t = (float)i / RATE;
				inc = f * (1 + glide * t + .012f * std::sin(vib * t * 6.28f + vp)) / RATE;
			}
			ph += inc;
			if (ph >= 1) ph -= 1;
			raw[start + i] += (ph - .5f) * env[i];
		}
	}
	Biquad a(f1, 4), c(f2, 5), d(2500, 2);
	for (size_t i = 0; i < b.size(); i++) {
		float x = raw[i] / count + rnd() * .012f * env[i];
		b[i] += (a(x) + .6f * c(x) + .15f * d(x)) * amp;
	}
}

void Sfx::build(Node *parent) {
	for (int i = 0; i < 3; i++) { // clean contact: ball thud, string ping, felt snap
		Buf b = secs(.42f);
		float k = .94f + .06f * i;
		ring(b, 175 * k, 1.0f, .020f, 120);
		ring(b, 545 * k, .55f, .030f);
		ring(b, 1120 * k, .20f, .016f);
		noise(b, 1900 * k, .8f, 2.0f, .0045f);
		noise(b, 420, 1.0f, 1.0f, .016f);
		echo(b, .55f);
		bank[HIT_A + i] = wav(b, .85f);
	}
	Buf b = secs(.36f); // brushed, softer
	ring(b, 210, .8f, .018f, 60);
	ring(b, 470, .25f, .020f);
	noise(b, 1300, .7f, 1.4f, .014f, .002f);
	echo(b, .45f);
	bank[HIT_SOFT] = wav(b, .60f);
	b = secs(.6f);
	ring(b, 130, 1.3f, .030f, 160);
	ring(b, 500, .6f, .034f);
	ring(b, 1050, .3f, .018f);
	noise(b, 2200, .7f, 3.0f, .006f);
	echo(b, .85f);
	bank[SMASH] = wav(b, .98f);
	b = secs(.22f);
	ring(b, 120, .9f, .016f, 90);
	noise(b, 700, .7f, 1.6f, .008f);
	echo(b, .30f);
	bank[BOUNCE] = wav(b, .50f);
	b = secs(.4f);
	noise(b, 260, .8f, 2.0f, .050f, .003f);
	noise(b, 1500, .6f, .5f, .025f, .003f);
	ring(b, 85, .4f, .05f);
	bank[NET] = wav(b, .55f);
	b = secs(.5f);
	ring(b, 95, 1, .05f, 40);
	noise(b, 330, .8f, 1.5f, .035f);
	echo(b, .6f);
	bank[FENCE] = wav(b, .60f);
	b = secs(.20f);
	{
		Biquad bp(900, 1.2f);
		for (size_t i = 0; i < b.size(); i++) b[i] = bp(rnd()) * std::pow(std::sin((float)PI_ * i / b.size()), 3.f);
	}
	bank[SWISH] = wav(b, .16f);
	b = secs(.13f);
	{
		float ph = 0;
		for (size_t i = 0; i < b.size(); i++) {
			float t = (float)i / b.size();
			ph += (1500 + 500 * t + 90 * rnd()) / RATE;
			b[i] = (std::sin(ph * 6.283f) + .4f * std::sin(ph * 12.57f)) * std::sin((float)PI_ * t) * (.6f + .4f * rnd());
		}
	}
	bank[SQUEAK] = wav(b, .12f);
	b = secs(.12f);
	noise(b, 210, 1, 1.4f, .018f, .002f);
	noise(b, 1900, .35f, .6f, .014f, .003f); // the sole brushing the court
	ring(b, 72, .5f, .020f);
	bank[STEP] = wav(b, .30f);
	b = claps(2.6f, 900, .25f);
	echo(b, .5f);
	bank[CLAP] = wav(b, .50f);
	b = claps(4.4f, 2600, .3f);
	{
		float m = 0;
		for (float x : b) m = std::max(m, std::fabs(x));
		for (float &x : b) x /= m;
		voices_into(b, 46, 330, .10f, 760, 1250, .10f, 1.3f, 5.0f);
	}
	echo(b, .6f);
	bank[ROAR] = wav(b, .80f);
	b = secs(1.5f);
	voices_into(b, 40, 235, -.26f, 430, 880, .09f, .45f, 5.0f);
	echo(b, .6f);
	bank[OOH] = wav(b, .55f);
	b = secs(.06f);
	ring(b, 1250, .6f, .010f);
	bank[TICK] = wav(b, .22f);
	{ // seamless crowd murmur
		const size_t n = RATE * 7, x = RATE;
		Buf r(n + x, 0.f);
		Biquad p1(320, 1.1f), p2(620, 1.3f), p3(1500, 1.0f);
		float m1 = 0, m2 = 0;
		for (size_t i = 0; i < r.size(); i++) {
			m1 += .00025f * (rnd() * 9 - m1), m2 += .0005f * (rnd() * 9 - m2);
			float w = rnd();
			r[i] = p1(w) * (1 + m1) + p2(w) * (.7f + m2) + p3(w) * .10f;
		}
		Buf out(n);
		for (size_t i = 0; i < n; i++) out[i] = i < x ? r[i] * ((float)i / x) + r[n + i] * (1 - (float)i / x) : r[i];
		bank[MURMUR] = wav(out, .5f, true);
	}
	for (int i = 0; i < 14; i++) {
		AudioStreamPlayer *v = memnew(AudioStreamPlayer);
		parent->add_child(v);
		voices.push_back(v);
	}
	ambience = memnew(AudioStreamPlayer);
	ambience->set_stream(bank[MURMUR]);
	parent->add_child(ambience);
	ambience->play();
	set_murmur(.2f);
}

void Sfx::set_murmur(float level) { ambience->set_volume_db((float)UtilityFunctions::linear_to_db(std::max(level, .0001f))); }

void Sfx::play(Id id, float volume, float pitch) {
	for (size_t i = 0; i < voices.size() && voices[next % voices.size()]->is_playing(); i++) next++; // the crowd isn't cut short by a footstep
	AudioStreamPlayer *v = voices[next++ % voices.size()];
	v->stop();
	v->set_stream(bank[id]);
	v->set_volume_db((float)UtilityFunctions::linear_to_db(std::max(volume, .0001f)));
	v->set_pitch_scale(pitch);
	v->play();
}
