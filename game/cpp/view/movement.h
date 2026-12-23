#pragma once
#include "util.h"

/// One pose of the movement library, in the athlete's own frame: x right, y up, z ahead, in units of hip height.
struct Gait {
	enum { HIP = 0, PELVIS_UP = 3, PELVIS_FRONT = 6, CHEST_UP = 9, CHEST_FRONT = 12, BALL = 15, TOE = 21, KNEE = 27, HAND = 33, ELBOW = 39, CONTACT = 45, MOVE = 47, N = 50 };
	float v[N] = {};
	Vector3 get(int o) const { return Vector3(v[o], v[o + 1], v[o + 2]); }
	Vector3 get(int o, int limb) const { return get(o + 3 * limb); }
	void set(int o, Vector3 p) { v[o] = p.x, v[o + 1] = p.y, v[o + 2] = p.z; }
	void set(int o, int limb, Vector3 p) { set(o + 3 * limb, p); }
};

/// Carries the difference between two motions over a switch and lets it fade like a spring, so nothing ever jumps.
template <int N> struct Carry {
	float x[N] = {}, v[N] = {};
	float x0[N], v0[N], t = 0, len = 0; // a difference that must be gone in time follows a fixed curve instead
	void take(const float *was, const float *was_v, const float *now, const float *now_v, float within = 0) {
		for (int i = 0; i < N; i++) x0[i] = x[i] = was[i] - now[i], v0[i] = v[i] = was_v[i] - now_v[i];
		t = 0, len = within;
	}
	void fade(float half_life, float dt, float left = 9) {
		if (len > 0) {
			t += dt;
			len = std::min(len, t + std::max(left, 0.f));
			float u = len > 1e-4f ? std::min(t / len, 1.f) : 1.f, a = (1 + 2 * u) * (1 - u) * (1 - u), b = u * (1 - u) * (1 - u) * len;
			float da = 6 * u * (u - 1) / std::max(len, .01f), db = (1 - u) * (1 - 3 * u);
			for (int i = 0; i < N; i++) x[i] = a * x0[i] + b * v0[i], v[i] = da * x0[i] + db * v0[i];
			if (u >= 1) len = 0, std::fill(x, x + N, 0.f), std::fill(v, v + N, 0.f);
			return;
		}
		float y = 2 * .6931f / half_life, e = std::exp(-y * dt);
		for (int i = 0; i < N; i++) {
			float j = v[i] + x[i] * y;
			x[i] = e * (x[i] + j * dt), v[i] = e * (v[i] - j * y * dt);
		}
	}
	void clear() { *this = Carry(); }
};

/// Real people running, shuffling, stopping and walking, from motion capture (see art/motion.py).
class Library {
public:
	static const Library &get();
	struct Clip { int first, count, tag; };
	static constexpr float FPS = 60;
	static constexpr int F = 26;
	struct Ask { float f[F]; int tag; };

	std::vector<Clip> clips;
	int clip_of(int pose) const { return owner[pose]; }
	void sample(float at, bool mirror, Gait &g) const;
	/// The pose that best continues the current one towards where the player is going.
	float find(const Ask &q, int skip, bool skip_mirror, int &pose, bool &mirror) const;
	float cost(const Ask &q, int pose, bool mirror) const;
	bool ready() const { return !data.empty(); }
	int size() const { return (int)owner.size(); }

private:
	std::vector<float> data, feat;
	std::vector<int> owner;
	void load();
};

/// Moves hips and feet: plays the library while the player travels, takes real steps when they stand.
class Mover {
public:
	struct Goal {
		Vector3 pos, vel, ahead[3]; // the player on the ground, and where they will be in .2, .4 and .6 s
		Vector3 fwd, right;         // towards the net, and right of that
		float heading = 0;          // where the body wants to face, measured from the net, right positive
		bool walk = false, stand = false, slide = false;
		Gait still;                 // the pose to hold while standing; hips and trunk measured from the net, not from the body
		Vector3 spot[2];            // where the feet belong while standing
		float toe[2] = {};          // and where they point
		float raise[2] = {};        // a foot held in the air above its spot
		float hurry = 1;            // quicker steps
		int pose_id = 0;            // changes when `still` starts to show something else
		float hip_h = .95f;
	};
	float heading = 0;
	Gait out;          // hips, trunk and arms; feet below
	Vector3 ball[2];   // the ball of each foot in the world
	Vector3 toe[2], knee[2];
	bool down[2] = {}; // foot on the ground
	bool travelling = false;
	float hop = 0;     // both feet off the ground
	int steps = 0;     // feet put down so far, for sounds
	float travel_t = 0;

	void restart() { fresh = true; }
	void update(float dt, const Goal &g);
	/// Jumps; the feet land on their spots.
	void leap(float height, float seconds);
	bool in_air() const { return leap_t > 0; }
	float slid = 0; // metres of sliding this frame

private:
	bool fresh = true, mirror = false;
	float at = 0, rate = 1, search_in = 0;
	Gait last;
	float vel[Gait::N] = {};
	Carry<Gait::N> carry;
	bool locked[2] = {};
	Vector3 lock[2], lock_toe[2], foot_off[2], foot_v[2], last_ball[2];
	struct Step { bool on = false; float t = 0, time = .2f; Vector3 from; float yaw0 = 0, lift = .06f; } step[2];
	Vector3 aim[2]; // where a moving foot is heading, gently following its spot
	float aim_toe[2] = {}, raised[2] = {};
	int pose_id = 0;
	float toe_yaw[2] = {}, leap_t = 0, leap_len = 1, leap_h = 0;

	void play(float dt, const Goal &g);
	void stand(float dt, const Goal &g);
	void ask(const Goal &g, Library::Ask &q) const;
	Gait settled(const Goal &g) const;
	void source(const Goal &g, bool moving, Gait &g0, float *v0) const;
	void change(const Goal &g, bool to_moving);
};
