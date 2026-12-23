#pragma once
#include "util.h"
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <godot_cpp/classes/skeleton3d.hpp>
#include <godot_cpp/classes/skin.hpp>
#include <functional>

/// A few points and directions that describe a whole body. Limb 0 is the right one, 1 the left.
struct BodyPose {
	Vector3 hip, spine = Vector3(0, 1, 0), front, chest_front, look, eyes;
	Vector3 pelvis_up; // left at zero, the pelvis follows half of the spine's lean
	Vector3 hand[2], hand_dir[2], hand_across[2], elbow[2]; // wrist, where the fingers point, where the palm looks, where the elbow points
	bool fitted = false; // hands and elbows are exactly right already (see Rig::fit); otherwise a loose hand follows the forearm
	float curl[2] = { .35f, .35f };  // relaxed fingers: 0 straight, 1 a fist
	float close[2] = {};             // 1: the fingers are wrapped around a handle
	Vector3 ankle[2], toe[2], knee[2];
	Vector3 racquet, racquet_dir, racquet_front;
	static BodyPose mix(const BodyPose &a, const BodyPose &b, float t);
};

/// A skinned human whose 64 bones are solved from a BodyPose with inverse kinematics.
class Rig {
public:
	enum Bone { PELVIS, SPINE1, SPINE2, SPINE3, CHEST, NECK1, NECK2, HEAD, EYE_L, EYE_R, ARM_FIRST };
	Node3D *root = nullptr;
	MeshInstance3D *mesh = nullptr;
	float upper = .28f, fore = .27f, thigh = .47f, shin = .47f, hip_h = 1.f, ankle_h = .08f, foot_len = .16f;

	void load(Node3D *parent, const String &path);
	/// Called once per surface with the part's name: skin, shirt, shorts, shoes, hair, eyes, brows, headband, wristband.
	void dress(const std::function<Ref<Material>(const String &)> &pick);
	void solve(const BodyPose &p);
	/// Only hips, spine, neck and head. After this the shoulders and hip joints are known.
	void trunk(const BodyPose &p);
	Vector3 shoulder(int limb) const { return pose[CHEST].xform(rest[limb_bone[limb].u1].origin - rest[CHEST].origin); }
	Vector3 hip_joint(int limb) const { return pose[PELVIS].xform(rest[limb_bone[limb].t1].origin - rest[PELVIS].origin); }
	Vector3 joint_off; // from the pelvis bone to the point between the hip joints
	float joint_h = .93f; // height of that point when standing
	void apply();
	Vector3 head_pos() const { return pose[HEAD].origin; }
	/// The middle of whatever the hand is wrapped around, and of a ball lying in it.
	Vector3 palm(int limb) const { return pose[limb_bone[limb].hand].xform(palm_at[limb]); }
	Vector3 cup(int limb) const { return pose[limb_bone[limb].hand].xform(cup_at[limb]); }

	/// How a wrist is bent, in radians: ext back (+) or in, dev to the little finger (+) or the thumb, pron palm turned down (+) or up.
	struct Wrist { float ext = 0, dev = 0, pron = 0; };
	/// An arm that a person could really hold like that.
	struct Arm {
		Vector3 wrist, pole; // pole: which way the elbow points
		Basis hand;
		Wrist bend;
	};
	/// The hand on a handle that points along `handle`, with the palm looking along `palm`.
	Basis grip_basis(int limb, Vector3 handle, Vector3 palm) const;
	Vector3 handle_of(int limb, const Basis &hand) const { return hand.xform(Vector3(0, SLANT_Y, SLANT_Z)); }
	Vector3 palm_of(int limb, const Basis &hand) const { return hand.get_column(0) * palm_sign[limb]; }
	Vector3 grip_at(int limb) const { return palm_at[limb]; }
	Vector3 cup_in(int limb) const { return cup_at[limb]; }
	/// Finds the elbow that suits this hand best, close to `hint` and to where it was.
	Vector3 best_pole(int limb, Vector3 wrist, const Basis &hand, Vector3 hint, Vector3 before, float ease, const Wrist &was) const;
	/// How uncomfortable a hand is with the elbow there; below about 1 is fine.
	float strain(int limb, Vector3 wrist, Vector3 pole, const Basis &hand, const Wrist &was) const;
	/// Bends the wrist only as far as a wrist goes. `was`: the wrist a moment ago, so that a forearm at its end stop doesn't jump to the other one.
	Arm fit(int limb, Vector3 wrist, Vector3 pole, const Basis &hand, const Wrist &was) const;
	Arm fit(int limb, Vector3 wrist, Vector3 pole, Wrist bend) const;
	/// The nearest point the wrist can reach, and the nearest one outside the body.
	Vector3 within(int limb, Vector3 wrist) const;
	Vector3 outside(Vector3 p, float margin, bool to_front = false) const;
	Wrist read_wrist(int limb, Vector3 wrist, Vector3 pole, const Basis &hand) const;
	/// What a pose costs apart from the wrist: a lifted elbow, an arm through the ribs.
	float awkward(int limb, Vector3 wrist, Vector3 pole) const;
	static float ache(const Wrist &w);
	Wrist wrist_now(int limb) const; // as shown, for the tests
	const Basis &chest_basis() const { return pose[CHEST].basis; }
	/// Bakes the mesh in its current pose, for crowds.
	void bake(PackedVector3Array &v, PackedVector3Array &n, PackedVector2Array &uv, PackedInt32Array &idx) const;

private:
	struct Limb { int clav, u1, u2, f1, f2, hand, finger[5][3], t1, t2, s1, s2, foot, toes; };
	Skeleton3D *sk = nullptr;
	Limb limb_bone[2];
	std::vector<int> bone; // our order -> skeleton index
	std::vector<Transform3D> rest, pose;
	static constexpr float SLANT_Y = .707f, SLANT_Z = .7072f; // a handle runs diagonally across the palm, from the heel to the first finger
	Vector3 palm_at[2], cup_at[2];
	Basis clasp[2][5][3]; // finger joints around the grip of a racquet
	float palm_sign[2] = { 1, 1 };
	Array arrays;
	Ref<Skin> skin;

	void learn_grip(int limb);
	Vector3 raised_shoulder(int limb, Vector3 wrist, Quaternion *lift = nullptr) const;
	void lay(int limb, Vector3 wrist, Vector3 pole, Vector3 &fore, Vector3 &hinge, Vector3 &elbow) const;
	Wrist read(int limb, Vector3 fore, Vector3 hinge, const Basis &hand, float was = 0) const;
	Basis write(int limb, Vector3 fore, Vector3 hinge, const Wrist &w) const;
	Basis relaxed(int limb, int finger, int joint, float curl) const;
	static Transform3D frame(Vector3 a, Vector3 b, Vector3 front);
	static Basis slerp(const Basis &a, const Basis &b, float t);
	static Quaternion arc(Vector3 a, Vector3 b);
	static float twist(const Basis &from, const Vector3 &z_to);
};
