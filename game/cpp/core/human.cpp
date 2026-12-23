#include "human.h"

void HumanController::feed(const Keys &in) {
	Hand &h = hand();
	h.stick = { in.x * .01, in.y * .01 };
	for (int i = 0; i < 5; i++) {
		bool now = in.buttons >> i & 1, before = h.buttons >> i & 1;
		if (now && !before) press(i);
		if (!now && before) release(i);
	}
	h.buttons = in.buttons;
}

void HumanController::press(int kind) {
	Hand &h = hand();
	if (sim.phase == Phase::DEAD && sim.phase_t > .8) h.skip = true;
	if (h.held >= 0) return;
	h.held = h.press_kind = kind;
	h.press_time = sim.time;
}

void HumanController::release(int kind) {
	Hand &h = hand();
	if (h.held != kind) return;
	h.held = -1;
	h.release_req = true;
}

bool HumanController::incoming() const {
	return sim.phase == Phase::RALLY && sim.last_hitter != me.id && sim.ball_live && sim.bounces < 2;
}

void HumanController::tick(double dt) {
	Hand &h = hand();
	Vec3 world(h.stick.x * me.side, 0, -h.stick.y * me.side);
	me.wish = world;
	switch (sim.phase) {
		case Phase::PRE_SERVE: pre_serve(world, dt); break;
		case Phase::TOSS:
			if (sim.score.server != me.id) break;
			me.aim.x = clampd(me.aim.x + h.stick.x * me.side * 3.0 * dt, -1, 1);
			if (h.release_req || (me.stroke == Stroke::TOSS && sim.time > me.ideal_t - Player::LEAD + 0.17)) me.release();
			break;
		case Phase::RALLY: rally(dt); break;
		default:
			me.wish *= 0.6;
			if (me.stroke == Stroke::PREP) me.reset_stroke();
	}
	h.release_req = false;
}

void HumanController::pre_serve(const Vec3 &world, double dt) {
	Hand &h = hand();
	if (sim.score.server == me.id) {
		if (!sim.ready_to_serve()) return;
		double s = me.side * (sim.serve_from_deuce ? 1 : -1); // choose where to stand along the baseline
		me.target.x = clampd((me.target.x + world.x * 2.2 * dt) * s, 0.15, 3.9) * s;
		if (h.press_kind >= 0 && h.held >= 0 && sim.time - h.press_time < 0.25) {
			int kind = h.press_kind;
			h.press_kind = -1;
			me.aim = Vec2();
			sim.start_toss(kind <= 2 ? (Shot)kind : Shot::TOPSPIN);
		}
	} else if (sim.phase_t > 0.8 && world.len() > 0.2) {
		me.has_target = false; // the receiver may stand where they like
	}
}

void HumanController::rally(double dt) {
	Hand &h = hand();
	me.has_target = false;
	if (!incoming()) {
		if (me.stroke == Stroke::PREP) me.reset_stroke();
		return;
	}
	if (me.stroke == Stroke::IDLE && h.press_kind >= 0) {
		if (h.held >= 0 && sim.time - h.press_time < 0.30) {
			begin(h.press_kind);
			h.press_kind = -1;
		} else if (h.release_req) { // very quick tap
			begin(h.press_kind);
			h.press_kind = -1;
			safe_swing();
		}
	} else if (me.stroke == Stroke::PREP) {
		me.aim.x = clampd(me.aim.x + h.stick.x * me.side * 2.7 * dt, -1, 1);
		me.aim.y = clampd(me.aim.y + h.stick.y * 2.7 * dt, -1, 1);
		h.replan -= dt;
		if (h.replan <= 0 && sim.time < me.ideal_t - 0.12) {
			h.replan = 0.1;
			make_plan();
		}
		if (me.plan.valid) me.go_to(me.plan.stand);
		if (h.release_req && me.release_at < 0) {
			// let go long before the ball arrives: a controlled block with no weight behind it
			if (me.ideal_t - Player::LEAD - sim.time > 0.20) safe_swing();
			else me.release();
		} else if (me.release_at < 0 && sim.time > me.ideal_t - Player::LEAD + 0.13) {
			me.release(); // h.held too long: swings late
		} else if (me.safe) {
			me.release_at = me.ideal_t - Player::LEAD + 0.02;
		}
	}
}

void HumanController::begin(int kind) {
	Hand &h = hand();
	me.aim = Vec2();
	h.replan = 0.1;
	me.shot = (Shot)kind;
	make_plan();
	sim.start_prep(me, (Shot)kind);
}

void HumanController::safe_swing() {
	me.safe = true;
	me.release_at = std::max(me.ideal_t - Player::LEAD + 0.02, sim.time);
}

void HumanController::make_plan() {
	// respect where the player chose to stand: footwork only takes care of the last couple of metres
	double z = me.pos.z * me.side;
	Plan p = sim.plan_contact(me, me.top_speed() * Player::PREP_SPEED, z < 9.0, 0.55, z);
	if (p.valid) me.plan = p;
}

void set_human_attributes(Player &p) {
	p.name = "You";
	p.speed = 6.55;
	p.serve_power = 0.90;
	p.serve_control = 0.95;
}
