#include "movement.h"
#include <godot_cpp/classes/file_access.hpp>

// ------------------------------------------------------------------ the library

// what matters when looking for the next piece: the way ahead, the way the body faces, where the feet are and how they move
static const float WEIGHT[Library::F] = {
	1.5f, 1.5f, 1.3f, 1.3f, 1.0f, 1.0f, .7f, .7f, .9f, .9f, .9f, .9f,
	2.0f, 1.2f, 2.0f, 2.0f, 1.2f, 2.0f, .20f, .12f, .20f, .20f, .12f, .20f, .55f, .55f
};

const Library &Library::get() {
	static Library l;
	if (l.data.empty()) l.load();
	return l;
}

void Library::load() {
	PackedByteArray b = FileAccess::get_file_as_bytes("res://models/motion.bin");
	const uint8_t *p = b.ptr();
	auto u = [&](int64_t at) { uint32_t v; memcpy(&v, p + at, 4); return (int)v; };
	if (b.size() < 20 || memcmp(p, "BMOT", 4) || u(4) != 1 || u(16) != Gait::N || b.size() < 20 + 12ll * u(8) + 4ll * Gait::N * u(12)) {
		UtilityFunctions::printerr("Missing or damaged: models/motion.bin");
		return;
	}
	int nc = u(8), n = u(12);
	for (int i = 0; i < nc; i++) clips.push_back({ u(20 + 12 * i), u(24 + 12 * i), u(28 + 12 * i) });
	data.resize((size_t)n * Gait::N);
	memcpy(data.data(), p + 20 + 12 * nc, data.size() * 4);
	owner.resize(n);
	feat.assign((size_t)n * F, 0);
	const float DT = 1 / FPS;
	for (int c = 0; c < nc; c++) {
		const Clip &k = clips[c];
		std::vector<Vector3> way(k.count + 40); // x, z, heading along the clip, carried on a little past its end
		Vector3 w;
		for (int i = 0; i < (int)way.size(); i++) {
			way[i] = w;
			const float *g = &data[(size_t)(k.first + std::min(i, k.count - 1)) * Gait::N];
			float s = std::sin(w.z), co = std::cos(w.z), vx = g[Gait::MOVE], vz = g[Gait::MOVE + 1];
			w += Vector3((co * vx + s * vz) * DT, (-s * vx + co * vz) * DT, i < k.count ? g[Gait::MOVE + 2] * DT : 0);
		}
		for (int i = 0; i < k.count; i++) {
			owner[k.first + i] = c;
			const float *g = &data[(size_t)(k.first + i) * Gait::N], *a = &data[(size_t)(k.first + std::max(i - 1, 0)) * Gait::N], *z = &data[(size_t)(k.first + std::min(i + 1, k.count - 1)) * Gait::N];
			float *f = &feat[(size_t)(k.first + i) * F], s = std::sin(way[i].z), co = std::cos(way[i].z), span = (float)(std::min(i + 1, k.count - 1) - std::max(i - 1, 0)) * DT;
			for (int h = 0; h < 3; h++) {
				Vector3 d = way[i + 12 * (h + 1)] - way[i];
				f[2 * h] = d.x * co - d.y * s, f[2 * h + 1] = d.x * s + d.y * co;
				f[6 + 2 * h] = std::sin(d.z), f[7 + 2 * h] = std::cos(d.z);
			}
			for (int j = 0; j < 6; j++) f[12 + j] = g[Gait::BALL + j], f[18 + j] = (z[Gait::BALL + j] - a[Gait::BALL + j]) / std::max(span, DT);
			f[24] = g[Gait::MOVE], f[25] = g[Gait::MOVE + 1];
			for (int j = 0; j < F; j++) f[j] *= WEIGHT[j];
		}
	}
}

static void flip(Gait &g) {
	for (int o = 0; o < Gait::CONTACT; o += 3) g.v[o] = -g.v[o];
	for (int o : { Gait::BALL, Gait::TOE, Gait::KNEE, Gait::HAND, Gait::ELBOW })
		for (int k = 0; k < 3; k++) std::swap(g.v[o + k], g.v[o + 3 + k]);
	std::swap(g.v[Gait::CONTACT], g.v[Gait::CONTACT + 1]);
	g.v[Gait::MOVE] = -g.v[Gait::MOVE], g.v[Gait::MOVE + 2] = -g.v[Gait::MOVE + 2];
}

void Library::sample(float at, bool mirror, Gait &g) const {
	int i = std::min(std::max((int)at, 0), (int)owner.size() - 1);
	const Clip &c = clips[owner[i]];
	int j = std::min(i + 1, c.first + c.count - 1);
	float t = satf(at - i);
	const float *a = &data[(size_t)i * Gait::N], *b = &data[(size_t)j * Gait::N];
	for (int k = 0; k < Gait::N; k++) g.v[k] = a[k] + (b[k] - a[k]) * t;
	if (mirror) flip(g);
}

static Library::Ask mirrored(const Library::Ask &q) {
	Library::Ask m = q;
	for (int k : { 0, 2, 4, 6, 8, 10, 24 }) m.f[k] = -q.f[k];
	for (int o : { 12, 18 })
		for (int k = 0; k < 3; k++) m.f[o + k] = q.f[o + 3 + k] * (k ? 1.f : -1.f), m.f[o + 3 + k] = q.f[o + k] * (k ? 1.f : -1.f);
	return m;
}

float Library::cost(const Ask &q0, int pose, bool mirror) const {
	Ask q = mirror ? mirrored(q0) : q0;
	const float *f = &feat[(size_t)pose * F];
	float s = 0;
	for (int k = 0; k < F; k++) s += (f[k] - q.f[k] * WEIGHT[k]) * (f[k] - q.f[k] * WEIGHT[k]);
	return s;
}

float Library::find(const Ask &q0, int skip, bool skip_mirror, int &pose, bool &mirror) const {
	float best = 1e9f;
	for (int m = 0; m < 2; m++) {
		Ask q = m ? mirrored(q0) : q0;
		for (int k = 0; k < F; k++) q.f[k] *= WEIGHT[k];
		for (const Clip &c : clips) {
			if (c.tag != q.tag) continue;
			for (int i = c.first; i < c.first + c.count - 14; i += 2) {
				if (std::abs(i - skip) < 14 && (m == 1) == skip_mirror) continue;
				const float *f = &feat[(size_t)i * F];
				float s = 0;
				for (int k = 0; k < F; k++) s += (f[k] - q.f[k]) * (f[k] - q.f[k]);
				if (s < best) best = s, pose = i, mirror = m == 1;
			}
		}
	}
	return best;
}

// ------------------------------------------------------------------ hips and feet

struct Turned {
	Vector3 r, f;
	Turned(const Mover::Goal &g, float a) : r(g.right * std::cos(a) - g.fwd * std::sin(a)), f(g.fwd * std::cos(a) + g.right * std::sin(a)) {}
	Vector3 out(Vector3 l) const { return r * l.x + Vector3(0, l.y, 0) + f * l.z; }
	Vector3 in(Vector3 w) const { return Vector3(w.dot(r), w.y, w.dot(f)); }
};
static float wrap(float a) { return std::remainder(a, (float)(2 * PI_)); }
static Vector3 flat(Vector3 v) { v.y = 0; return v.length_squared() > 1e-8f ? v.normalized() : Vector3(0, 0, 1); }

void Mover::ask(const Goal &g, Library::Ask &q) const {
	Turned t(g, heading);
	float speed = g.vel.length(), squeeze = speed > 4.6f ? 4.6f / speed : 1; // faster than anyone in the library: ask for their fastest and play it quicker
	for (int h = 0; h < 3; h++) {
		Vector3 d = t.in(g.ahead[h] - g.pos) * (squeeze / g.hip_h);
		float a = wrap(g.heading - heading) * (h == 0 ? .7f : (h == 1 ? .95f : 1.f));
		q.f[2 * h] = d.x, q.f[2 * h + 1] = d.z, q.f[6 + 2 * h] = std::sin(a), q.f[7 + 2 * h] = std::cos(a);
	}
	for (int i = 0; i < 2; i++) {
		Vector3 b = t.in(ball[i] - g.pos) / g.hip_h;
		q.f[12 + 3 * i] = b.x, q.f[13 + 3 * i] = std::max(b.y, 0.f), q.f[14 + 3 * i] = b.z;
		Vector3 v = t.in(foot_v[i]) / g.hip_h;
		q.f[18 + 3 * i] = v.x, q.f[19 + 3 * i] = v.y, q.f[20 + 3 * i] = v.z;
	}
	Vector3 v = t.in(g.vel) * (squeeze / g.hip_h);
	q.f[24] = v.x, q.f[25] = v.z;
	q.tag = g.walk && speed < 1.9f ? 1 : 0;
}

/// The standing pose as the body sees it, whichever way it is turned right now.
Gait Mover::settled(const Goal &g) const {
	Gait s = g.still;
	float c = std::cos(heading), n = std::sin(heading);
	for (int o = 0; o < Gait::BALL; o += 3) {
		float x = s.v[o], z = s.v[o + 2];
		s.v[o] = x * c - z * n, s.v[o + 2] = x * n + z * c;
	}
	return s;
}

/// The pose and speed of the motion we are switching to.
void Mover::source(const Goal &g, bool moving, Gait &g0, float *v0) const {
	if (!moving) {
		g0 = settled(g);
		std::fill(v0, v0 + Gait::N, 0.f);
		return;
	}
	Gait b;
	const Library &lib = Library::get();
	lib.sample(at, mirror, g0), lib.sample(at + 1, mirror, b);
	for (int i = 0; i < Gait::N; i++) v0[i] = (b.v[i] - g0.v[i]) * Library::FPS * rate;
}

void Mover::change(const Goal &g, bool to_moving) {
	Gait g0;
	float v0[Gait::N];
	source(g, to_moving, g0, v0);
	carry.take(out.v, vel, g0.v, v0);
	travelling = to_moving;
	travel_t = 0;
	pose_id = g.pose_id;
}

void Mover::leap(float height, float seconds) {
	leap_h = height, leap_t = leap_len = seconds;
	for (int i = 0; i < 2; i++) step[i].on = false, step[i].from = aim[i] = ball[i], step[i].yaw0 = aim_toe[i] = toe_yaw[i];
}

void Mover::play(float dt, const Goal &g) {
	const Library &lib = Library::get();
	Library::Ask q;
	search_in -= dt;
	const Library::Clip &c = lib.clips[lib.clip_of(std::min((int)at, lib.size() - 1))];
	bool ending = at > c.first + c.count - 8;
	if (search_in <= 0 || ending) {
		ask(g, q);
		int pose = (int)at;
		bool m = mirror;
		float now = ending || c.tag != q.tag ? 1e8f : lib.cost(q, (int)at, mirror), best = lib.find(q, (int)at, mirror, pose, m);
		if (best < now * .88f - .02f) {
			Gait g0;
			float v0[Gait::N];
			at = (float)pose, mirror = m;
			source(g, true, g0, v0);
			carry.take(out.v, vel, g0.v, v0);
			for (int i = 0; i < 2; i++) if (!locked[i]) { // the feet carry their own difference, in the world
				Turned t(g, heading);
				foot_off[i] = ball[i] - (g.pos + t.out(g0.get(Gait::BALL, i) * g.hip_h));
			}
		}
		search_in = .10f;
	}
	Gait s;
	lib.sample(at, mirror, s);
	float clip_v = Vector2(s.v[Gait::MOVE], s.v[Gait::MOVE + 1]).length() * g.hip_h, v = g.vel.length();
	float want = clip_v > .5f ? Math::clamp(v / clip_v, .70f, 1.50f) : 1.f;
	rate = Math::lerp(rate, want, damp(12, dt));
	at += dt * Library::FPS * rate;
	lib.sample(at, mirror, s);
	heading = wrap(heading + s.v[Gait::MOVE + 2] * rate * dt);
	heading = wrap(heading + wrap(g.heading - heading) * damp(7, dt));
	carry.fade(.075f, dt);
	for (int i = 0; i < Gait::N; i++) out.v[i] = s.v[i] + carry.x[i];

	Turned t(g, heading);
	for (int i = 0; i < 2; i++) {
		Vector3 clip = g.pos + t.out(s.get(Gait::BALL, i) * g.hip_h), toes = t.out(out.get(Gait::TOE, i));
		bool contact = s.v[Gait::CONTACT + i] > .5f;
		if (contact && !locked[i] && foot_off[i].length() < .35f) {
			locked[i] = true, lock[i] = ball[i], lock_toe[i] = flat(toes);
			steps++;
		}
		if (locked[i] && (!contact || Vector2(lock[i].x - clip.x, lock[i].z - clip.z).length() > .24f + .02f * v)) {
			locked[i] = false;
			foot_off[i] = ball[i] - clip;
		}
		if (locked[i]) {
			if (g.slide && (lock[i] - g.pos).dot(g.vel) > .10f * v) lock[i] += g.vel * dt; // the leading foot skids
			lock[i].y = Math::lerp(lock[i].y, 0.f, damp(40, dt));
			ball[i] = lock[i];
			toes = lock_toe[i] * std::sqrt(std::max(1 - toes.y * toes.y, 0.f)) + Vector3(0, toes.y, 0);
		} else {
			foot_off[i] *= 1 - damp(13, dt);
			ball[i] = clip + foot_off[i];
			ball[i].y = std::max(ball[i].y, 0.f);
		}
		toe[i] = toe[i].lerp(toes.normalized(), damp(45, dt)).normalized();
		knee[i] = t.out(out.get(Gait::KNEE, i)).normalized();
		toe_yaw[i] = std::atan2(toe[i].dot(g.right), toe[i].dot(g.fwd));
		down[i] = locked[i];
	}
}

void Mover::stand(float dt, const Goal &g) {
	heading = wrap(heading + wrap(g.heading - heading) * damp(9, dt));
	carry.fade(.085f, dt);
	Gait base = settled(g);
	for (int i = 0; i < Gait::N; i++) out.v[i] = base.v[i] + carry.x[i];
	auto dir = [&](float a) { return g.fwd * std::cos(a) + g.right * std::sin(a); };
	hop = 0;
	bool air = leap_t > 0;
	if (air) {
		leap_t = std::max(leap_t - dt, 0.f);
		float u = 1 - leap_t / leap_len;
		hop = 4 * u * (1 - u) * leap_h;
		if (leap_t <= 0) steps += 2;
	}
	float err[2];
	for (int i = 0; i < 2; i++) {
		Vector3 d = g.spot[i] - ball[i];
		d.y = 0;
		err[i] = d.length() + .12f * std::fabs(wrap(g.toe[i] - toe_yaw[i]));
	}
	for (int i = 0; i < 2; i++) {
		Step &s = step[i];
		const Step &o = step[1 - i];
		float pitch = g.still.get(Gait::TOE, i).y, lift = 0;
		raised[i] = Math::lerp(raised[i], g.raise[i], damp(13, dt));
		if (g.raise[i] <= 0 && raised[i] < .01f) raised[i] = 0;
		aim[i] = aim[i] + g.vel * dt;
		aim[i] = aim[i].lerp(g.spot[i], damp(air ? 14 : 22, dt));
		aim_toe[i] += wrap(g.toe[i] - aim_toe[i]) * damp(20, dt);
		if (air) {
			float u = smooth01(1 - leap_t / leap_len);
			Vector3 p = s.from.lerp(aim[i], u);
			ball[i] = Vector3(p.x, std::max(hop * 1.05f, raised[i]), p.z);
			toe_yaw[i] = s.yaw0 + wrap(aim_toe[i] - s.yaw0) * u;
			pitch = -.65f * std::sin(u * (float)PI_);
		} else {
			float tol = .13f / g.hurry;
			if (!s.on && err[i] > tol && (err[i] >= err[1 - i] || o.on) && (!o.on || o.t > .72f)) {
				s.on = true, s.t = 0, s.from = ball[i], s.yaw0 = toe_yaw[i], aim[i] = g.spot[i], aim_toe[i] = g.toe[i];
				s.time = Math::clamp(.15f + .20f * err[i], .17f, .32f) / g.hurry;
				s.lift = Math::clamp(.035f + .11f * err[i], .04f, .13f);
			}
			if (s.on) {
				s.t += dt / s.time;
				float u = satf(s.t), e = u * u * u * (10 + u * (6 * u - 15));
				Vector3 p = s.from.lerp(aim[i], e);
				lift = std::sin(u * (float)PI_) * s.lift;
				ball[i] = Vector3(p.x, std::max(lift, Math::lerp(s.from.y, raised[i], e)), p.z);
				toe_yaw[i] = s.yaw0 + wrap(aim_toe[i] - s.yaw0) * e;
				pitch = Math::lerp(pitch, -.55f * (1 - u) + .15f * u, std::sin(u * (float)PI_));
				if (s.t >= 1) s.on = false, steps++;
			} else {
				if (g.slide && (ball[i] - g.pos).dot(g.vel) > .05f * g.vel.length()) ball[i] += g.vel * dt;
				ball[i].y = raised[i] > 0 ? raised[i] : Math::lerp(ball[i].y, 0.f, damp(40, dt));
			}
		}
		Vector3 y = dir(toe_yaw[i]);
		toe[i] = toe[i].lerp((y * std::cos(pitch) + Vector3(0, std::sin(pitch), 0)).normalized(), damp(40, dt)).normalized();
		knee[i] = knee[i].lerp((y + dir(heading) * .5f + Turned(g, heading).r * (i == 0 ? .18f : -.18f)).normalized(), damp(20, dt)).normalized();
		down[i] = !air && !s.on && raised[i] <= 0;
	}
}

void Mover::update(float dt, const Goal &g) {
	const Library &lib = Library::get();
	if (fresh || !lib.ready()) {
		if (fresh) {
			heading = g.heading, travelling = false;
			carry.clear();
			std::fill(vel, vel + Gait::N, 0.f);
			out = last = settled(g);
			leap_t = 0;
			for (int i = 0; i < 2; i++) {
				ball[i] = last_ball[i] = g.spot[i], toe_yaw[i] = g.toe[i], step[i] = Step(), locked[i] = false, foot_v[i] = foot_off[i] = Vector3();
				toe[i] = knee[i] = g.fwd * std::cos(toe_yaw[i]) + g.right * std::sin(toe_yaw[i]);
			}
		}
		fresh = false;
	}
	travel_t += dt;
	bool go = !g.stand && lib.ready() && leap_t <= 0;
	if (go != travelling) {
		if (go) {
			for (int i = 0; i < 2; i++) locked[i] = !step[i].on, lock[i] = ball[i], lock_toe[i] = flat(toe[i]);
			Library::Ask q;
			ask(g, q);
			int pose = 0;
			lib.find(q, -99, false, pose, mirror);
			at = (float)pose, rate = 1, search_in = .15f;
			change(g, true);
			Turned t(g, heading);
			for (int i = 0; i < 2; i++) if (!locked[i]) {
				Gait g0;
				lib.sample(at, mirror, g0);
				foot_off[i] = ball[i] - (g.pos + t.out(g0.get(Gait::BALL, i) * g.hip_h));
			}
		} else {
			for (int i = 0; i < 2; i++) { // a foot in the air finishes its step
				step[i].on = !locked[i] && leap_t <= 0;
				aim[i] = g.spot[i], aim_toe[i] = g.toe[i];
				step[i].t = 0, step[i].from = ball[i], step[i].yaw0 = toe_yaw[i], step[i].time = .20f, step[i].lift = std::max(ball[i].y, .04f);
			}
			change(g, false);
		}
	}
	if (g.pose_id != pose_id) {
		if (!travelling) change(g, false);
		pose_id = g.pose_id;
	}
	if (travelling) play(dt, g), hop = 0;
	else stand(dt, g);
	if (dt <= 0) return;
	slid = 0;
	for (int i = 0; i < 2; i++) {
		Vector3 v = (ball[i] - last_ball[i]) / dt;
		if (down[i]) slid = std::max(slid, Vector2(v.x, v.z).length() * dt);
		foot_v[i] = foot_v[i].lerp(v - g.vel, damp(60, dt)); // relative to the body, like the library
		last_ball[i] = ball[i];
	}
	for (int i = 0; i < Gait::N; i++) vel[i] = (out.v[i] - last.v[i]) / dt;
	last = out;
}
