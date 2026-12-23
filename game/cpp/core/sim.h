#pragma once
#include "physics.h"
#include "score.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

/// Small, fast and identical on every computer, unlike the standard library's distributions. Online play depends on that.
struct Rng {
	using result_type = uint32_t;
	uint64_t s = 0x853c49e6748fea9bULL;
	void seed(uint64_t v) {
		s = v * 0x9E3779B97F4A7C15ULL + 0x853c49e6748fea9bULL;
		(*this)(), (*this)();
	}
	static constexpr uint32_t min() { return 0; }
	static constexpr uint32_t max() { return 0xFFFFFFFFu; }
	uint32_t operator()() { // PCG32
		uint64_t o = s;
		s = o * 6364136223846793005ULL + 0xda3e39cb94b95bdbULL;
		uint32_t x = (uint32_t)(((o >> 18) ^ o) >> 27), r = (uint32_t)(o >> 59);
		return (x >> r) | (x << ((32 - r) & 31));
	}
	double uni() { return (*this)() * (1.0 / 4294967296.0); }
	double uni(double a, double b) { return a + (b - a) * uni(); }
	double gauss(double sd);
};

enum class Shot { TOPSPIN, FLAT, SLICE, LOB, DROP };
enum class Stroke { IDLE, PREP, SWING, FOLLOW, TOSS };
enum class Phase { PRE_SERVE, TOSS, RALLY, DEAD, OVER };
const char *shot_name(Shot s);

/// Where and when a player intends to meet the ball.
struct Plan {
	bool valid = false, volley = false;
	double t = 0, wing = 1, slack = 0, cost = 0;
	Vec3 ball, stand;
};

/// One player's body: momentum, energy and stroke state. Human and AI obey exactly the same rules.
struct Player {
	static constexpr double LEAD = 0.10;       // seconds from releasing the swing to contact
	static constexpr double FRONT = 0.35;      // ideal contact distance in front of the body
	static constexpr double ARM = 0.78;        // ideal contact distance to the side
	static constexpr double REACH = 1.90;      // shoulder to ball, fully stretched
	static constexpr double PREP_SPEED = 0.62; // footwork slows once the racquet is back

	int id = 0;
	double side = 1;  // +1 near the camera (z > 0), -1 far
	double hand = 1;  // +1 right-handed, -1 left-handed
	std::string name = "Player", title;
	double speed = 6.5, accel = 10, power = 1, control = 1, stamina = 1, serve_power = 1, serve_control = 1;

	Vec3 pos, vel, wish;
	bool has_target = false;
	Vec3 target;
	double pace = 99;  // no hurry between points: the fastest they walk or jog to a target (m/s)

	Stroke stroke = Stroke::IDLE;
	Shot shot = Shot::TOPSPIN;
	double prep_time = 0, swing_t = 0, follow_t = 0;
	bool safe = false, overhead = false;
	Vec2 aim;          // x: -1..1 across the court (world x), y: -1 short .. 1 deep
	Plan plan;
	double ideal_t = -1, release_at = -1, wing = 1;
	double energy = 1, energy_cap = 1, distance = 0;

	double hand_x() const { return side * hand; }  // world x sign of the hitting hand
	double top_speed() const { return speed * (0.84 + 0.16 * energy); }
	void go_to(const Vec3 &p) { has_target = true; target = p; }
	void reset_stroke();
	void release();
	void move(double dt, double grip);
};

struct Stats {
	int aces = 0, df = 0, winners = 0, ue = 0, fe = 0, points = 0, breaks = 0;
	int first = 0, second = 0, first_won = 0, second_won = 0;
	double top_serve = 0;
};

enum class Ev { SETUP, TOSS, CATCH, HIT, WHIFF, BOUNCE, NET, CORD, FENCE, LET, FAULT, POINT, OVER };
enum class Show { NONE, MARK, REPLAY, CLOSEUP }; // what television does after a point
enum class How { WINNER, ACE, OUT, NET, DOUBLE_FAULT };
struct Event {
	Ev kind;
	int player = -1;             // actor, or point winner
	Vec3 pos;
	double speed = 0;            // impact speed (m/s)
	// HIT
	Shot shot = Shot::TOPSPIN;
	bool serve = false, safe = false, smash = false, volley = false;
	double kmh = 0, rpm = 0, err = 0, quality = 0, stretch = 0, vin = 0;
	// POINT / FAULT
	How how = How::WINNER;
	bool forced = false;
	double margin = 0;
	Score::Result result = Score::POINT;
	int rally = 0;
	int reason = 0;
	Show show = Show::NONE;
};

/// What a person is doing with the keys or pad during one tick. This is all that travels between two computers.
struct Keys {
	int8_t x = 0, y = 0;  // -100..100: right, towards the net
	uint8_t buttons = 0;  // one bit per shot
	bool operator==(const Keys &o) const { return x == o.x && y == o.y && buttons == o.buttons; }
};

/// The memory behind a person's controls.
struct Hand {
	Vec2 stick;    // x right+, y toward the net+
	int held = -1; // shot currently held down, -1 = none
	int press_kind = -1;
	double press_time = -9, replan = 0;
	bool release_req = false, skip = false;
	uint8_t buttons = 0;
};

class Sim;
class Controller {
public:
	Controller(Sim &s, Player &p) : sim(s), me(p) {}
	virtual ~Controller() = default;
	virtual void tick(double dt) = 0;
	virtual void on_hit(int by) { (void)by; }
	virtual bool human() const { return false; }

protected:
	Sim &sim;
	Player &me;
};

/// Everything that changes during a match. Copying it copies the match, which is how online play rewinds.
struct SimState {
	Rng rng;
	int surface_id = 0;
	Ball ball;
	bool ball_live = false, ball_in_hand = true;
	double time = 0, phase_t = 0, dead_time = 2.2;
	Player players[2];
	Hand hands[2];
	Score score;
	Phase phase = Phase::PRE_SERVE;
	Stats stats[2];

	int last_hitter = -1, bounces = 0, rally = 0;
	bool is_serve = false, second_serve = false, serve_from_deuce = true, net_touched = false, last_forced = false;
	bool online = false;       // two people on two computers: nothing outside the match may stop its clock
	int since_replay = 2;
	double first_margin = 9;   // how far inside the lines the current shot first landed

	std::vector<Vec3> path; // predicted flight of the current ball
	double path_t0 = 0;
	int path_b1 = -1, path_b2 = -1;
	Ball path_ball;         // the ball as it was when the path was worked out
	int path_seen = 0;

	/// The same match seen from the other end of the court, with the two players swapped.
	SimState flipped() const;
};
Event flipped(Event e);

/// The whole match as pure simulation, so it can run on screen or headless at thousands of times real speed.
class Sim : public SimState {
public:
	static constexpr double DT = 1.0 / 120.0, PATH_DT = 1.0 / 60.0;
	static constexpr double LIFT = 0.30; // seconds the tossing arm carries the ball up before letting go

	std::unique_ptr<Controller> controllers[2];
	std::vector<Event> events; // drained by whoever is watching

	Sim();
	SimState &state() { return *this; }
	const SimState &state() const { return *this; }
	const court::Surface &surface() const { return court::SURFACES[surface_id]; }
	void start(int format, int surface, int first_server);
	void step();
	void next_point();

	double serve_box_sign() const;
	bool ready_to_serve() const;
	bool start_toss(Shot kind);
	void start_prep(Player &p, Shot kind);
	bool can_hit(const Player &p) const;
	bool returning_serve() const { return is_serve && rally == 1; }
	Plan plan_contact(const Player &p, double vmax, bool volley_ok, double wz, double bias_z) const;
	Vec3 path_at(double t) const;

	double gauss(double sd) { return rng.gauss(sd); }
	double uni(double a, double b) { return rng.uni(a, b); }
	void predict();
	void trace_path(); // rebuilds the path from path_ball

private:

	Event &emit(Ev k, int player = -1, Vec3 pos = {});
	void setup_point();
	Vec3 start_spot(const Player &p) const;
	Vec3 toss_hand(const Player &p, double u) const;
	void tick_stroke(Player &p);
	void step_ball();
	void judge_bounce(const Vec3 &p);
	void ball_hit_fence();
	void fault(const Vec3 &p, double margin);
	void kill_point(double delay);
	void end_point(int who, How how, const Vec3 &p, double margin);
	void hit_serve(Player &p);
	void hit(Player &p);
	void launch(Player &p, const Launch &l, double el_deg, double az_deg, double vk);
	void notify(int hitter);
	Show plan_show(const Event &e);
	void update_ideal(Player &p);
};
