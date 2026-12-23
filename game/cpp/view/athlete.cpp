#include "athlete.h"
#include <godot_cpp/classes/texture2d.hpp>

constexpr float SWEET = 0.53f;

// ------------------------------------------------------------------ who is who

static const Look LOOKS[] = {
	{ "you", "skin_b", Color(1.f, .93f, .88f), "short02", Color(.30f, .17f, .09f), "eye_brown", "eyebrow010", Color(.045f, .30f, .86f), Color(.015f, .05f, .26f), Color(.70f, .95f, .10f), Color(.92f, .93f, .95f), Color(.70f, .95f, .10f) },
	{ "marrow", "skin_a", Color(1.f, .96f, .92f), "short01", Color(.34f, .17f, .07f), "eye_green", "eyebrow001", Color(.93f, .36f, .05f), Color(.05f, .055f, .08f), Color(.96f, .88f, .74f), Color(.045f, .05f, .075f), Color(.95f, .92f, .85f) },
	{ "veresk", "skin_a", Color(.90f, .82f, .72f), "short04", Color(.055f, .045f, .045f), "eye_brown", "eyebrow012", Color(.60f, .035f, .06f), Color(.05f, .04f, .06f), Color(.95f, .95f, .95f), Color(.90f, .90f, .92f), Color(.60f, .04f, .06f) },
	{ "hallgrim", "skin_a", Color(1.04f, .98f, .96f), "short03", Color(.86f, .62f, .32f), "eye_blue", "eyebrow001", Color(.90f, .91f, .94f), Color(.05f, .13f, .32f), Color(.04f, .14f, .40f), Color(.035f, .10f, .28f), Color(.04f, .14f, .40f) },
	{ "castell", "skin_c", Color(1.42f, 1.18f, 1.02f), "afro01", Color(.045f, .035f, .03f), "eye_brown", "eyebrow010", Color(.022f, .024f, .032f), Color(.16f, .11f, .03f), Color(.90f, .62f, .15f), Color(.022f, .024f, .032f), Color(.90f, .62f, .15f) },
};
const Look &look_of(int opponent) { return LOOKS[opponent + 1]; }

static Ref<Texture2D> tex(const String &n) { return ResourceLoader::get_singleton()->load("res://textures/" + n + ".png"); }

Ref<Material> person_material(const String &part, const Look &l) {
	if (part == "skin") {
		Ref<ShaderMaterial> m = shader_mat("res://shaders/skin.gdshader");
		m->set_shader_parameter("albedo_tex", tex(l.skin));
		m->set_shader_parameter("tint", l.skin_tint);
		return m;
	}
	if (part == "shirt" || part == "shorts") {
		Ref<ShaderMaterial> m = shader_mat("res://shaders/cloth.gdshader");
		m->set_shader_parameter("mask", tex(String("kit_") + l.model));
		m->set_shader_parameter("folds", tex("kit_normal"));
		m->set_shader_parameter("shade", tex("kit_ao"));
		m->set_shader_parameter("main_col", l.shirt);
		m->set_shader_parameter("second_col", l.second);
		m->set_shader_parameter("accent_col", l.accent);
		m->set_shader_parameter("shorts_col", l.shorts);
		return m;
	}
	if (part == "hair" || part == "brows") {
		Ref<ShaderMaterial> m = shader_mat("res://shaders/hair.gdshader");
		m->set_shader_parameter("tex", tex(part == "hair" ? l.hair : l.brows));
		m->set_shader_parameter("tint", part == "hair" ? l.hair_col : l.hair_col * .7f);
		m->set_shader_parameter("bright", part == "hair" ? 2.4f : 1.f);
		m->set_shader_parameter("cutoff", part == "hair" ? .45f : .30f);
		return m;
	}
	if (part == "shoes") {
		Ref<ShaderMaterial> m = shader_mat("res://shaders/shoe.gdshader");
		m->set_shader_parameter("tex", tex("shoes05"));
		m->set_shader_parameter("accent", l.band);
		return m;
	}
	if (part == "eyes") {
		Ref<StandardMaterial3D> m = mat(Color(1, 1, 1), .08f);
		m->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, tex(l.eyes));
		return m;
	}
	return mat(part == "wristband" ? Color(.93f, .93f, .95f) : l.band, .95f); // towelling
}

// ------------------------------------------------------------------ building

void Athlete::build(Node3D *p, int who) {
	parent = p;
	build_racquet();
	for (MeshInstance3D *&c : contact) c = add_contact(p);
	Library::get();
	if (who >= -1) set_look(who);
}

void Athlete::set_look(int who) {
	if (who == shown) return;
	const Look &l = LOOKS[who + 1];
	if (rig.root) rig.root->set_visible(false);
	auto it = cast.find(who); // models stay loaded, so switching in the menu is instant
	if (it == cast.end()) {
		Rig r;
		r.load(parent, String("res://models/") + l.model + ".glb");
		r.dress([&](const String &part) { return person_material(part, l); });
		it = cast.emplace(who, r).first;
	}
	rig = it->second;
	if (rig.root) rig.root->set_visible(true);
	shown = who;
	paint->set_albedo(l.band);
	strings->set_shader_parameter("logo", l.band * .5f);
	one_handed = who == 2;
	for (int i = (int)Swing::FOREHAND; i <= (int)Swing::SMASH; i++) arm_path((Swing)i); // borrows the skeleton, so never in the middle of a rally
	ready = false;
	mover.restart();
}

/// A tube with an oval section swept along a path.
static void sweep(MeshBuilder &b, const std::vector<Vector3> &path, float wide, float deep, bool closed, int seg = 10) {
	int n = (int)path.size(), first = (int)b.v.size();
	for (int i = 0; i < n; i++) {
		Vector3 t = (path[closed ? (i + 1) % n : std::min(i + 1, n - 1)] - path[closed ? (i + n - 1) % n : std::max(i - 1, 0)]).normalized();
		Vector3 z(0, 0, 1), x = t.cross(z).normalized();
		for (int k = 0; k < seg; k++) {
			float a = (float)(2 * PI_ * k / seg);
			b.add(path[i] + x * (std::cos(a) * wide) + z * (std::sin(a) * deep));
		}
	}
	for (int i = 0; i < (closed ? n : n - 1); i++)
		for (int k = 0; k < seg; k++) {
			int k2 = (k + 1) % seg, lo = first + i * seg, hi = first + ((i + 1) % n) * seg;
			b.quad(lo + k, lo + k2, hi + k2, hi + k);
		}
}

void Athlete::build_racquet() {
	racquet = memnew(Node3D);
	parent->add_child(racquet);
	const float CY = SWEET - .02f, RX = .128f, RY = .168f;
	Ref<StandardMaterial3D> dark = mat(Color(.025f, .027f, .032f), .32f), grip = mat(Color(.88f, .88f, .86f), .9f);
	paint = mat(Color(1, 1, 1), .22f);
	paint->set_feature(BaseMaterial3D::FEATURE_CLEARCOAT, true);
	dark->set_feature(BaseMaterial3D::FEATURE_CLEARCOAT, true);
	auto oval = [&](float a) { return Vector3(std::sin(a) * RX, CY + std::cos(a) * RY, 0); };
	auto arc = [&](float a0, float a1, int n) {
		std::vector<Vector3> v;
		for (int i = 0; i <= n; i++) v.push_back(oval(Math::lerp(a0, a1, (float)i / n)));
		return v;
	};
	MeshBuilder hoop, tip, throat, g;
	std::vector<Vector3> all = arc(0, (float)(2 * PI_), 64);
	all.pop_back();
	sweep(hoop, all, .0062f, .0115f, true);
	sweep(tip, arc(-.95f, .95f, 24), .0072f, .0125f, false); // bumper guard
	for (float s : { -1.f, 1.f }) {
		std::vector<Vector3> v;
		Vector3 a = oval((float)PI_ - s * .62f), c(s * .010f, .155f, 0);
		for (int i = 0; i <= 14; i++) {
			float t = i / 14.f;
			Vector3 m(s * .034f, .245f, 0);
			v.push_back(a.lerp(m, t).lerp(m.lerp(c, t), t));
		}
		sweep(throat, v, .0072f, .0115f, false);
	}
	add_mesh(racquet, hoop.build(), paint);
	add_mesh(racquet, tip.build(), dark);
	add_mesh(racquet, throat.build(), dark);
	loft_into(g, { { .085f, .0135f, .0125f }, { .100f, .0150f, .0125f }, { .165f, .0175f, .0118f } }, 10);
	add_mesh(racquet, g.build(), dark);
	MeshBuilder wrap; // overgrip, with the ridges of the tape
	std::vector<Ring> rings = { { -.100f, .0185f, .0170f }, { -.092f, .0195f, .0180f }, { -.084f, .0162f, .0148f } };
	for (int i = 0; i < 9; i++) {
		float y = -.078f + i * .018f;
		rings.push_back({ y, .0162f, .0146f });
		rings.push_back({ y + .015f, .0152f, .0137f });
	}
	loft_into(wrap, rings, 8);
	add_mesh(racquet, wrap.build(), grip);
	// the string bed is one flat oval whose shader draws the strings
	PackedVector3Array v, n;
	PackedVector2Array uv;
	PackedInt32Array idx;
	v.push_back(Vector3(0, CY, 0)), n.push_back(Vector3(0, 0, 1)), uv.push_back(Vector2());
	for (int i = 0; i <= 48; i++) {
		Vector3 q = oval((float)(2 * PI_ * i / 48));
		v.push_back(q), n.push_back(Vector3(0, 0, 1)), uv.push_back(Vector2(q.x, q.y - CY));
		if (i) idx.push_back(0), idx.push_back(i), idx.push_back(i + 1);
	}
	Array arr;
	arr.resize(Mesh::ARRAY_MAX);
	arr[Mesh::ARRAY_VERTEX] = v, arr[Mesh::ARRAY_NORMAL] = n, arr[Mesh::ARRAY_TEX_UV] = uv, arr[Mesh::ARRAY_INDEX] = idx;
	Ref<ArrayMesh> bed;
	bed.instantiate();
	bed->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arr);
	strings = shader_mat("res://shaders/strings.gdshader");
	add_mesh(racquet, bed, strings)->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
}

void Athlete::show_all(bool on) {
	if (rig.root) rig.root->set_visible(on);
	racquet->set_visible(on);
	for (MeshInstance3D *c : contact) c->set_visible(on);
}

void Athlete::show(const BodyPose &p) {
	pose = p;
	rig.solve(p);
	rig.apply();
	Vector3 y = p.racquet_dir.normalized(), z = p.racquet_front - y * p.racquet_front.dot(y);
	z = z.length_squared() > 1e-4f ? z.normalized() : Vector3(0, 0, 1);
	racquet->set_transform(Transform3D(Basis(y.cross(z), y, z), p.racquet));
	for (int i = 0; i < 2; i++) {
		Vector3 t = Vector3(p.toe[i].x, 0, p.toe[i].z);
		t = t.length_squared() > 1e-4f ? t.normalized() : Vector3(0, 0, 1);
		float lift = std::max(0.f, p.ankle[i].y - rig.ankle_h);
		contact[i]->set_transform(Transform3D(Basis(Vector3(0, 1, 0).cross(t), Vector3(0, 1, 0), t), Vector3(p.ankle[i].x, .009f, p.ankle[i].z) + t * .07f));
		contact[i]->set_instance_shader_parameter("strength", .62f * smooth01(1 - lift / .30f));
	}
}

// ------------------------------------------------------------------ movement

void Athlete::pick_swing(const Player &p, const Sim &sim) {
	bool slice = p.shot == Shot::SLICE || p.shot == Shot::DROP;
	// the side the ball will really arrive on, as far as can be told now
	float side = (float)p.wing, stretch = 0;
	if (sim.phase == Phase::RALLY && !p.overhead && p.ideal_t > 0 && !sim.path.empty()) {
		Player q = p;
		double left = clampd(p.ideal_t - sim.time, 0, .7);
		for (double t = 0; t < left; t += 1 / 30.) q.move(1 / 30., sim.surface().grip);
		float lat = (float)((sim.path_at(p.ideal_t).x - q.pos.x) * p.hand_x());
		if (act != Swing::NONE && act != Swing::SERVE && act != Swing::SMASH && lat * wing > -.12f) side = wing;
		if (lat * side < -.12f) side = -side;
		stretch = lat * side;
	}
	Swing s;
	if (p.stroke == Stroke::TOSS || (p.overhead && sim.phase == Phase::TOSS)) s = Swing::SERVE;
	else if (p.overhead) s = Swing::SMASH;
	else if (p.plan.valid && p.plan.volley) s = side > 0 ? Swing::FOREHAND_VOLLEY : Swing::BACKHAND_VOLLEY;
	else if (side > 0) s = slice ? Swing::FOREHAND_SLICE : Swing::FOREHAND;
	else s = slice ? Swing::BACKHAND_SLICE : (one_handed || stretch > (act == Swing::ONE_HANDED ? 1.00f : 1.12f) ? Swing::ONE_HANDED : Swing::BACKHAND);
	act = s;
	wing = s == Swing::SERVE || s == Swing::SMASH ? 1 : side;
}

/// The angle between the palm and the strings: how far the hand sits below the handle (+) or on top of it (-).
static float grip_of(Swing s) {
	switch (s) {
		case Swing::FOREHAND: return .50f;                                         // semi-western
		case Swing::BACKHAND: return -.70f;
		case Swing::ONE_HANDED: return -1.05f;                                     // eastern backhand
		case Swing::BACKHAND_SLICE: case Swing::BACKHAND_VOLLEY: return -.75f;     // continental
		case Swing::FOREHAND_SLICE: case Swing::FOREHAND_VOLLEY: return -.50f;
		case Swing::SERVE: case Swing::SMASH: return -.60f;
		default: return .25f;
	}
}

Vector3 Athlete::easy_palm(int limb, Vector3 point, Vector3 h, Vector3 pole, Vector3 like, float liking, Vector3 before) const {
	Vector3 a = like - h * like.dot(h), b = before - h * before.dot(h);
	a = a.length_squared() > 1e-5f ? a.normalized() : h.cross(Vector3(h.y, h.z, h.x)).normalized();
	b = b.length_squared() > 1e-5f ? b.normalized() : a;
	Vector3 c = h.cross(a);
	const int N = 16;
	float cost[N];
	int best = 0;
	for (int i = 0; i < N; i++) {
		float t = (float)(2 * PI_ * i / N);
		Vector3 palm = a * std::cos(t) + c * std::sin(t);
		Basis hb = rig.grip_basis(limb, h, palm);
		cost[i] = rig.strain(limb, rig.within(limb, point - hb.xform(rig.grip_at(limb))), pole, hb, wrist_s[limb]) + liking * (1 - std::cos(t)) + .5f * (1 - palm.dot(b));
		if (cost[i] < cost[best]) best = i;
	}
	float l = cost[(best + N - 1) % N], r = cost[(best + 1) % N], d = l + r - 2 * cost[best];
	float t = (float)(2 * PI_ / N) * (best + (d > 1e-5f ? Math::clamp(.5f * (l - r) / d, -.5f, .5f) : 0));
	return a * std::cos(t) + c * std::sin(t);
}

const std::vector<Athlete::ArmKey> &Athlete::arm_path(Swing s) {
	static std::map<int, std::vector<ArmKey>> known;
	std::vector<ArmKey> &out = known[(int)s];
	if (!out.empty()) return out;
	const Vector3 up(0, 1, 0);
	const float HIP = rig.joint_h, STEP = 1 / 60.f, t0 = stroke_begin(s);
	const float X = s == Swing::BACKHAND || s == Swing::ONE_HANDED || s == Swing::BACKHAND_SLICE || s == Swing::BACKHAND_VOLLEY ? -1.f : 1.f;
	const int T = (int)std::ceil((stroke_end(s) - t0) / STEP) + 1, E = 24, P = 16, S = E * P;
	auto net = [&](Vector3 l) { return Vector3(l.x, l.y, -l.z); };
	auto flip = [&](Vector3 v) { return net(Vector3(v.x * X, v.y, v.z)); };
	auto turned = [&](float a) { return net(Vector3(std::sin(a), 0, std::cos(a))); };
	struct Moment { Vector3 hand, dir, palm, hint, side, flat; Basis chest; }; // side, flat: where elbow and palm are counted from, carried along without turning
	std::vector<Moment> when(T);
	auto stand = [&](const StrokePose &k) {
		BodyPose q;
		q.front = turned(k.pelvis * X), q.chest_front = turned(k.chest * X), q.look = q.chest_front;
		q.spine = net(Vector3(k.side * X, 1, k.bow)).normalized(), q.pelvis_up = net(Vector3(k.side * X * .35f, 1, k.bow * .45f)).normalized();
		q.hip = net(Vector3(0, HIP * .99f - k.sink, k.shift - k.sink * .38f)) - rig.joint_off;
		rig.trunk(q);
	};
	auto place = [&](const Moment &m, int e, int p, Vector3 &wrist, Vector3 &pole, Basis &hand) {
		float a = (float)(2 * PI_) * p / P;
		hand = rig.grip_basis(0, m.dir, m.flat.rotated(m.dir, a));
		wrist = rig.within(0, m.hand - hand.xform(rig.grip_at(0)));
		Vector3 u = (wrist - rig.shoulder(0)).normalized(), h = (m.side - u * m.side.dot(u)).normalized();
		pole = h.rotated(u, (float)(2 * PI_) * e / E);
	};
	std::vector<float> cost((size_t)T * S);
	std::vector<Rig::Wrist> bend((size_t)T * S);
	std::vector<short> from((size_t)T * S);
	for (int i = 0; i < T; i++) {
		float t = t0 + i * STEP;
		StrokePose k = stroke_at(s, t);
		stand(k);
		Moment &m = when[i];
		m.hand = flip(k.hand), m.dir = flip(k.dir).normalized(), m.hint = flip(k.elbow), m.chest = rig.chest_basis();
		Vector3 f = flip(k.face) * X;
		f = (f - m.dir * f.dot(m.dir)).normalized();
		m.palm = f * std::cos(grip_of(s)) + m.dir.cross(f) * std::sin(grip_of(s));
		{
			Vector3 u = (m.hand - rig.shoulder(0)).normalized();
			auto across = [](Vector3 v, Vector3 axis) { v -= axis * v.dot(axis); return v.length_squared() > 1e-6f ? v.normalized() : axis.cross(Vector3(axis.y, axis.z, axis.x)).normalized(); };
			m.side = across(i ? m.chest.xform(when[i - 1].chest.xform_inv(when[i - 1].side)) : m.hint, u);
			m.flat = across(i ? Quaternion(when[i - 1].dir, m.dir).xform(when[i - 1].flat) : m.palm, m.dir);
		}
		const float hit = 1 - smooth01((std::fabs(t) - .03f) / .09f);
		for (int c = 0; c < S; c++) {
			Vector3 wrist, pole;
			Basis hand;
			place(m, c / P, c % P, wrist, pole, hand);
			size_t n = (size_t)i * S + c;
			bend[n] = rig.read_wrist(0, wrist, pole, hand);
			cost[n] = Rig::ache(bend[n]) * (.32f + 1.1f * hit) + rig.awkward(0, wrist, pole) + (3.4f - 1.8f * hit) * (1 - pole.dot(m.hint.normalized())) + (.10f + 14 * hit) * (1 - m.flat.rotated(m.dir, (float)(2 * PI_) * (c % P) / P).dot(m.palm));
		}
		if (!i) continue;
		for (int e = 0; e < E; e++)
			for (int p = 0; p < P; p++) { // the cheapest way here from a moment ago; quick turns cost
				size_t n = (size_t)i * S + e * P + p;
				float best = 1e9f;
				for (int de = -2; de <= 2; de++)
					for (int dp = -2; dp <= 2; dp++) {
						int c = ((e + de + E) % E) * P + (p + dp + P) % P;
						size_t b = (size_t)(i - 1) * S + c;
						float x = bend[n].ext - bend[b].ext, d = bend[n].dev - bend[b].dev, r = bend[n].pron - bend[b].pron;
						float w = cost[b] + 9.f * (x * x + d * d + r * r) + .20f * de * de;
						if (w < best) best = w, from[n] = (short)c;
					}
				cost[n] += best;
			}
	}
	std::vector<float> elbow(T), roll(T);
	int c = 0;
	for (int i = 1; i < S; i++) if (cost[(size_t)(T - 1) * S + i] < cost[(size_t)(T - 1) * S + c]) c = i;
	for (int i = T - 1; i >= 0; i--) {
		elbow[i] = (float)(2 * PI_) * (c / P) / E, roll[i] = (float)(2 * PI_) * (c % P) / P;
		if (i < T - 1) elbow[i] = elbow[i + 1] + std::remainder(elbow[i] - elbow[i + 1], (float)(2 * PI_)), roll[i] = roll[i + 1] + std::remainder(roll[i] - roll[i + 1], (float)(2 * PI_));
		c = from[(size_t)i * S + c];
	}
	auto soften = [&](auto &v, int times) {
		for (int n = 0; n < times; n++) {
			auto w = v;
			for (int i = 1; i < T - 1; i++) v[i] = (w[i - 1] + w[i] * 2.f + w[i + 1]) * .25f;
		}
	};
	soften(elbow, 8), soften(roll, 8);
	std::vector<Vector3> poles(T), bends(T);
	for (int i = 0; i < T; i++) {
		stand(stroke_at(s, t0 + i * STEP));
		const Moment &m = when[i];
		Basis hand = rig.grip_basis(0, m.dir, m.flat.rotated(m.dir, roll[i]));
		Vector3 wrist = rig.within(0, m.hand - hand.xform(rig.grip_at(0))), u = (wrist - rig.shoulder(0)).normalized(), h = (m.side - u * m.side.dot(u)).normalized(), pole = h.rotated(u, elbow[i]);
		Rig::Wrist w = i ? rig.fit(0, wrist, pole, hand, { 0, 0, bends[i - 1].z }).bend : rig.fit(0, wrist, pole, hand, {}).bend;
		poles[i] = m.chest.xform_inv(pole), bends[i] = Vector3(w.ext, w.dev, w.pron);
	}
	soften(bends, 2), soften(poles, 2);

	for (int i = 0; i < T; i++) out.push_back({ poles[i].normalized(), bends[i] });
	return out;
}

Athlete::ArmKey Athlete::arm_at(Swing s, float t) {
	const std::vector<ArmKey> &k = arm_path(s);
	float x = Math::clamp((t - stroke_begin(s)) * 60.f, 0.f, k.size() - 1.001f);
	int i = (int)x;
	return { k[i].pole.lerp(k[i + 1].pole, x - i), k[i].bend.lerp(k[i + 1].bend, x - i) };
}

void Athlete::update(float dt, const Player &p, const Sim &sim, float mood) {
	const Vector3 up(0, 1, 0), F0(0, 0, -(float)p.side), R0((float)p.side, 0, 0);
	const float H = (float)p.hand, HIP = rig.joint_h, ARM = rig.upper + rig.fore;
	auto net = [&](Vector3 l) { return R0 * l.x + up * l.y + F0 * l.z; };                     // from "right, up, to the net" to the world
	auto own = [&](Vector3 w) { return Vector3(w.dot(R0), w.y, w.dot(F0)); };                 // and back
	auto turned = [&](float a) { return Vector3(std::sin(a), 0, std::cos(a)); };              // a direction, right positive
	Vector3 pos = gv(p.pos), vel = gv(p.vel);
	float speed = vel.length();
	const bool rally = sim.phase == Phase::RALLY, in_play = rally || sim.phase == Phase::TOSS || sim.phase == Phase::PRE_SERVE;
	const bool incoming = rally && sim.last_hitter != p.id && sim.ball_live, serving = sim.score.server == p.id && !rally;
	mood_s = Math::lerp(mood_s, mood, damp(5, dt));
	idle += dt;
	land_t += dt;

	// ---- the stroke's own clock: seconds from contact
	const bool preparing = p.stroke == Stroke::PREP || p.stroke == Stroke::TOSS, swinging = p.stroke == Stroke::SWING;
	bool started = false;
	if (preparing || swinging) {
		if (act == Swing::NONE || ph >= 0) { // a new one
			pick_swing(p, sim);
			float left = p.ideal_t > 0 ? (float)(p.ideal_t - sim.time) : .5f;
			ph = Math::clamp(-left, stroke_begin(act), -.12f);
			hopped = false, started = true;
			open_stance = speed > 2.4f || sim.returning_serve() || (sim.rally + p.id) % 3 == 0;
		} else if (preparing && ph < -.20f) pick_swing(p, sim); // plans change on the way to the ball
		if (preparing) {
			float want = p.ideal_t > 0 ? Math::clamp((float)(sim.time - p.ideal_t), stroke_begin(act), -.115f) : -.3f;
			ph += dt;
			ph += (want - ph) * damp(want > ph ? 16 : 9, dt);
			ph = std::min(ph, -.112f); // wait in the slot until the player lets go
		} else {
			float left = std::max((float)p.swing_t, 0.f);
			ph = ph < 0 ? ph * left / std::max(left + dt, 1e-4f) : ph + dt;
		}
	} else if (act != Swing::NONE) {
		if (p.stroke == Stroke::FOLLOW && ph < 0) ph = 0;
		else if (ph < 0) act = Swing::NONE; // gave up on it
		else ph += dt;
		if (ph > stroke_end(act)) act = Swing::NONE;
	}
	const bool acting = act != Swing::NONE, over = act == Swing::SERVE || act == Swing::SMASH, volley = act == Swing::FOREHAND_VOLLEY || act == Swing::BACKHAND_VOLLEY;
	const float X = H * wing; // which way "towards the hitting side" is
	StrokePose k;
	if (acting) k = stroke_at(act, ph);

	// ---- where the ball will be met
	if (acting && ph < 0) {
		Ball b = sim.ball;
		if (sim.phase == Phase::TOSS) {
			if (!sim.ball_in_hand) {
				double left = swinging ? p.swing_t : std::max(p.ideal_t - sim.time, 0.);
				b.step(clampd(left, 0, .9));
				meet = gv(b.pos);
			} else meet = pos + net(Vector3(.22f * H, 2.82f, .50f));
		} else if (rally && !sim.path.empty()) meet = gv(sim.path_at(swinging ? sim.time + p.swing_t : std::max(p.ideal_t, sim.time)));
		StrokePose c = stroke_at(act, 0);
		Vector3 textbook(c.hand.x * X, c.hand.y, c.hand.z), dir = Vector3(c.dir.x * X, c.dir.y, c.dir.z).normalized();
		if (!over && !volley) dir = Vector3(dir.x, dir.y + (meet.y - 1.0f) * .45f, dir.z).normalized(); // the racquet head rises and drops with the ball
		Vector3 to = own(meet - pos) - dir * SWEET - textbook;
		if (to.length() > 1.4f) to = to.normalized() * 1.4f;
		reach_off = started ? to : reach_off.lerp(to, std::min(1.f, 3.5f * dt / std::max(-ph, .001f))); // the exact spot becomes clear as the ball comes closer
	}
	dodge = Math::lerp(dodge, acting && !over && ph < .10f ? .34f * satf((-.30f - reach_off.x * X) / .55f) * smooth01((ph + .40f) / .25f) : 0.f, damp(13, dt));
	const float side_reach = acting && !over ? std::max(0.f, reach_off.x * X) : 0;

	// ---- which way is the player going?
	Mover::Goal g;
	g.pos = pos, g.vel = vel, g.fwd = F0, g.right = R0, g.hip_h = HIP;
	{
		Player q = p;
		for (int i = 1; i <= 18; i++) {
			if (i == 7 && (q.stroke == Stroke::SWING || q.stroke == Stroke::FOLLOW)) q.stroke = Stroke::IDLE;
			q.move(1 / 30., sim.surface().grip);
			if (i % 6 == 0) g.ahead[i / 6 - 1] = gv(q.pos);
		}
	}
	Vector3 way = g.ahead[2] - pos, lv = own(vel), lw = own(way);
	float far = way.length();
	float brake = gv(p.vel - last_vel).dot(vel) < 0 && speed > .1f ? gv(p.vel - last_vel).length() / std::max(dt, 1e-3f) : 0;
	last_vel = p.vel;
	g.walk = !in_play || (sim.phase == Phase::PRE_SERVE && p.pace < 90);

	// ---- which way should the body face?
	float want = 0;
	if (far > .02f || speed > .1f) {
		Vector3 d = far > .25f ? lw : lv;
		float a = std::atan2(d.x, d.z);
		if (g.walk) want = far > .35f || speed > .5f ? a : 0;
		else if (incoming || !rally) { // turn and run for a ball that is far, shuffle to one that is near
			float w = smooth01((std::max(far, speed * .45f) - 1.0f) / .9f);
			if (std::fabs(a) > 2.1f && far < 2.2f) w = 0; // back-pedal
			want = Math::clamp(a, -1.75f, 1.75f) * w;
		} else want = Math::clamp(a, -1.3f, 1.3f) * .5f * smooth01((speed - 2.6f) / 1.6f); // recover facing the net
	}

	// ---- on the feet: standing, or taking a stroke with planted feet
	const bool close = ph > -.34f && ph < .14f, stop = far < .30f && speed < .55f;
	if (acting && (over || (close && speed < (planted ? 3.2f : 2.5f)))) planted = true;
	else if (!acting || ph > .14f || speed > 3.2f) planted = false;
	bool stand = mover.travelling ? stop : speed < 1.0f && (g.ahead[1] - pos).length() < .42f;
	if (acting && over && ph < .35f) stand = true;
	g.stand = stand || planted;
	g.slide = sim.surface_id == court::CLAY && speed > 1.3f && speed < 4.2f && brake > 3.5f && in_play && !g.walk;
	if (g.slide && speed < 3.6f && acting) g.stand = true;

	// ---- split step: both feet leave the ground just as the opponent hits, and land ready to go either way
	const Player &foe = sim.players[1 - p.id];
	bool cue = foe.stroke == Stroke::SWING && foe.swing_t < .07 && (rally || sim.phase == Phase::TOSS) && (sim.last_hitter == p.id || sim.phase == Phase::TOSS);
	if (cue && !split && !acting && speed < 2.4f) {
		mover.leap(.055f, .25f);
		squat_v += .55f;
		split = true;
	}
	if (foe.stroke != Stroke::SWING) split = false;
	if (mover.in_air()) land_t = 0;

	// ---- where the feet belong
	const Vector3 base = pos + vel * .10f - R0 * (dodge * X);
	const int back = X > 0 ? 0 : 1, front = 1 - back; // the foot on the hitting side
	auto put = [&](int i, float x, float z, float toe) { g.spot[i] = base + net(Vector3(x, 0, z)); g.toe[i] = toe; };
	float ready_w = in_play ? (mover.in_air() || land_t < .3f ? .38f : .30f) : .15f;
	if (acting && over) {
		bool pushed = ph > -.09f;
		if (!pushed) put(front, -.10f * X, .13f, .85f * X), put(back, .08f * X, ph > -.42f ? -.10f : -.34f, 1.45f * X);
		else if (ph < .42f) put(front, -.10f * X, .46f, .35f * X), put(back, .16f * X, -.12f, .7f * X), g.raise[back] = ph > .04f && ph < .34f ? .38f : 0;
		else put(front, -.20f * X, .34f, .1f * X), put(back, .26f * X, .42f, .1f * X);
		if (pushed && !hopped) {
			hopped = true;
			mover.leap(act == Swing::SERVE ? .25f : .16f, .30f);
		}
	} else if (acting) {
		float lunge = Math::clamp(side_reach, 0.f, .75f);
		if (ph < .07f) {
			if (volley) put(back, (.20f + lunge * .4f) * X, -.10f, .9f * X), put(front, (.16f + lunge) * X, .42f, .5f * X);
			else if (open_stance || lunge > .25f) put(back, (.34f + lunge) * X, .02f, .85f * X), put(front, (-.32f + lunge * .3f) * X, .04f, .35f * X);
			else if (wing > 0) put(back, .30f * X, -.16f, 1.05f * X), put(front, -.16f * X, .27f, .55f * X);
			else put(back, .28f * X, -.18f, 1.25f * X), put(front, .04f * X, .32f, .85f * X);
		} else put(back, (.30f + lunge * .5f) * X, ph < .3f ? .16f : .06f, .25f * X), put(front, -.30f * X, .06f, .05f * X); // the back leg comes round
		bool drive = (act == Swing::FOREHAND || act == Swing::BACKHAND) && !p.safe && p.shot != Shot::LOB;
		if (drive && !hopped && ph > -.05f && ph < .02f && g.stand && speed < 1.8f && meet.y > .75f) { // the legs drive the racquet up through the ball
			hopped = true;
			mover.leap(.030f + .05f * satf((meet.y - .75f) / .7f), .20f);
		}
	} else {
		float sway = sim.phase == Phase::PRE_SERVE && !serving ? .03f * std::sin(idle * 2.1f) : 0;
		put(0, ready_w + sway, in_play ? .02f : .03f, in_play ? .30f : .22f), put(1, -ready_w + sway, in_play ? .02f : -.05f, in_play ? -.30f : -.25f);
		if (serving) put(H > 0 ? 1 : 0, -.10f * H, .13f, .85f * H), put(H > 0 ? 0 : 1, .08f * H, -.24f, 1.3f * H);
	}

	// ---- how the body is held while standing
	float low = acting && !over ? satf((.95f - meet.y) / .65f) : 0;
	float want_squat = in_play ? .105f : .012f;
	if (serving && !acting) want_squat = .03f;
	if (acting) want_squat = k.sink + .20f * low * smooth01((ph + .45f) / .3f) * (1 - smooth01((ph - .1f) / .3f)) + .10f * satf(side_reach / .7f);
	if (land_t < .18f && !mover.in_air()) want_squat += act == Swing::SERVE ? .06f : .05f;
	squat_v += ((want_squat - squat) * 190 - squat_v * 21) * dt;
	squat = Math::clamp(squat + squat_v * dt, -.02f, .42f);
	const bool bouncing = in_play && !acting && !serving && sim.phase != Phase::PRE_SERVE;
	float beat = bouncing ? std::sin(idle * 9.2f) : 0, breath = std::sin(idle * (1.7f + 1.8f * (1 - (float)p.energy)));
	{
		float pel = acting ? k.pelvis * X : 0, che = acting ? k.chest * X : 0, bow = in_play ? .30f : .03f, side = 0;
		if (serving && !acting) pel = .55f * H, che = .75f * H, bow = .20f;
		if (acting) bow = k.bow + .22f * low, side = k.side * X;
		if (acting && !over) che += X * .85f * satf(-reach_off.z - .15f) * smooth01((ph + .30f) / .24f) * (1 - smooth01((ph - .06f) / .2f)); // met late: the shoulders stay turned to it
		if (mood_s < -.3f && !in_play) bow += .16f * -mood_s;
		want = g.stand ? (acting || serving ? pel : 0) : (acting ? want * .5f + pel * .5f : want);
		g.heading = want;
		const Vector3 lean_dir(0, 0, 1), across(1, 0, 0);
		Gait &s = g.still;
		float weight = !in_play && !acting ? .035f * std::sin(idle * .55f + p.id) : (sim.phase == Phase::PRE_SERVE && !serving ? .05f * std::sin(idle * 2.1f) : 0);
		float shift = acting ? k.shift : 0;
		s.set(Gait::HIP, (lean_dir * (shift - squat * .38f) + across * (weight + side_reach * X * .32f - dodge * X)) / HIP + up * (1 - .010f - squat / HIP + .010f * beat));
		s.set(Gait::PELVIS_UP, (up + lean_dir * (bow * .45f) + across * (side * .35f + weight * .8f)).normalized());
		s.set(Gait::PELVIS_FRONT, turned(pel));
		s.set(Gait::CHEST_UP, (up + lean_dir * (bow + .008f * breath) + across * side).normalized());
		s.set(Gait::CHEST_FRONT, turned(che));
		for (int i = 0; i < 2; i++) {
			float heel = in_play && !serving ? .07f + .07f * std::max(0.f, i ? beat : -beat) : 0;
			if (acting && !over) heel = i == back ? .12f + .75f * smooth01((ph + .10f) / .16f) * (1 - smooth01((ph - .3f) / .2f)) : .06f;
			if (acting && over) heel = ph < -.09f ? (i == back ? .55f : .12f) + .5f * smooth01((ph + .22f) / .12f) : (g.raise[i] > 0 ? 1.2f : .12f);
			s.set(Gait::TOE, i, Vector3(0, -heel, 1));
			s.set(Gait::HAND, i, Vector3(i ? -.15f : .15f, -.92f, .12f));
			s.set(Gait::ELBOW, i, Vector3(i ? -.4f : .4f, -.4f, -.8f).normalized());
			s.set(Gait::KNEE, i, Vector3(i ? -.2f : .2f, 0, 1).normalized());
		}
	}
	g.pose_id = acting ? 10 + (int)act + (wing < 0 ? 100 : 0) : (serving && in_play ? 1 : (in_play ? 2 : 3));
	mover.update(dt, g);

	// ---- the body in the world
	const Gait &m = mover.out;
	const float head = mover.heading;
	auto from_body = [&](Vector3 l) { return net(turned(head) * l.z + Vector3(std::cos(head), 0, -std::sin(head)) * l.x + up * l.y); };
	BodyPose q;
	Vector3 pelvis_front = from_body(m.get(Gait::PELVIS_FRONT)), chest_front = from_body(m.get(Gait::CHEST_FRONT)), chest_up = from_body(m.get(Gait::CHEST_UP)), pelvis_up = from_body(m.get(Gait::PELVIS_UP));
	auto level = [&](Vector3 v, Vector3 other) { v.y = 0; return v.length_squared() > .02f ? v.normalized() : other; };
	pelvis_front = level(pelvis_front, from_body(Vector3(0, 0, 1))), chest_front = level(chest_front, pelvis_front);
	upright = Math::clamp(upright + (mover.travelling && !g.walk ? dt : -dt) / .16f, 0.f, 1.f);
	auto straighten = [&](Vector3 v, float keep, float most) { // tennis players run taller than the basketball players in the library
		Vector3 h(v.x, 0, v.z);
		float l = h.length(), a = std::atan2(l, v.y), b = Math::lerp(a, std::min(a * keep, most), smooth01(upright));
		return l > 1e-4f ? up * std::cos(b) + h * (std::sin(b) / l) : up;
	};
	chest_up = straighten(chest_up, .62f, .50f), pelvis_up = straighten(pelvis_up, .62f, .34f);
	if (acting) shown_pose = k, shown_pose.pelvis *= X, shown_pose.chest *= X, shown_pose.side *= X, shown_pose.bow += .2f * low;
	over_w = Math::clamp(over_w + (acting && mover.travelling ? dt : -dt) / .13f, 0.f, 1.f);
	if (over_w > 0) { // a stroke on the run: legs keep going, the shoulders do the work
		const StrokePose &o = shown_pose;
		float w = smooth01(over_w) * (acting ? 1 - smooth01((ph - stroke_end(act) + .15f) / .15f) : 1.f);
		float a = std::atan2(chest_front.dot(R0), chest_front.dot(F0));
		chest_front = net(turned(a + std::remainder(o.chest - a, (float)(2 * PI_)) * w));
		float c = std::atan2(pelvis_front.dot(R0), pelvis_front.dot(F0));
		pelvis_front = net(turned(c + std::remainder(o.pelvis - c, (float)(2 * PI_)) * w * .55f));
		chest_up = chest_up.lerp((up + F0 * o.bow + R0 * o.side).normalized(), w * .8f).normalized();
	}
	Vector3 hips = m.get(Gait::HIP);
	if (hips.y < .92f) hips.y += (.92f - hips.y) * .45f * smooth01(upright); // and not as deep
	Vector3 centre = pos + from_body(hips * HIP) + up * mover.hop;
	q.front = pelvis_front, q.chest_front = chest_front, q.spine = chest_up, q.pelvis_up = pelvis_up;
	auto seat = [&]() { // puts the hip joints at `centre`
		q.hip = centre;
		rig.trunk(q);
		q.hip = centre * 2 - (rig.hip_joint(0) + rig.hip_joint(1)) * .5f;
		rig.trunk(q);
	};
	q.look = chest_front;
	seat();

	// ---- arms: what they are up to, measured from the player's spot
	Vector3 mid = (rig.shoulder(0) + rig.shoulder(1)) * .5f;
	const int ra = H > 0 ? 0 : 1, la = 1 - ra; // racquet arm, other arm
	Vector3 cf = chest_front, cr = cf.cross(up).normalized() * H; // cr: from the chest towards the racquet side
	float along = speed > .3f ? vel.normalized().dot(from_body(Vector3(0, 0, 1))) : 0;
	run_s = Math::lerp(run_s, mover.travelling && !g.walk ? smooth01((speed - 1.8f) / 1.4f) * smooth01((along - .45f) / .4f) : 0.f, damp(9, dt));
	auto library_hand = [&](int i) { return rig.shoulder(i) + from_body(m.get(Gait::HAND, i)) * ARM; };
	Upper u;
	int src;
	float grip = 0; // the other hand: 0 free, 1 at the throat, 2 on the handle
	bool fiddle = false;
	auto from_chest = [&](Vector3 w) { return rig.chest_basis().xform_inv(w).normalized(); };
	auto chest_dir = [&](Vector3 v) { return rig.chest_basis().xform(v); };
	if (acting) {
		src = 10 + (int)act;
		float w = ph < 0 ? smooth01((ph + .34f) / .30f) : 1 - smooth01((ph - .02f) / .24f); // the whole swing bends towards the ball
		auto flip = [&](Vector3 v) { return Vector3(v.x * X, v.y, v.z); };
		StrokePose c = stroke_at(act, 0);
		Vector3 d0 = flip(c.dir).normalized(), d1 = own(meet - pos) - (flip(c.hand) + reach_off);
		u.hand = flip(k.hand) + reach_off * w;
		u.dir = flip(k.dir).normalized();
		if (d1.length_squared() > .01f) u.dir = (u.dir + (d1.normalized() - d0) * w).normalized();
		ArmKey arm = arm_at(act, ph);
		u.elbow = Vector3(arm.pole.x * H, arm.pole.y, arm.pole.z), u.bend = arm.bend;
		u.off = flip(k.off) + reach_off * (w * (k.hold > 0 ? 1.f : .35f));
		grip = k.hold;
		float lift = centre.y - pos.y - (HIP - .10f); // the arms ride on the body as it sinks and jumps
		u.off.y += lift * .8f, u.hand.y += lift * .8f * (1 - w);
	} else {
		Vector3 ready_h = mid + cf * .37f + cr * .09f - up * .30f, ready_d = -cr * .38f + up * .62f + cf * .58f;
		if (serving && in_play) { // at the line, bouncing the ball
			src = 1;
			u.hand = own(pos + F0 * .30f + R0 * (H * .24f) + up * .86f - pos), u.dir = own((F0 * .75f - up * .45f - R0 * (H * .25f)).normalized());
			u.off = Vector3(-.25f * H, 1.0f, .35f);
			u.elbow = from_chest(cr * .5f - up * .8f - cf * .4f), u.bend = Vector3(.10f, .30f, .25f);
		} else if (!in_play || sim.phase == Phase::PRE_SERVE) {
			bool moving = mover.travelling;
			u.bend = Vector3(.15f, .40f, .20f);
			if (!in_play && mood_s > .35f) { // a clenched fist
				src = 2;
				u.hand = own(mid + cr * .26f - up * .46f + cf * .20f - pos), u.dir = own(cf * .8f - up * .35f - cr * .1f);
				float pump = std::sin(std::min(idle * 11.f, 1e6f));
				u.off = own(mid - cr * .26f + cf * .30f + up * (-.10f + .07f * pump) - pos);
			} else if (moving) { // strolling, the racquet hanging in the hand
				src = 3;
				u.hand = own(library_hand(ra) - pos), u.bend = Vector3(.05f, .45f, .25f), u.dir = own(cf * .72f - up * .62f - cr * .12f), u.off = own(library_hand(la) - pos);
			} else if (sim.phase == Phase::PRE_SERVE) {
				src = 0;
				u.hand = own(ready_h - pos), u.dir = own(ready_d), u.bend = Vector3(.25f, .05f, .35f), grip = 1;
			} else if (mood_s < -.35f) {
				src = 4;
				u.hand = own(mid + cr * .24f - up * .52f + cf * .06f - pos), u.dir = own(cf * .35f - up * .90f), u.off = own(mid - cr * .28f - up * .40f - cf * .02f - pos);
			} else { // looking at the strings
				src = 5, fiddle = true;
				u.hand = own(mid + cf * .24f + cr * .20f - up * .42f - pos), u.dir = own(-cr * .80f + up * .30f + cf * .30f), u.bend = Vector3(.45f, .10f, .55f), grip = 1;
			}
			u.elbow = from_chest(moving ? from_body(m.get(Gait::ELBOW, ra)) : cr * .5f - up * .7f - cf * .6f);
		} else {
			src = 0;
			Vector3 run_h = library_hand(ra), run_d = cf * .62f + up * .66f - cr * .25f;
			u.hand = own(ready_h.lerp(run_h, run_s * .85f) - pos), u.dir = own(ready_d.lerp(run_d, run_s)), u.off = own(library_hand(la) - pos);
			grip = run_s < .45f ? 1.f : 0.f;
			if (grip) src = 6;
			u.elbow = from_chest((cr * .55f - up * .8f - cf * .3f).normalized().lerp(from_body(m.get(Gait::ELBOW, ra)), run_s)), u.bend = Vector3(.25f, .05f, .35f).lerp(Vector3(.12f, .12f, .12f), run_s);
		}
	}
	u.dir = u.dir.normalized();
	const float THROAT = .195f;
	const bool cupped = p.stroke == Stroke::TOSS && sim.ball_in_hand;
	if (cupped) u.off = own(gv(sim.ball.pos) - free_hand.xform(rig.cup_in(la)) - pos), grip = 0;
	if (had_ball && !cupped) off_fix = off_was - u.off;
	had_ball = cupped, off_was = u.off;
	off_fix *= 1 - damp(11, dt);
	u.off += off_fix;
	if (act != Swing::BACKHAND || started || ph > .20f) let_go = false;
	if (grip > 0) { // can the other hand get there at all?
		auto beyond = [&](float reach) {
			Vector3 at = pos + net(u.hand) + (ready ? pose.racquet_dir : net(u.dir)) * (grip == 2 ? .105f : THROAT) - rig.shoulder(la) - lean_s * .9f; // the shoulder leans over, too
			return at.normalized() * std::max(0.f, at.length() - ARM * reach);
		};
		if (grip == 2 && !let_go) u.hand -= own(beyond(1.03f)) * smooth01((std::fabs(ph) - .01f) / .05f); // with two hands the backswing stays where both can go
		if (let_go || beyond(hold_t > .5f ? 1.16f : 1.06f) != Vector3()) grip = 0, let_go = act == Swing::BACKHAND && ph < .20f; // too wide: finished with one hand
	}


	auto spring = [&](float &x, float &v, float to, float speed) { // moves without a sudden start
		float e = std::exp(-speed * dt), d = x - to, j = (v + d * speed) * dt;
		x = to + (d + j) * e, v = (v - j * speed) * e;
	};
	spring(hold_t, hold_v, grip > 0 ? 1.f : 0.f, ph > -.3f && ph < 0 && acting && grip == 2 ? 50 : acting && ph > 0 ? 14 : 19); // the other hand comes to the racquet and leaves it
	if (grip > 0) spring(hold_d, hold_dv, grip == 2 ? .105f : THROAT, 20);
	u.chest_up = own(chest_up), u.chest_front = own(chest_front), u.turn = own(pelvis_front);
	if (!ready) carry.clear(), before = u, std::fill(upper_v, upper_v + Upper::N, 0.f), source = src;
	if (src != source) { // start from wherever the arms are now
		float zero[Upper::N] = {};
		carry.take(before.f(), upper_v, u.f(), zero, acting && ph < 0 ? std::min(.26f, std::max(-ph - .012f, .02f)) : 0.f);
		for (int i = 15; i < Upper::N; i++) carry.x[i] = carry.v[i] = 0; // the trunk is already smooth
		source = src;
	}
	carry.fade(acting ? .05f : .10f, dt, acting && ph < 0 ? (swinging ? (float)p.swing_t : -ph) - .008f : 9.f); // nothing may disturb the moment of contact
	Upper shown = u;
	for (int i = 0; i < Upper::N; i++) shown.f()[i] += carry.x[i];
	shown.dir = shown.dir.length_squared() > 1e-4f ? shown.dir.normalized() : u.dir;
	if (dt > 0) for (int i = 0; i < Upper::N; i++) upper_v[i] = Math::clamp((shown.f()[i] - before.f()[i]) / dt, -9.f, 9.f);
	before = shown;
	Vector3 hand_w = pos + net(shown.hand), dir_w = net(shown.dir), off_w = pos + net(shown.off);

	// ---- reach: the trunk helps when the arm is not long enough
	Vector3 sh = rig.shoulder(ra), pull;
	{
		Vector3 to = hand_w;
		float w = 1;
		if (acting && ph < .25f) { // lean in time for the moment of contact, not after it
			StrokePose c = stroke_at(act, 0);
			if (ph < 0) to = pos + net(Vector3(c.hand.x * X, c.hand.y, c.hand.z) + reach_off);
			w = ph < 0 ? smooth01((ph + .32f) / .25f) : 1 - smooth01(ph / .25f);
		}
		float miss = (to - sh).length() - ARM * 1.08f;
		if (miss > 0) pull = (to - sh).normalized() * (std::min(miss, .80f) * w);
	}
	lean_s = lean_s.lerp(pull, damp(acting && ph < .02f ? 34 : 11, dt));
	if (lean_s.length_squared() > 1e-6f) {
		const float TR = .50f * HIP;
		q.spine = (q.spine * TR + Vector3(lean_s.x, std::min(lean_s.y, .08f), lean_s.z) * .70f).normalized();
		centre += Vector3(lean_s.x, std::min(lean_s.y, .05f), lean_s.z) * .55f;
		seat();
	}
	sh = rig.shoulder(ra);
	Vector3 arm = hand_w - sh;
	if (arm.length() > ARM * 1.13f) { // a ball out of reach stays out of reach, the racquet stays in the hand
		Vector3 to = sh + arm.normalized() * (ARM * 1.13f);
		hand_w = to;
	}

	// ---- feet: the heel lifts when the leg cannot reach, and the hips give way before a foot would slide
	const float LEG = (rig.thigh + rig.shin) * .992f;
	auto ankle_at = [&](int i, Vector3 toe) {
		Vector3 zu = (up - toe * toe.dot(up)).normalized();
		Vector3 a = mover.ball[i] + up * .028f - toe * rig.foot_len + zu * (rig.ankle_h - .028f);
		a.y = std::max(a.y, rig.ankle_h * .8f);
		return a;
	};
	float need = 0;
	for (int i = 0; i < 2; i++) {
		Vector3 toe = mover.toe[i], hj = rig.hip_joint(i), flat_toe(toe.x, 0, toe.z);
		flat_toe = flat_toe.length_squared() > 1e-5f ? flat_toe.normalized() : pelvis_front;
		float pitch = std::asin(Math::clamp(toe.y, -1.f, 1.f));
		for (int n = 0; n < 14 && (ankle_at(i, toe) - hj).length() > LEG && pitch > -1.25f; n++) {
			pitch -= .09f;
			toe = flat_toe * std::cos(pitch) + up * std::sin(pitch);
		}
		q.toe[i] = toe, q.ankle[i] = ankle_at(i, toe), q.knee[i] = mover.knee[i];
		if (mover.down[i]) need = std::max(need, (q.ankle[i] - hj).length() - LEG);
	}
	drop = Math::lerp(drop, Math::clamp(need, 0.f, .12f), damp(18, dt));
	if (drop > .002f) centre.y -= drop, seat();

	// ---- eyes on the ball
	Vector3 hd = rig.head_pos() + up * .08f;
	bool watch = in_play || sim.ball_live;
	Vector3 look = watch ? (gv(sim.ball.pos) - hd).normalized() : (g.walk && mover.travelling ? from_body(Vector3(0, -.12f, 1)) : F0 - up * .1f);
	q.eyes = watch ? gv(sim.ball.pos) : Vector3();
	if (serving && !acting && in_play) { // a glance at the other side before the toss
		bool glance = std::fmod(idle, 3.4f) < 1.5f;
		look = glance ? (gv(foe.pos) + up * 1.3f - hd).normalized() : (off_w + F0 * .1f - up * .3f - hd).normalized(), q.eyes = Vector3();
	}
	if (acting && ph > -.09f && ph < .07f) look = (meet - hd).normalized(), q.eyes = meet; // the head stays still through contact
	Vector3 flat_look(look.x, 0, look.z), cfl = q.chest_front;
	if (flat_look.length_squared() < .01f || flat_look.normalized().dot(cfl) < -.35f) look = (cfl * .8f + flat_look + up * look.y * .5f).normalized();
	look.y = Math::clamp(look.y, -.60f, .80f);
	if (fiddle) look = (hand_w + dir_w * .4f - hd).normalized(), look.y = std::max(look.y, -.55f), q.eyes = Vector3();
	if (mood_s < -.3f && !in_play) look = (cfl - up * .55f).normalized(), q.eyes = Vector3();
	if (!ready) look_s = look;
	look_s = look_s.lerp(look, damp(14, dt)).normalized();
	q.look = look_s;

	// ---- the racquet arm: an elbow and a wrist a person could have. The racquet follows the hand, and at contact its sweet spot stays on the ball
	auto swing_to = [&](Vector3 from, Vector3 to, Vector3 axis, float rate, float fastest) { // turns around an axis, never faster than a joint can
		from = (from - axis * from.dot(axis)).normalized(), to = (to - axis * to.dot(axis)).normalized();
		float a = std::atan2(from.cross(to).dot(axis), from.dot(to));
		return from.rotated(axis, Math::clamp(a * damp(rate, dt), -fastest * dt, fastest * dt));
	};
	auto elbow_to = [&](int limb, Vector3 wr, Vector3 want, float rate, float fastest) {
		Vector3 u = (wr - rig.shoulder(limb)).normalized(), now = ready ? swing_to(chest_dir(pole_s[limb]), want, u, rate, fastest) : want;
		pole_s[limb] = rig.chest_basis().xform_inv(now);
		return now;
	};
	auto turn_to = [&](const Rig::Wrist &from, Rig::Wrist to, float fastest) { // a wrist has its limits in speed, too
		float most = fastest * dt;
		return Rig::Wrist{ from.ext + Math::clamp(to.ext - from.ext, -most, most), from.dev + Math::clamp(to.dev - from.dev, -most, most), from.pron + Math::clamp(to.pron - from.pron, -most, most) };
	};
	q.fitted = true;
	Vector3 palm_w;
	{
		const float exact = acting ? 1 - smooth01((std::fabs(ph) - .03f) / .11f) : 0; // near contact the racquet has to be where the ball is
		const Vector3 sweet = hand_w + dir_w * SWEET, first = hand_w;
		const Rig::Wrist bend = { shown.bend.x, shown.bend.y, shown.bend.z };
		Vector3 grip_p = hand_w, wr = hand_w, u, pole = chest_dir(shown.elbow);
		Basis hb = ready ? racquet_hand : rig.fit(ra, wr, pole, bend).hand;
		Rig::Arm a;
		Vector3 strings; // where the palm belongs for the strings to look where the stroke wants
		if (exact > 0) {
			Vector3 f = R0 * (k.face.x * X) + up * k.face.y + F0 * k.face.z;
			f = (f - dir_w * f.dot(dir_w)).normalized() * wing;
			strings = f * std::cos(grip_of(act)) + dir_w.cross(f) * (H * std::sin(grip_of(act)));
		}
		auto aimed = [&](const Basis &from, Vector3 aim) { // the racquet along `aim`, rolled towards the right face
			Vector3 now = rig.handle_of(ra, from);
			Basis b = Basis(Quaternion(now, aim)) * from;
			Vector3 p0 = rig.palm_of(ra, b), p1 = strings - aim * strings.dot(aim);
			return p1.length_squared() < .01f ? b : Basis(aim, std::atan2(p0.cross(p1).dot(aim), p0.dot(p1)) * exact) * b;
		};
		auto at_hand = [&](Vector3 p) { Vector3 w = p - hb.xform(rig.grip_at(ra)); return rig.within(ra, w.lerp(rig.outside(w, .045f, true), 1 - exact)); };
		for (int i = 0; i < 2; i++) wr = at_hand(grip_p), a = rig.fit(ra, wr, pole, bend), hb = a.hand;
		if (exact > 0) {
			u = (wr - rig.shoulder(ra)).normalized();
			Vector3 now = rig.handle_of(ra, a.hand), aim = now.lerp(dir_w, exact).normalized();
			Basis want = aimed(a.hand, aim);
			Vector3 best = rig.best_pole(ra, wr, want, pole, pole, 1.5f, a.bend), p0 = (pole - u * pole.dot(u)).normalized();
			pole_turn += (std::atan2(p0.cross(best).dot(u), p0.dot(best)) * exact - pole_turn) * damp(40, dt);
		} else pole_turn *= 1 - damp(14, dt);
		u = (wr - rig.shoulder(ra)).normalized();
		pole = (pole - u * pole.dot(u)).normalized().rotated(u, pole_turn);
		a = rig.fit(ra, wr, pole, bend), hb = a.hand;
		if (exact > 0) { // looks for the arm that puts the sweet spot on the ball, from the textbook wrist and from the wrist as it is, and keeps the best one that isn't a leap
			const Vector3 was = ready ? pose.racquet_dir : dir_w;
			const Rig::Arm plan = a;
			float best = 1e9f;
			for (int from = 0; from < (ready ? 2 : 1); from++) {
				Rig::Arm c = from ? rig.fit(ra, wr, pole, wrist_s[ra]) : plan;
				Vector3 p = first, w = wr;
				for (int i = 0; i < 6; i++) {
					Vector3 now = rig.handle_of(ra, c.hand), aim = i ? (sweet - p).normalized() : now.lerp(dir_w, exact).normalized();
					if (i) aim = now.lerp(aim, exact).normalized();
					c = rig.fit(ra, w, pole, aimed(c.hand, aim), c.bend), hb = c.hand;
					p = first.lerp(sweet - rig.handle_of(ra, hb) * SWEET, exact);
					w = at_hand(p), c = rig.fit(ra, w, pole, c.bend), hb = c.hand;
					p = c.wrist + hb.xform(rig.grip_at(ra));
					Vector3 d = rig.handle_of(ra, hb);
					float cost = (p + d * SWEET - sweet).length() * exact + .08f * std::acos(Math::clamp(d.dot(was), -1.f, 1.f));
					if (cost < best) best = cost, a = c;
				}
			}
			hb = a.hand;
		}
		racquet_hand = hb, dir_w = rig.handle_of(ra, hb);
		wrist_s[ra] = a.bend;
		hand_w = a.wrist + a.hand.xform(rig.grip_at(ra)), palm_w = rig.palm_of(ra, a.hand);
		q.hand[ra] = a.wrist, q.hand_dir[ra] = a.hand.get_column(1), q.hand_across[ra] = palm_w, q.elbow[ra] = pole;
		q.close[ra] = 1;
	}
	grip_s = Math::lerp(grip_s, grip_of(act), damp(acting && ph < 0 ? std::max(13.f, 3.f / -ph) : 8, dt));
	Vector3 strings_w = palm_w * std::cos(grip_s) - dir_w.cross(palm_w) * (H * std::sin(grip_s));
	q.racquet = hand_w, q.racquet_dir = dir_w, q.racquet_front = strings_w;

	// ---- the other arm: free, or on the racquet
	{
		const float hold = smooth01(hold_t), brisk = acting && ph > 0 ? .6f : 1; // after the hit there is no hurry
		Rig::Wrist w = { .10f, .04f, .30f }; // the back of the hand a little up, thumb inside
		float curl = .36f;
		if (cupped) w = { -.05f, 0, -1.25f }, curl = .40f;                             // the ball lies in the fingers
		else if (acting && over && ph < -.20f) w = { .30f, 0, -.75f }, curl = .10f;    // let go, reaching up after it
		else if (acting && over) w = { 0, .05f, .25f }, curl = .48f;                   // tucked in
		else if (acting) w = { .22f, 0, .55f }, curl = .26f;
		else if (src == 1) w = { .05f, 0, 1.25f }, curl = .34f;                        // over the bouncing ball
		else if (src == 2) w = { .05f, 0, .15f }, curl = 1;                            // a fist
		else if (run_s > .3f) curl = .52f;
		float rate = damp(cupped ? 30 : 10, dt);
		if (!ready) loose_s = w, curl_s = curl;
		loose_s.ext += (w.ext - loose_s.ext) * rate, loose_s.dev += (w.dev - loose_s.dev) * rate, loose_s.pron += (w.pron - loose_s.pron) * rate;
		curl_s += (curl - curl_s) * damp(14, dt);
		bool free_run = !acting && (src == 0 || src == 3 || src == 6);
		Vector3 hint = free_run ? from_body(m.get(Gait::ELBOW, la)) : up * -1.f - cr * .55f - cf * .35f;
		Vector3 wr = off_w, was = ready ? chest_dir(pole_s[la]) : hint;
		if (!cupped) {
			wr = rig.outside(wr, .055f, true);
			Vector3 side = from_body(Vector3(-H, 0, 0)), d = wr - q.hip; // and beside the thigh, not in it
			float low = smooth01((.02f - d.y) / .10f), out = d.dot(side), ahead = std::fabs(d.dot(from_body(Vector3(0, 0, 1))));
			if (out < .245f) wr += side * ((.245f - out) * low * (1 - smooth01((ahead - .16f) / .12f)));
			Vector3 outer = (rig.shoulder(la) - rig.shoulder(ra)).normalized(), from_mid = wr - (rig.shoulder(0) + rig.shoulder(1)) * .5f; // an arm can reach back beside the body, not behind it
			wr += outer * std::max(0.f, .30f * smooth01((.12f - from_mid.dot(rig.chest_basis().get_column(2))) / .18f) - from_mid.dot(outer));
			Vector3 l = rig.chest_basis().xform_inv(wr - q.hip), step = l - free_at;
			float most = (acting ? 8.f * brisk : 5.5f) * dt;
			if (ready && step.length() > most) l = free_at + step.normalized() * most, wr = rig.outside(q.hip + chest_dir(l), .055f); // on its way it goes around the body
			Vector3 fold = wr - rig.shoulder(la); // and passes below the shoulder: an elbow only bends so far
			float close = 1 - fold.length() / (ARM * .56f);
			if (close > 0) wr = rig.shoulder(la) + (fold.normalized() + (rig.chest_basis().get_column(2) * .6f - up * .8f) * (close * 1.5f)).normalized() * (ARM * .56f);
		}
		free_at = rig.chest_basis().xform_inv(wr - q.hip);
		Rig::Wrist bend = loose_s;
		Vector3 point = hand_w + dir_w * hold_d;
		Basis held;
		if (hold > .01f) {
			bool two = act == Swing::BACKHAND;
			Vector3 like = two ? (strings_w * -1.f) * std::cos(.35f) + dir_w.cross(strings_w) * (H * std::sin(.35f)) : cr;
			Vector3 palm = easy_palm(la, point, dir_w, two ? was : was.lerp(hint, .65f).normalized(), like, two ? 1.6f : .5f, hold > .05f ? chest_dir(palm_s) : like);
			if (hold > .05f && ready) palm = swing_to(chest_dir(palm_s), palm, dir_w, acting ? 26 * brisk : 12, acting ? 22 * brisk : 9);
			palm_s = rig.chest_basis().xform_inv(palm);
			held = rig.grip_basis(la, dir_w, palm);
			wr = wr.lerp(point - held.xform(rig.grip_at(la)), hold);
		}
		wr = rig.within(la, wr);
		Basis guess = hold > .5f ? held : rig.fit(la, wr, was, bend).hand;
		Vector3 pole = elbow_to(la, wr, rig.best_pole(la, wr, guess, hint, was, hold, wrist_s[la]), acting ? 16 : 12, acting ? 12 : 9);

		if (hold > .01f) {
			Rig::Wrist h = rig.fit(la, wr, pole, held, wrist_s[la]).bend;
			bend = { Math::lerp(bend.ext, h.ext, hold), Math::lerp(bend.dev, h.dev, hold), Math::lerp(bend.pron, h.pron, hold) };
		}
		if (ready) bend = turn_to(wrist_s[la], bend, acting ? 13 * brisk : 9);
		Rig::Arm a = rig.fit(la, wr, pole, bend);
		if (hold > .9f) { // stays on the handle even when the wrist can bend no further
			Vector3 fix = rig.within(la, point - a.hand.xform(rig.grip_at(la)));
			a = rig.fit(la, wr.lerp(fix, (hold - .9f) * 10), pole, bend);
		}
		q.hand[la] = a.wrist, q.hand_dir[la] = a.hand.get_column(1), q.hand_across[la] = rig.palm_of(la, a.hand), q.elbow[la] = pole;
		q.close[la] = smooth01((hold - .35f) / .6f), q.curl[la] = curl_s, q.curl[ra] = .5f;
		free_hand = a.hand, wrist_s[la] = a.bend;
	}
	show(q);
	left_hand = rig.cup(la);
	ready = true;
}
