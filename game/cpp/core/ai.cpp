#include "ai.h"

AIController::AIController(Sim &s, Player &p) : Controller(s, p), opp(s.players[1 - p.id]) {
	home = Vec3(0, 0, p.side * (court::HALF_L + home_depth));
}

void AIController::tick(double dt) {
	me.wish = Vec3();
	switch (sim.phase) {
		case Phase::PRE_SERVE:
			approach = false;
			react_at = -1;
			if (sim.score.server == me.id) {
				serve();
			} else { // lean towards the serve it has come to expect
				double bs = sim.serve_box_sign();
				me.target.x = bs * 3.35 + habit_serve[bs > 0] * 0.55 * adapt;
				me.target.z = me.side * (court::HALF_L + home_depth * 0.6 + (sim.second_serve ? -0.3 : 0.9));
			}
			break;
		case Phase::TOSS: break;
		case Phase::RALLY: rally(dt); break;
		default:
			if (me.stroke == Stroke::PREP) me.reset_stroke();
			if (sim.phase_t < 0.9 || sim.score.winner >= 0) me.go_to(me.pos + me.vel * 0.3);
			serve_at = -1;
	}
}

void AIController::serve() {
	if (!sim.ready_to_serve()) {
		serve_at = -1;
		return;
	}
	if (serve_at < 0) serve_at = sim.time + sim.uni(0.5, 1.1);
	if (sim.time < serve_at) return;
	serve_at = -1;
	Shot kind = Shot::TOPSPIN;
	double r = sim.uni(0, 1);
	if (!sim.second_serve) kind = r < 0.55 + 0.2 * aggression ? Shot::FLAT : (r < 0.88 ? Shot::SLICE : Shot::TOPSPIN);
	else if (r < 0.12 * aggression) kind = Shot::SLICE;
	if (!sim.start_toss(kind)) return;
	double wide = sim.serve_box_sign(), pick = sim.uni(0, 1);
	double x = pick < 0.44 ? -0.80 * wide : (pick < 0.86 ? 0.80 * wide : 0); // down the T, wide, body
	me.aim = { x * (sim.second_serve ? 0.55 : 1), 0 };
	me.release_at = me.ideal_t - Player::LEAD + sim.gauss(timing_sd * 0.8);
	approach = !sim.second_serve && sim.uni(0, 1) < net_rush * 0.9;
}

void AIController::on_hit(int by) {
	leave = false;
	me.plan = Plan();
	if (by == me.id) {
		set_home();
		return;
	}
	// everyone is on their toes for a serve
	react_at = sim.time + (sim.returning_serve() ? std::min(reaction, 0.19) : reaction) * sim.uni(0.85, 1.25);
	noise.x = sim.gauss(read_err);
	noise.z = sim.gauss(read_err * 0.8);
	judge_noise = sim.gauss(judge);
	replan = 0;
	learn();
}

void AIController::learn() {
	if (sim.path_b1 < 0) return;
	double x = clampd(sim.path[sim.path_b1].x / court::HALF_W, -1, 1);
	if (sim.returning_serve()) {
		double bs = sim.serve_box_sign();
		double &h = habit_serve[bs > 0];
		h = lerpd(h, clampd((x * bs - 0.5) * 2, -1, 1) * bs, 0.25);
	} else {
		double &h = opp.pos.x > 0 ? habit_right : habit_left;
		h = lerpd(h, x, 0.16);
	}
	reads++;
}

void AIController::set_home() {
	// stand on the bisector of the opponent's possible replies
	Vec3 land = sim.path_b1 >= 0 ? sim.path[sim.path_b1] : Vec3(0, 0, -me.side * 9);
	double ox = land.x + (land.x - me.pos.x) * 0.25;
	if (approach) home = Vec3(clampd(ox * 0.38, -1.6, 1.6), 0, me.side * 3.1);
	else home = Vec3(clampd(-ox * 0.17, -1, 1), 0, me.side * (court::HALF_L + home_depth));
}

void AIController::rally(double dt) {
	if (sim.last_hitter == me.id || sim.bounces >= 2) {
		if (me.stroke == Stroke::PREP) me.reset_stroke();
		// shade towards where this opponent usually goes
		me.go_to(home + Vec3(habit() * adapt * clampd(reads / 12.0, 0, 1) * 0.95, 0, 0));
		return;
	}
	if (sim.time < react_at) return; // still reading the shot
	replan -= dt;
	if (me.stroke != Stroke::SWING && replan <= 0 && (!me.plan.valid || sim.time < me.plan.t - 0.12)) {
		replan = 0.12;
		make_plan();
	}
	if (leave || !me.plan.valid) {
		me.go_to(leave ? me.pos : home);
		if (me.stroke == Stroke::PREP) me.reset_stroke();
		return;
	}
	double left = me.plan.t - sim.time;
	me.go_to(me.plan.stand + noise * clampd((left - 0.45) / 0.8, 0, 1));
	if (me.stroke == Stroke::IDLE) {
		double d = (me.pos - me.plan.stand).len();
		if (left < 0.75 && (d < left * me.top_speed() * Player::PREP_SPEED || left < 0.24)) choose();
	} else if (me.stroke == Stroke::PREP && me.ideal_t > 0) {
		me.release_at = me.ideal_t - Player::LEAD + t_err;
	}
}

void AIController::make_plan() {
	leave = false;
	if (sim.bounces == 0 && sim.path_b1 >= 0 && !sim.returning_serve() &&
			court::singles_margin(sim.path[sim.path_b1]) + judge_noise < -0.12) {
		leave = true; // that one is going out
		return;
	}
	bool near_net = me.pos.z * me.side < 7 || approach;
	me.plan = sim.plan_contact(me, me.top_speed() * 0.93, near_net || aggression > 0.75, 0.05 + 0.06 * aggression,
			court::HALF_L + home_depth - 1.6 * aggression);
}

void AIController::choose() {
	auto chance = [&](double p) { return sim.uni(0, 1) < p; };
	const Plan pl = me.plan;
	double depth = pl.stand.z * me.side, by = pl.ball.y;
	double late = clampd(-pl.slack / 0.25, 0, 1);
	double wide = clampd((std::fabs(pl.stand.x) - 3.0) / 2.5, 0, 1);
	double trouble = clampd(late + wide * 0.6 + clampd((depth - 14.5) / 2.5, 0, 0.5), 0, 1);
	double opp_x = opp.pos.x + opp.vel.x * 0.35, opp_z = std::fabs(opp.pos.z + opp.vel.z * 0.25);
	bool opp_net = opp_z < 6, bh = pl.wing < 0;
	double cross = std::fabs(pl.stand.x) > 0.4 ? -sgn(pl.stand.x) : (chance(0.5) ? 1 : -1);
	double open = std::fabs(opp_x) > 0.7 ? -sgn(opp_x) : cross;
	double lm = line_margin * sim.uni(0.82, 1.06);
	Shot kind = Shot::TOPSPIN;
	double x = 0, y = 0.4;

	if (pl.volley) {
		x = open * lm * 0.85;
		if (by > 2.05) {
			kind = Shot::FLAT;
			y = -0.2;
		} else {
			kind = by < 1.0 ? Shot::SLICE : Shot::FLAT;
			y = 0.3;
			if (opp_z > 12.5 && chance(drop_love * 2)) kind = Shot::DROP;
		}
	} else if (sim.returning_serve()) {
		if (late > 0.4 || chance(slice_love * (bh ? 1.6 : 0.6))) kind = Shot::SLICE;
		x = cross * sim.uni(0, 0.7);
		y = 0.5;
	} else if (opp_net) {
		if (chance(0.24 + (opp_z < 3.2 ? 0.25 : 0) + 0.2 * trouble)) {
			kind = Shot::LOB;
			x = -sgn(opp_x) * 0.4;
			y = 0;
		} else {
			x = open * lm * 1.05;
			y = chance(0.6) ? -0.35 : 0.3;
			if (chance(0.25)) kind = Shot::FLAT;
		}
	} else if (trouble > 0.55) {
		double r = sim.uni(0, 1);
		kind = r < 0.25 ? Shot::LOB : (r < 0.72 ? Shot::SLICE : Shot::TOPSPIN);
		x = cross * 0.45;
		y = 0.3;
	} else {
		double attack = aggression * 0.55 + clampd((11.2 - depth) / 3, 0, 0.5) + clampd((std::fabs(opp_x) - 1.6) / 3, 0, 0.4) + (by > 1.15 ? 0.12 : 0);
		if (depth < 11.8 && opp_z > 12.6 && by > 0.55 && chance(drop_love * (1 + 2 * clampd((opp_z - 13) / 2, 0, 1)))) {
			kind = Shot::DROP;
			x = open * 0.6;
		} else if (chance(attack)) {
			if (by > 0.85 && chance(0.35 + 0.4 * aggression)) kind = Shot::FLAT;
			x = (chance(0.8) ? open : -open) * lm; // sometimes behind a player who is already running
			y = sim.uni(-0.3, 0.7);
			if (depth < 9.8 && chance(0.25 + net_rush * 1.5)) approach = true;
		} else {
			x = cross * sim.uni(0.35, 0.75) * (chance(0.75) ? 1 : -1) * std::min(1.0, line_margin + 0.15);
			y = sim.uni(0, 0.8);
			if (bh && chance(slice_love * 1.5)) kind = Shot::SLICE;
			else if (!chance(topspin_love + 0.2)) kind = Shot::FLAT;
		}
	}
	if (depth < 11.5 && chance(net_rush * 0.12)) approach = true;
	if (opp_net && depth > 8.5) approach = false;
	sim.start_prep(me, kind);
	me.aim = { clampd(x, -1, 1), clampd(y, -1, 1) };
	t_err = sim.gauss(timing_sd * (1 + 0.7 * late) / (pl.volley ? volley_skill : 1));
	me.release_at = me.ideal_t - Player::LEAD + t_err;
}

// ------------------------------------------------------------------ opponents (fictional)

const Opponent OPPONENTS[OPPONENT_COUNT] = {
	{ "Theo Marrow", "The Grinder", "Runs everything down and waits for you to miss. No big weapon: be patient, then come forward.", 2, 1,
			6.50, 0.88, 0.97, 1.30, 0.80, 0.98, 0.32, 0.05, 0.20, 0.04, 1.7, 0.72, 0.80, 1.00,
			{ .95f, .55f, .15f }, { .12f, .13f, .18f }, { .25f, .15f, .08f }, { .87f, .66f, .52f } },
	{ "Ilya Veresk", "The Lefty", "Heavy left-handed topspin that climbs onto your backhand, plus a cruel drop shot. Hates low slices.", 3, -1,
			6.55, 0.98, 1.03, 1.10, 0.90, 1.02, 0.45, 0.10, 0.12, 0.14, 1.5, 0.78, 0.90, 1.05,
			{ .75f, .16f, .22f }, { .95f, .95f, .95f }, { .08f, .07f, .07f }, { .78f, .56f, .42f } },
	{ "Sten Hallgrim", "Serve and Volley", "Huge serve, always looking for the net. Pass low at the feet, or lob when they crowd it.", 3, 1,
			6.35, 1.00, 0.99, 0.95, 1.08, 1.05, 0.60, 0.62, 0.35, 0.08, 0.8, 0.78, 0.55, 1.35,
			{ .93f, .94f, .96f }, { .10f, .25f, .45f }, { .85f, .70f, .42f }, { .93f, .76f, .66f } },
	{ "Bruno Castell", "World No. 1", "Takes the ball early and flattens it into corners, but tires in long rallies. Make every point hurt.", 5, 1,
			6.80, 1.10, 1.20, 0.85, 1.06, 1.14, 0.70, 0.14, 0.10, 0.09, 0.7, 0.86, 0.60, 1.10,
			{ .10f, .12f, .16f }, { .10f, .12f, .16f }, { .12f, .08f, .05f }, { .62f, .42f, .30f } },
};
const char *LEVEL_NAMES[LEVEL_COUNT] = { "Amateur", "Pro", "Legend" };
struct Level { double reaction, timing_sd, read_err, judge, adapt, speed, power, control, margin; };
static const Level LEVELS[LEVEL_COUNT] = {
	{ 0.29, 0.050, 0.75, 0.45, 0.35, 0.91, 0.87, 0.84, 0.86 },
	{ 0.21, 0.034, 0.40, 0.24, 1.00, 0.985, 0.97, 0.97, 1.00 },
	{ 0.15, 0.024, 0.22, 0.13, 1.50, 1.03, 1.03, 1.12, 1.05 },
};

AIController *add_ai(Sim &sim, int slot, int opponent, int level) {
	const Opponent &o = OPPONENTS[opponent];
	const Level &l = LEVELS[level];
	Player &p = sim.players[slot];
	p.name = o.name;
	p.title = o.title;
	p.hand = o.hand;
	p.speed = o.speed * l.speed;
	p.power = o.power * l.power;
	p.control = o.control * l.control;
	p.stamina = o.stamina;
	p.serve_power = o.serve_power * lerpd(1, l.power, 0.7);
	p.serve_control = o.serve_control * l.control;
	auto *ai = new AIController(sim, p);
	ai->reaction = l.reaction;
	ai->timing_sd = l.timing_sd;
	ai->read_err = l.read_err;
	ai->judge = l.judge;
	ai->adapt = l.adapt;
	ai->volley_skill = o.volley_skill;
	ai->aggression = o.aggression;
	ai->net_rush = o.net_rush;
	ai->slice_love = o.slice_love;
	ai->drop_love = o.drop_love;
	ai->topspin_love = o.topspin_love;
	ai->home_depth = o.home_depth;
	ai->line_margin = std::min(0.95, o.line_margin * l.margin);
	sim.controllers[slot].reset(ai);
	return ai;
}
