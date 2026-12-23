#pragma once
#include "sim.h"

/// Plays by the same physics, footwork and timing rules as the human: it wins by reading the game, not by cheating.
class AIController : public Controller {
public:
	AIController(Sim &s, Player &p);

	// skill
	double reaction = 0.20;  // s before it reads a shot
	double timing_sd = 0.03; // s
	double read_err = 0.35;  // m of early misjudgement
	double judge = 0.22;     // m of doubt on balls near the lines
	double volley_skill = 1;
	// style, 0..1
	double aggression = 0.5, net_rush = 0.15, slice_love = 0.15, drop_love = 0.06, topspin_love = 0.7;
	double home_depth = 1.3;   // metres behind the baseline
	double line_margin = 0.80; // how close to the lines it dares to aim
	double adapt = 1;          // how strongly it learns the opponent's habits

	void tick(double dt) override;
	void on_hit(int by) override;
	/// The pattern it has learned for the opponent's current half of the court (-1..1, world x).
	double habit() const { return opp.pos.x > 0 ? habit_right : habit_left; }
	int reads = 0;

private:
	Player &opp;
	double react_at = -1, judge_noise = 0, replan = 0, serve_at = -1, t_err = 0;
	double habit_right = 0, habit_left = 0, habit_serve[2] = { 0, 0 };
	Vec3 noise, home;
	bool leave = false, approach = false;

	void serve();
	void learn();
	void set_home();
	void rally(double dt);
	void make_plan();
	void choose();
};

struct Rgb { float r, g, b; };
struct Opponent {
	const char *name, *title, *blurb;
	int stars, hand;
	double speed, power, control, stamina, serve_power, serve_control;
	double aggression, net_rush, slice_love, drop_love, home_depth, line_margin, topspin_love, volley_skill;
	Rgb shirt, shorts, hair, skin;
};
constexpr int OPPONENT_COUNT = 4, LEVEL_COUNT = 3;
extern const Opponent OPPONENTS[OPPONENT_COUNT];
extern const char *LEVEL_NAMES[LEVEL_COUNT];
AIController *add_ai(Sim &sim, int slot, int opponent, int level);
