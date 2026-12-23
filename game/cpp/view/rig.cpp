#include "rig.h"
#include <godot_cpp/classes/packed_scene.hpp>
#include <godot_cpp/classes/skin.hpp>

BodyPose BodyPose::mix(const BodyPose &a, const BodyPose &b, float t) {
	BodyPose r = t < .5f ? a : b;
	auto l = [&](Vector3 BodyPose::*m) { r.*m = (a.*m).lerp(b.*m, t); };
	for (auto m : { &BodyPose::hip, &BodyPose::pelvis_up, &BodyPose::spine, &BodyPose::front, &BodyPose::chest_front, &BodyPose::look, &BodyPose::eyes, &BodyPose::racquet, &BodyPose::racquet_dir, &BodyPose::racquet_front }) l(m);
	for (int i = 0; i < 2; i++) {
		r.hand[i] = a.hand[i].lerp(b.hand[i], t);
		r.elbow[i] = a.elbow[i].lerp(b.elbow[i], t);
		r.ankle[i] = a.ankle[i].lerp(b.ankle[i], t);
		r.toe[i] = a.toe[i].lerp(b.toe[i], t);
		r.knee[i] = a.knee[i].lerp(b.knee[i], t);
		r.hand_dir[i] = a.hand_dir[i].lerp(b.hand_dir[i], t), r.hand_across[i] = a.hand_across[i].lerp(b.hand_across[i], t);
		r.curl[i] = Math::lerp(a.curl[i], b.curl[i], t), r.close[i] = Math::lerp(a.close[i], b.close[i], t);
	}
	return r;
}

Transform3D Rig::frame(Vector3 a, Vector3 b, Vector3 front) {
	Vector3 y = b - a;
	y = y.length_squared() > 1e-10f ? y.normalized() : Vector3(0, 1, 0);
	Vector3 z = front - y * front.dot(y);
	if (z.length_squared() < 1e-5f) z = Vector3(y.y, y.z, y.x) - y * y.dot(Vector3(y.y, y.z, y.x));
	z.normalize();
	return Transform3D(Basis(y.cross(z), y, z), a);
}

Basis Rig::slerp(const Basis &a, const Basis &b, float t) { return Basis(a.get_rotation_quaternion().slerp(b.get_rotation_quaternion(), t)); }

Quaternion Rig::arc(Vector3 a, Vector3 b) {
	float d = a.dot(b);
	if (d > .99999f) return Quaternion();
	if (d < -.9999f) return Quaternion(Vector3(0, 0, 1), (float)PI_);
	Vector3 c = a.cross(b);
	return Quaternion(c.x, c.y, c.z, 1 + d).normalized();
}

/// Angle around the y axis of `from` that brings its z axis onto z_to.
float Rig::twist(const Basis &from, const Vector3 &z_to) {
	return std::atan2(z_to.dot(from.get_column(0)), z_to.dot(from.get_column(2)));
}

void Rig::load(Node3D *parent, const String &path) {
	Ref<PackedScene> ps = ResourceLoader::get_singleton()->load(path);
	if (ps.is_null()) {
		UtilityFunctions::printerr("Missing model: ", path);
		return;
	}
	root = Object::cast_to<Node3D>(ps->instantiate());
	if (parent) parent->add_child(root);
	TypedArray<Node> s = root->find_children("*", "Skeleton3D", true, false), m = root->find_children("*", "MeshInstance3D", true, false);
	sk = Object::cast_to<Skeleton3D>((Object *)s[0]);
	mesh = Object::cast_to<MeshInstance3D>((Object *)m[0]);
	mesh->set_custom_aabb(AABB(Vector3(-200, -5, -200), Vector3(400, 30, 400))); // bones move in world space
	skin = mesh->get_skin();

	bone.clear(), rest.clear();
	auto get = [&](const String &n) {
		int i = sk->find_bone(n);
		if (i < 0) UtilityFunctions::printerr("Missing bone: ", n);
		bone.push_back(i);
		rest.push_back(sk->get_bone_global_rest(i));
		return (int)bone.size() - 1;
	};
	for (const char *n : { "pelvis", "spine1", "spine2", "spine3", "chest", "neck1", "neck2", "head", "eye_L", "eye_R" }) get(n);
	for (int i = 0; i < 2; i++) {
		String s2 = i == 0 ? "_R" : "_L";
		Limb &l = limb_bone[i];
		l.clav = get("clav" + s2), l.u1 = get("uarm1" + s2), l.u2 = get("uarm2" + s2), l.f1 = get("farm1" + s2), l.f2 = get("farm2" + s2), l.hand = get("hand" + s2);
		for (int f = 0; f < 5; f++)
			for (int k = 0; k < 3; k++) l.finger[f][k] = get("f" + String::num_int64(f + 1) + String::num_int64(k + 1) + s2);
		l.t1 = get("thigh1" + s2), l.t2 = get("thigh2" + s2), l.s1 = get("shin1" + s2), l.s2 = get("shin2" + s2), l.foot = get("foot" + s2), l.toes = get("toes" + s2);
		Vector3 palm_n = rest[l.hand].basis.xform_inv(rest[l.finger[2][0]].basis.get_column(2));
		palm_sign[i] = palm_n.x > 0 ? 1.f : -1.f;
		palm_at[i] = Vector3(palm_sign[i] * .0385f, .083f, 0);
		cup_at[i] = Vector3(palm_sign[i] * .056f, .095f, 0);
	}
	const Limb &l = limb_bone[0];
	auto dist = [&](int a, int b) { return (rest[a].origin - rest[b].origin).length(); };
	upper = dist(l.u1, l.f1), fore = dist(l.f1, l.hand), thigh = dist(l.t1, l.s1), shin = dist(l.s1, l.foot);
	hip_h = rest[PELVIS].origin.y, ankle_h = rest[l.foot].origin.y;
	Vector3 ft = rest[l.toes].origin - rest[l.foot].origin;
	foot_len = Vector2(ft.x, ft.z).length();
	joint_off = (rest[limb_bone[0].t1].origin + rest[limb_bone[1].t1].origin) * .5f - rest[PELVIS].origin;
	joint_h = rest[PELVIS].origin.y + joint_off.y;
	pose = rest;
	learn_grip(0), learn_grip(1);
}

void Rig::dress(const std::function<Ref<Material>(const String &)> &pick) {
	if (!mesh) return;
	Ref<Mesh> m = mesh->get_mesh();
	for (int i = 0; i < m->get_surface_count(); i++) {
		Ref<Material> old = m->surface_get_material(i);
		mesh->set_surface_override_material(i, pick(old.is_valid() ? old->get_name() : String()));
	}
}

static Vector3 bend(Vector3 a, Vector3 &c, float l1, float l2, Vector3 pole) {
	Vector3 d = c - a;
	float len = d.length(), mx = (l1 + l2) * .9985f, mn = std::fabs(l1 - l2) + .06f;
	Vector3 u = len > 1e-4f ? d / len : Vector3(0, -1, 0);
	float l = std::min(std::max(len, mn), mx);
	c = a + u * l;
	float k = (l1 * l1 - l2 * l2 + l * l) / (2 * l);
	return a + u * k + pole * std::sqrt(std::max(l1 * l1 - k * k, 0.f));
}

void Rig::trunk(const BodyPose &p) {
	if (!sk) return;
	const Vector3 up(0, 1, 0);
	// ---- trunk: a curve from the hips to the shoulders, then up to the eyes
	Vector3 pelvis_up = p.pelvis_up.length_squared() > .1f ? p.pelvis_up.normalized() : (up + p.spine.normalized()).normalized();
	Basis qp = frame(Vector3(), pelvis_up, p.front).basis, qc = frame(Vector3(), p.spine, p.chest_front).basis;
	Vector3 look = p.look.normalized();
	Basis qh = frame(Vector3(), up + look * .0001f - look * look.y * .999f, look).basis;
	{ // the neck only turns so far
		Quaternion rel = (qc.inverse() * qh).get_rotation_quaternion();
		float a = rel.get_angle();
		if (a > (float)PI_) a = 2 * (float)PI_ - a;
		if (a > 1.30f) qh = slerp(qc, qh, 1.30f / a);
	}
	pose[PELVIS] = Transform3D(qp, p.hip);
	const float W[] = { .22f, .50f, .80f, 1.f };
	for (int i = 0; i < 4; i++) {
		int b = SPINE1 + i;
		pose[b] = Transform3D(slerp(qp, qc, W[i]), pose[b - 1].xform(rest[b].origin - rest[b - 1].origin));
	}
	for (int i = 0; i < 3; i++) {
		int b = NECK1 + i;
		pose[b] = Transform3D(slerp(qc, qh, i == 0 ? .30f : (i == 1 ? .65f : 1.f)), pose[b - 1].xform(rest[b].origin - rest[b - 1].origin));
	}
	for (int b : { EYE_L, EYE_R }) {
		Vector3 e = pose[HEAD].xform(rest[b].origin - rest[HEAD].origin);
		Basis q = pose[HEAD].basis;
		Vector3 to = p.eyes.length_squared() > 0 ? (p.eyes - e).normalized() : q.get_column(2);
		Quaternion t = arc(q.get_column(2), to);
		float a = t.get_angle();
		if (a > .38f) t = Quaternion().slerp(t, .38f / a);
		pose[b] = Transform3D(Basis(t) * q, e);
	}
}

// ------------------------------------------------------------------ hands and arms

/// Closes the fingers around the grip of a racquet, joint after joint until each one touches it.
void Rig::learn_grip(int limb) {
	const Limb &l = limb_bone[limb];
	const Vector3 n(palm_sign[limb], 0, 0), h(0, SLANT_Y, SLANT_Z), e(0, SLANT_Z, -SLANT_Y), A = palm_at[limb]; // out of the palm, along the handle, towards the fingers
	const float R = .0160f;
	auto off_axis = [&](Vector3 p) { p -= A; return (p - h * p.dot(h)).length(); };
	static const float LAST[5] = { .030f, .026f, .027f, .026f, .021f }, FLESH[3] = { .0125f, .0105f, .0085f }, SPREAD[5] = { 0, .10f, -.02f, -.10f, -.14f };
	static const float MOST[3] = { 1.55f, 1.85f, 1.15f };
	for (int f = 1; f < 5; f++) {
		Transform3D at; // in the hand's own space
		for (int k = 0; k < 3; k++) {
			int b = l.finger[f][k], parent = k ? l.finger[f][k - 1] : l.hand;
			Transform3D rel = rest[parent].affine_inverse() * rest[b];
			float len = k < 2 ? (rest[l.finger[f][k + 1]].origin - rest[b].origin).length() : LAST[f];
			Basis side = k == 0 ? Basis(Vector3(0, 0, 1), SPREAD[f] * -palm_sign[limb]) : Basis();
			float a = 0;
			for (; a < MOST[k]; a += .02f) {
				Transform3D t = at * rel * Transform3D(side * Basis(Vector3(1, 0, 0), a), Vector3());
				float d = 1;
				for (float s : { .35f, .6f, .85f, 1.f }) d = std::min(d, off_axis(t.origin + t.basis.get_column(1) * (len * s)));
				if (d < R + FLESH[k]) break;
			}
			clasp[limb][f][k] = side * Basis(Vector3(1, 0, 0), a);
			at = at * rel * Transform3D(clasp[limb][f][k], Vector3());
		}
	}
	// the thumb closes the ring from the other side
	auto thumb = [&](const float *x, Vector3 &joint, Vector3 &tip) {
		Transform3D at;
		for (int k = 0; k < 3; k++) {
			int b = l.finger[0][k], parent = k ? l.finger[0][k - 1] : l.hand;
			Vector3 v(x[k * 2], 0, x[k * 2 + 1]);
			float a = v.length();
			clasp[limb][0][k] = a > 1e-5f ? Basis(v / a, a) : Basis();
			at = at * (rest[parent].affine_inverse() * rest[b]) * Transform3D(clasp[limb][0][k], Vector3());
			if (k == 2) joint = at.origin, tip = at.origin + at.basis.get_column(1) * LAST[0];
		}
	};
	const Vector3 tip_to = A + h * .022f + (n * .92f - e * .39f) * (R + .0085f), joint_to = A + h * .006f + (n * .20f - e * .98f) * (R + .0125f);
	float x[6] = {}, best = 1e9f;
	auto cost = [&]() {
		Vector3 j, t;
		thumb(x, j, t);
		float c = (t - tip_to).length_squared() + .6f * (j - joint_to).length_squared();
		for (int i = 0; i < 6; i++) c += (i % 2 ? 6e-5f : 2.5e-5f) * x[i] * x[i];
		return c;
	};
	best = cost();
	for (float step = .3f; step > .004f; step *= .6f)
		for (int turn = 0; turn < 6; turn++)
			for (int i = 0; i < 6; i++)
				for (float s : { step, -step }) {
					float old = x[i];
					x[i] = Math::clamp(old + s, -1.1f, 1.1f);
					float c = cost();
					if (c < best) best = c;
					else x[i] = old;
				}
	Vector3 j, t;
	thumb(x, j, t);
}

/// A hand at rest: every finger bends a little more than its neighbour towards the thumb, and the thumb lies beside them.
Basis Rig::relaxed(int limb, int f, int k, float c) const {
	if (f == 0) return slerp(Basis(), clasp[limb][0][k], .22f + .55f * c);
	static const float SHARE[3] = { .62f, 1.12f, .62f }, IN[5] = { 0, .07f, 0, -.07f, -.11f };
	float more = c * (1 - c) * .34f * (f - 2), a = (c * 1.45f + more) * SHARE[k];
	Basis r(Vector3(1, 0, 0), a);
	return k == 0 ? Basis(Vector3(0, 0, 1), IN[f] * -palm_sign[limb]) * r : r;
}

Basis Rig::grip_basis(int limb, Vector3 handle, Vector3 palm) const {
	Vector3 h = handle.normalized(), x = palm * palm_sign[limb];
	x -= h * x.dot(h);
	x = x.length_squared() > 1e-6f ? x.normalized() : frame(Vector3(), h, Vector3(0, 1, 0)).basis.get_column(0);
	Vector3 q = x.cross(h);
	return Basis(x, h * SLANT_Y - q * SLANT_Z, h * SLANT_Z + q * SLANT_Y);
}

Vector3 Rig::raised_shoulder(int limb, Vector3 wrist, Quaternion *lift) const {
	const Limb &l = limb_bone[limb];
	const Transform3D &chest = pose[CHEST];
	Vector3 sh = chest.xform(rest[l.u1].origin - rest[CHEST].origin);
	Vector3 u0 = rest[l.u1].basis.get_column(1), u1 = chest.basis.xform_inv((wrist - sh).normalized());
	Quaternion q = Quaternion().slerp(arc(u0, u1), .20f);
	if (lift) *lift = q;
	return chest.xform(rest[l.clav].origin - rest[CHEST].origin) + (chest.basis * Basis(q)).xform(rest[l.u1].origin - rest[l.clav].origin);
}

void Rig::lay(int limb, Vector3 wrist, Vector3 pole, Vector3 &f, Vector3 &hinge, Vector3 &elbow) const {
	Vector3 sh = raised_shoulder(limb, wrist), u = (wrist - sh).normalized(), pp = pole - u * pole.dot(u);
	pp = pp.length_squared() > 1e-6f ? pp.normalized() : frame(Vector3(), u, Vector3(0, -1, 0)).basis.get_column(2);
	Vector3 w = wrist;
	elbow = bend(sh, w, upper, fore, pp);
	f = (w - elbow).normalized(), hinge = pp.cross(u).normalized();
}

// How far a wrist goes, in radians.
static constexpr float EXT[2] = { -1.10f, 1.05f }, DEV[2] = { -.38f, .70f }, PRON[2] = { -1.45f, 1.45f };

// The neutral hand continues the forearm with the thumb on the inside of the elbow; x is then the elbow's axis on both sides.
Rig::Wrist Rig::read(int limb, Vector3 f, Vector3 hinge, const Basis &hand, float was) const {
	Basis m = Basis(hinge, f, hinge.cross(f)).transposed() * hand;
	float s = palm_sign[limb];
	Vector3 cx = m.get_column(0), cy = m.get_column(1), cz = m.get_column(2);
	float turn = s * std::atan2(-cx.z, cx.x);
	if (std::fabs(turn) > PRON[1] && turn * was < 0) turn -= std::copysign((float)(2 * PI_), turn); // beyond both end stops: stay at the one it is at
	return { s * std::asin(Math::clamp(cx.y, -1.f, 1.f)), -std::atan2(-cz.y, cy.y), turn };
}

Basis Rig::write(int limb, Vector3 f, Vector3 hinge, const Wrist &w) const {
	float s = palm_sign[limb];
	return Basis(f, s * w.pron) * Basis(hinge, f, hinge.cross(f)) * Basis(Vector3(0, 0, 1), s * w.ext) * Basis(Vector3(1, 0, 0), -w.dev);
}

static float ache(float v, const float *lim) {
	float over = std::max(std::max(lim[0] - v, v - lim[1]), 0.f), half = v < 0 ? -lim[0] : lim[1];
	return .30f * (v / half) * (v / half) + 9.f * over + 14.f * over * over;
}

float Rig::ache(const Wrist &w) { return ::ache(w.ext, EXT) + ::ache(w.dev, DEV) + ::ache(w.pron, PRON); }

float Rig::awkward(int limb, Vector3 wrist, Vector3 pole) const {
	Vector3 sh = raised_shoulder(limb, wrist), f, hinge, el;
	lay(limb, wrist, pole, f, hinge, el);
	Vector3 mid = (el + wrist) * .5f;
	return 5.f * std::max(0.f, el.y - std::max(sh.y, wrist.y - fore * .55f)) / upper + 9.f * ((outside(el, .045f) - el).length() + (outside(mid, .035f) - mid).length());
}

Rig::Wrist Rig::read_wrist(int limb, Vector3 wrist, Vector3 pole, const Basis &hand) const {
	Vector3 f, hinge, el;
	lay(limb, wrist, pole, f, hinge, el);
	return read(limb, f, hinge, hand);
}

float Rig::strain(int limb, Vector3 wrist, Vector3 pole, const Basis &hand, const Wrist &was) const {
	Vector3 f, hinge, el;
	lay(limb, wrist, pole, f, hinge, el);
	Wrist w = read(limb, f, hinge, hand, was.pron);
	return ache(w);
}

Vector3 Rig::best_pole(int limb, Vector3 wrist, const Basis &hand, Vector3 hint, Vector3 before, float ease, const Wrist &was) const {
	Vector3 sh = raised_shoulder(limb, wrist), u = (wrist - sh).normalized();
	auto across = [&](Vector3 v) { v -= u * v.dot(u); return v.length_squared() > 1e-6f ? v.normalized() : Vector3(); };
	Vector3 a = across(hint), b = across(before);
	if (a == Vector3()) a = across(Vector3(0, -1, 0));
	Vector3 c = u.cross(a);
	const int N = 24;
	float cost[N];
	int best = 0;
	for (int i = 0; i < N; i++) {
		float t = (float)(2 * PI_ * i / N);
		Vector3 pole = a * std::cos(t) + c * std::sin(t), f, hinge, el;
		lay(limb, wrist, pole, f, hinge, el);
		Wrist w = read(limb, f, hinge, hand, was.pron);
		cost[i] = ache(w) * ease + .9f * (1 - std::cos(t)) + .35f * (1 - pole.dot(b));
		cost[i] += awkward(limb, wrist, pole);
		if (cost[i] < cost[best]) best = i;
	}
	float l = cost[(best + N - 1) % N], m = cost[best], r = cost[(best + 1) % N], d = l + r - 2 * m;
	float t = (float)(2 * PI_ / N) * (best + (d > 1e-5f ? Math::clamp(.5f * (l - r) / d, -.5f, .5f) : 0));
	return a * std::cos(t) + c * std::sin(t);
}

Rig::Arm Rig::fit(int limb, Vector3 wrist, Vector3 pole, const Basis &hand, const Wrist &was) const {
	Vector3 f, hinge, el;
	lay(limb, wrist, pole, f, hinge, el);
	return fit(limb, wrist, pole, read(limb, f, hinge, hand, was.pron));
}

Rig::Arm Rig::fit(int limb, Vector3 wrist, Vector3 pole, Wrist w) const {
	Arm a;
	a.wrist = wrist, a.pole = pole;
	a.bend = { Math::clamp(w.ext, EXT[0], EXT[1]), Math::clamp(w.dev, DEV[0], DEV[1]), Math::clamp(w.pron, PRON[0], PRON[1]) };
	Vector3 f, hinge, el;
	lay(limb, wrist, pole, f, hinge, el);
	a.hand = write(limb, f, hinge, a.bend);
	return a;
}

Vector3 Rig::within(int limb, Vector3 wrist) const {
	for (int i = 0; i < 2; i++) { // the shoulder moves along
		Vector3 sh = raised_shoulder(limb, wrist), d = wrist - sh;
		float len = d.length(), most = (upper + fore) * .994f, least = std::fabs(upper - fore) + .10f;
		if (len > most) wrist = sh + d * (most / len);
		else if (len < least) wrist = sh + (len > 1e-3f ? d / len : pose[CHEST].basis.get_column(2)) * least;
	}
	return wrist;
}

/// The trunk is an oval column from the hips to the shoulders.
Vector3 Rig::outside(Vector3 p, float margin, bool to_front) const {
	Vector3 top = (shoulder(0) + shoulder(1)) * .5f, axis = top - pose[PELVIS].origin;
	float len = axis.length(), t = (p - pose[PELVIS].origin).dot(axis) / (len * len);
	if (t < -.15f || t > 1.02f) return p;
	Vector3 c = pose[PELVIS].origin + axis * t, d = p - c;
	const Basis &q = pose[CHEST].basis;
	float x = d.dot(q.get_column(0)) / (.150f + margin), z = d.dot(q.get_column(2)) / (.115f + margin), r = std::sqrt(x * x + z * z);
	if (r >= 1) return p;
	if (r < .05f && !to_front) return p + q.get_column(2) * (.115f + margin);
	float edge = smooth01((1.02f - t) / .10f) * smooth01((t + .15f) / .10f);
	if (to_front) return p + q.get_column(2) * ((std::sqrt(1 - x * x) - z) * (.115f + margin) * edge); // a hand belongs in front of the body
	float k = (1 / r - 1) * edge;
	return p + (q.get_column(0) * (x * (.150f + margin)) + q.get_column(2) * (z * (.115f + margin))) * k;
}

Rig::Wrist Rig::wrist_now(int limb) const {
	const Limb &l = limb_bone[limb];
	Vector3 a = pose[l.u1].origin, e = pose[l.f1].origin, w = pose[l.hand].origin, u = (w - a).normalized(), pole = e - a;
	pole = (pole - u * pole.dot(u)).normalized();
	return read(limb, (w - e).normalized(), pole.cross(u).normalized(), pose[l.hand].basis);
}

// ------------------------------------------------------------------ the whole body

void Rig::solve(const BodyPose &p) {
	if (!sk) return;
	const Vector3 up(0, 1, 0);
	trunk(p);
	Basis qp = pose[PELVIS].basis, qc = pose[CHEST].basis;
	for (int i = 0; i < 2; i++) {
		const Limb &l = limb_bone[i];
		Vector3 wrist = p.hand[i], pole = p.elbow[i];
		Quaternion lift;
		Vector3 sh = raised_shoulder(i, wrist, &lift); // the shoulder blade follows the arm a little
		pose[l.clav] = Transform3D(qc * Basis(lift) * rest[l.clav].basis, pose[CHEST].xform(rest[l.clav].origin - rest[CHEST].origin));
		Vector3 u0 = rest[l.u1].basis.get_column(1), u = (wrist - sh).normalized(), pp = pole - u * pole.dot(u);
		pp = pp.length_squared() > 1e-6f ? pp.normalized() : Vector3(0, -1, 0);
		Vector3 el = bend(sh, wrist, upper, fore, pp);
		Transform3D full = frame(sh, el, -pp), low = frame(el, wrist, -pp);
		Basis hb;
		if (p.fitted) {
			Vector3 y = p.hand_dir[i].normalized(), x = p.hand_across[i] * palm_sign[i];
			x = (x - y * x.dot(y)).normalized();
			hb = Basis(x, y, x.cross(y));
		} else {
			Vector3 f = (wrist - el).normalized();
			if (p.hand_dir[i].length_squared() > 1e-4f) f = (f * .7f + p.hand_dir[i] * .6f).normalized();
			hb = frame(Vector3(), f, p.hand_across[i]).basis;
		}
		// spread the twist along the arm so the skin does not wring at the shoulder and wrist
		Basis swing = qc * Basis(arc(u0, qc.xform_inv((el - sh).normalized()))) * rest[l.u1].basis;
		pose[l.u1] = Transform3D(Basis(swing.get_column(1).normalized(), twist(swing, full.basis.get_column(2)) * .5f) * swing, sh);
		pose[l.u2] = full;
		pose[l.f1] = low;
		float t0 = twist(rest[l.f1].basis, rest[l.hand].basis.get_column(2)), t1 = twist(low.basis, hb.get_column(2)), dt = t1 - t0;
		while (dt > (float)PI_) dt -= 2 * (float)PI_;
		while (dt < -(float)PI_) dt += 2 * (float)PI_;
		pose[l.f2] = Transform3D(Basis(low.basis.get_column(1).normalized(), dt * .55f) * low.basis, el);
		pose[l.hand] = Transform3D(hb, wrist);
		// ---- fingers
		for (int f = 0; f < 5; f++) {
			int parent = l.hand;
			for (int k = 0; k < 3; k++) {
				int b = l.finger[f][k];
				Transform3D rel = rest[parent].affine_inverse() * rest[b];
				Basis turn = p.close[i] >= 1 ? clasp[i][f][k] : (p.close[i] <= 0 ? relaxed(i, f, k, p.curl[i]) : slerp(relaxed(i, f, k, p.curl[i]), clasp[i][f][k], p.close[i]));
				pose[b] = pose[parent] * rel * Transform3D(turn, Vector3());
				parent = b;
			}
		}
		// ---- legs
		Vector3 hp = pose[PELVIS].xform(rest[l.t1].origin - rest[PELVIS].origin), an = p.ankle[i];
		Vector3 lu = (an - hp).normalized(), kp = p.knee[i] - lu * p.knee[i].dot(lu);
		Vector3 kn = bend(hp, an, thigh, shin, kp.normalized());
		Transform3D tf = frame(hp, kn, p.knee[i]);
		Vector3 l0 = rest[l.t1].basis.get_column(1);
		Basis ls = qp * Basis(arc(l0, qp.xform_inv((kn - hp).normalized()))) * rest[l.t1].basis;
		pose[l.t1] = Transform3D(Basis(ls.get_column(1).normalized(), twist(ls, tf.basis.get_column(2)) * .5f) * ls, hp);
		pose[l.t2] = tf;
		pose[l.s1] = pose[l.s2] = frame(kn, an, p.knee[i]);
		Vector3 toe = p.toe[i].normalized();
		Transform3D ft = frame(an, an + toe, up);
		pose[l.foot] = ft;
		Vector3 ball = ft.xform(rest[l.foot].basis.xform_inv(rest[l.toes].origin - rest[l.foot].origin));
		Vector3 flat = toe.y < 0 ? Vector3(toe.x, toe.y * .25f, toe.z) : toe; // toes stay flat while the heel lifts
		pose[l.toes] = frame(ball, ball + flat, up);
	}
}

void Rig::apply() {
	if (!sk) return;
	for (size_t i = 0; i < bone.size(); i++) {
		sk->set_bone_pose_position(bone[i], pose[i].origin);
		sk->set_bone_pose_rotation(bone[i], pose[i].basis.get_rotation_quaternion());
	}
}

void Rig::bake(PackedVector3Array &v, PackedVector3Array &n, PackedVector2Array &uv, PackedInt32Array &idx) const {
	Array a = mesh->get_mesh()->surface_get_arrays(0);
	PackedVector3Array v0 = a[Mesh::ARRAY_VERTEX], n0 = a[Mesh::ARRAY_NORMAL];
	PackedInt32Array b = a[Mesh::ARRAY_BONES];
	PackedFloat32Array w = a[Mesh::ARRAY_WEIGHTS];
	uv = a[Mesh::ARRAY_TEX_UV];
	idx = a[Mesh::ARRAY_INDEX];
	int per = (int)(b.size() / v0.size());
	std::vector<Transform3D> m(skin->get_bind_count());
	for (int i = 0; i < skin->get_bind_count(); i++) {
		int sb = skin->get_bind_bone(i);
		if (sb < 0) sb = sk->find_bone(skin->get_bind_name(i));
		for (size_t k = 0; k < bone.size(); k++)
			if (bone[k] == sb) m[i] = pose[k] * skin->get_bind_pose(i);
	}
	v.resize(v0.size()), n.resize(v0.size());
	for (int i = 0; i < v0.size(); i++) {
		Vector3 p, q;
		for (int k = 0; k < per; k++) {
			float t = w[i * per + k];
			if (t <= 0) continue;
			p += m[b[i * per + k]].xform(v0[i]) * t;
			q += m[b[i * per + k]].basis.xform(n0[i]) * t;
		}
		v[i] = p, n[i] = q.normalized();
	}
}
