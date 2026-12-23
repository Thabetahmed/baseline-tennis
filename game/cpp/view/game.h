#pragma once
#include "ai.h"
#include "athlete.h"
#include "human_bot.h"
#include "hud.h"
#include "online.h"
#include "sfx.h"
#include "stadium.h"
#include <godot_cpp/classes/camera3d.hpp>
#include <godot_cpp/classes/camera_attributes_practical.hpp>
#include <godot_cpp/classes/cpu_particles3d.hpp>
#include <godot_cpp/classes/input_event.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/node3d.hpp>
#include <deque>
#include <memory>

/// Ties the simulation to the screen: input, camera, effects, match flow.
class TennisGame : public Node3D {
	GDCLASS(TennisGame, Node3D)

public:
	void _ready() override;
	void _process(double delta) override;
	void _input(const Ref<InputEvent> &e) override;

protected:
	static void _bind_methods() {}

private:
	std::unique_ptr<Sim> sim;
	HumanController *human = nullptr;
	AIController *ai = nullptr;
	Stadium stadium;
	Athlete athletes[2];
	Sfx sfx;
	Hud *hud = nullptr;
	Camera3D *cam = nullptr;
	MeshInstance3D *ball = nullptr, *blob = nullptr, *land_ring = nullptr, *aim_ring = nullptr, *stand_ring = nullptr, *trail = nullptr;
	Ref<ArrayMesh> trail_mesh;
	Ref<ShaderMaterial> dust_mat;
	CPUParticles3D *dust = nullptr, *skid[2] = {};
	Ref<CameraAttributesPractical> lens;
	std::deque<Vector3> tail;

	Screen after_help = Screen::MENU;
	double acc = 0, stand_t = 0, slow = 0, shake = 0, squeak = 0, hint_wait = 12, bounce_ball = 0;
	Vector3 stand_pos, cam_pos, cam_look;
	float cam_fov = 40, mark_t = 0, mark_delay = 0;
	Vector3 mark_at;
	Vec3 first_bounce;
	double first_margin = 9;
	float mood[2] = { 0, 0 };
	int points_seen = 0;
	uint8_t held_before = 0, swallow = 0; // shot buttons: last frame's, and those that only skipped something
	Rng fx{ 7 };        // for sounds and camera choices, so they never disturb the match's own dice

	// playing a friend
	Online net;
	bool online = false; // the match on screen is shared with another computer
	BotBrain online_bot;
	bool test_log = false;
	bool demo = true;

	// television: everything on court is remembered for a few seconds so it can be shown again
	struct Frame { double t; BodyPose pose[2]; Vector3 ball; bool live; };
	std::deque<Frame> film;
	// developer view: the phases of a stroke or a run side by side
	struct Phase1 { float t; BodyPose pose; Vector3 at; Swing act; bool travel; };
	std::vector<Phase1> strip_film;
	std::vector<std::unique_ptr<Athlete>> strip_cast;
	Ref<Image> strip_sheet; // close-ups of body and hands
	int strip_close = 0, strip_shot = 0;
	int strip = 0, strip_who = 0, strip_look = -1, strip_skip = 0;
	float strip_wait = 0, strip_from = -.62f, strip_to = .5f, strip_side = 0;
	void run_strip(float dt);
	void body_test(); // measures how natural the movement is
	double film_t = 0, last_hit_t = 0, land_t = 0, replay_t = -1, replay_end = 0, replay_wait = 0, intro_t = 0, react_t = 0;
	int replay_shot = 0, replay_star = 0, since_replay = 0, react_who = 0;
	Vector3 replay_land;
	bool foot_down[2][2] = {};  // each player's feet, a frame ago
	Vector3 trod[2][2];         // where each foot last left a mark
	Basis ball_turn;
	float slow_fps = 0, spare = 0;
	int quality = 3; // 3 best, 0 lightest
	bool auto_quality = true;

	// developer switches, given after "--" on the command line
	bool bot = false;
	bool selftest = false, force_intro = false;
	int force_replay = -1;
	int test_step = 0, test_fail = 0;
	double test_t = 0, test_x = 0, fast = 1;
	int close = 0; // 1..4: inspect a player from nearby
	String shots;
	double shot_every = 1, shot_next = 1, quit_at = -1;
	int shot_n = 0, shot_count = 0;

	// filming: a chosen match, joined at a chosen moment, seen by television cameras
	int film_seed = 0, scout = 0, tv = 0;
	double film_from = 0, tour = -1;
	void run_scout();
	void run_tour();
	void parse_args();
	void run_selftest(double dt);
	void run_profile(double dt);
	int profile = 0;
	double prof_t = 0, prof_cpu = 0, prof_gpu = 0, prof_dt = 0, prof_n = 0;
	bool prof_first = true;
	void begin(bool demo_match);
	void reset_view();
	void set_screen(Screen s);
	void activate(int action);
	void menu_move(int dx, int dy);
	Keys read_input();
	void begin_online();
	void run_online(double dt);
	void end_online(const String &why);
	void type(const Ref<InputEventKey> &k);
	void paste();
	void handle(const Event &e);
	void on_point(const Event &e);
	void update_world(float dt, float alpha);
	void update_camera(float dt);
	void update_markers(float dt);
	void update_trail();
	void run_replay(float dt);
	void end_replay();
	void focus(float distance, float depth, float amount);
	void footwork(float dt);
	void tune_quality(float dt);
	void set_quality(int q);
	void save_settings();
	bool cinema() const { return replay_t >= 0 || intro_t > 0; }
	void coach(float dt);
	MeshInstance3D *ring(Color c, float inner, float size, float fill = 0);
};
