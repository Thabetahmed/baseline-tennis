#pragma once
#include "movement.h"
#include "rig.h"
#include "sim.h"
#include "strokes.h"
#include <map>

/// Everything that makes one player look like themselves.
struct Look {
	const char *model, *skin;
	Color skin_tint;
	const char *hair;
	Color hair_col;
	const char *eyes, *brows;
	Color shirt, second, accent, shorts, band;
};
const Look &look_of(int opponent); // -1 = you
Ref<Material> person_material(const String &part, const Look &l);

/// A tennis player: works out from the simulation where hands, feet and hips should be, and the rig does the rest.
/// The racquet really does meet the simulated ball at contact.
class Athlete {
public:
	Rig rig;
	BodyPose pose;

	void build(Node3D *parent, int who = -99);
	void set_look(int who);
	/// mood: +1 celebrating, -1 dejected
	void update(float dt, const Player &p, const Sim &sim, float mood);
	void show(const BodyPose &p);
	void restart() { ready = false, mover.restart(), act = Swing::NONE; }
	Swing swing() const { return act; }
	void show_all(bool on);
	float stroke_time() const { return act == Swing::NONE ? 9 : ph; }
	Vector3 meeting() const { return meet; }
	bool both_hands() const { return hold_t > .97f; } // on the racquet
	const Mover &feet() const { return mover; }
	bool one_handed = false; // plays the backhand with one hand
	Vector3 ball_hand() const { return left_hand; } // where a ball lies in the free hand

private:
	Node3D *parent = nullptr, *racquet = nullptr;
	MeshInstance3D *contact[2] = {};
	Ref<StandardMaterial3D> paint;
	Ref<ShaderMaterial> strings;
	int shown = -99;
	std::map<int, Rig> cast;

	/// Trunk, arms and racquet, measured from the player's spot: x right of the net direction, y up, z towards the net.
	/// The racquet arm is described the way a body works: where the hand is, where the elbow points (seen from the chest) and how the wrist is bent.
	struct Upper {
		Vector3 hand, dir, bend, elbow, off, chest_up, chest_front, turn;
		static constexpr int N = 24;
		float *f() { return reinterpret_cast<float *>(this); }
	};
	Mover mover;
	Upper upper, before;
	float upper_v[Upper::N] = {};
	Carry<Upper::N> carry;
	Swing act = Swing::NONE;
	float ph = 0, wing = 1;     // seconds from contact, and the side it is hit on
	int source = -1;            // what the arms are doing, to notice a change
	Vector3 meet, reach_off;    // where racquet and ball meet, and how far that is from the textbook contact point
	bool planted = false, hopped = false, split = false, open_stance = false;
	float squat = .1f, squat_v = 0, idle = 0, mood_s = 0, curl_s = .3f, grip_s = .35f, hold_t = 0, hold_v = 0, hold_d = .235f, hold_dv = 0, over_w = 0, upright = 0, run_s = 0, land_t = 9, drop = 0;
	StrokePose shown_pose; // the last stroke pose, to fade out from
	Vector3 left_hand, look_s, lean_s;
	Vector3 pole_s[2], palm_s;     // elbows, seen from the chest, and the free hand's palm on the racquet
	Rig::Wrist loose_s;            // the free hand when it holds nothing
	Rig::Wrist wrist_s[2];         // both wrists as they are
	Basis free_hand, racquet_hand;
	Vector3 free_at;               // the free wrist, seen from the chest
	Vector3 off_fix, off_was;      // lets the free arm flow on after the ball has left it
	bool had_ball = false, let_go = false;
	float dodge = 0;               // stepping aside for a ball aimed at the body
	float pole_turn = 0;           // elbow correction for a ball that isn't where the textbook has it
	Vec3 last_vel;
	bool ready = false;

	void pick_swing(const Player &p, const Sim &sim);
	struct ArmKey { Vector3 pole, bend; };
	/// Elbow and wrist of the right arm through a whole textbook stroke. Worked out once: the smoothest way through that a real arm could take.
	const std::vector<ArmKey> &arm_path(Swing s);
	ArmKey arm_at(Swing s, float t);
	/// How to turn a hand around a handle so that the arm stays comfortable.
	Vector3 easy_palm(int limb, Vector3 point, Vector3 handle, Vector3 pole, Vector3 like, float liking, Vector3 before) const;
	void build_racquet();
};
