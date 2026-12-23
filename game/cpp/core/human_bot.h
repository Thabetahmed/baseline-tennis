#pragma once
#include "human.h"

/// A stand-in for a person at the keyboard: slow reactions, 8-way movement, imperfect button timing.
/// It only watches the match and presses keys, so it can also sit at either end of an online game.
class BotBrain {
public:
	double react = 0.30, sd = 0.045;
	bool taps = false; // beginner who only taps
	Rng rng;

	Keys think(const Sim &sim, int id) {
		const Player &me = sim.players[id], &opp = sim.players[1 - id];
		const Hand &h = sim.hands[id];
		Vec2 stick;
		if (sim.rally != seen_rally || sim.last_hitter != seen_hitter) { // somebody hit the ball
			seen_rally = sim.rally, seen_hitter = sim.last_hitter;
			if (seen_hitter >= 0 && seen_hitter != id) go = sim.time + react * rng.uni(0.85, 1.3);
			want = -1;
		}
		bool incoming = sim.phase == Phase::RALLY && sim.last_hitter != id && sim.ball_live && sim.bounces < 2;
		auto dir8 = [&](const Vec3 &d) { stick = { std::fabs(d.x) > 0.35 ? sgn(d.x) * me.side : 0, std::fabs(d.z) > 0.35 ? -sgn(d.z) * me.side : 0 }; };
		auto steer = [&](double have, double goal) { return std::fabs(goal - have) > 0.05 ? sgn(goal - have) : 0.0; };
		if (sim.phase == Phase::PRE_SERVE) {
			key = -1;
			if (sim.score.server == id && sim.ready_to_serve()) {
				if (serve_go < 0) serve_go = sim.time + 0.4;
				else if (sim.time > serve_go) {
					serve_go = want = -1;
					key = sim.second_serve ? 0 : 1;
					double r = rng.uni();
					ax = (r < 0.4 ? -0.85 : (r < 0.8 ? 0.85 : 0.2)) * (sim.second_serve ? 0.4 : 1);
				}
			}
		} else if (sim.phase == Phase::TOSS && sim.score.server == id && me.stroke == Stroke::TOSS) {
			if (want < 0) want = me.ideal_t - Player::LEAD + rng.gauss(sd * 0.8);
			stick.x = steer(me.aim.x, ax) * me.side;
			if (sim.time >= want) key = -1;
		} else if (sim.phase == Phase::RALLY) {
			if (!incoming) {
				key = -1;
				dir8(Vec3(-me.pos.x * 0.1, 0, me.side * 12.9) - me.pos);
			} else if (sim.time > go) {
				if (me.stroke == Stroke::IDLE && h.held < 0 && key < 0) {
					Plan pl = sim.plan_contact(me, me.top_speed(), me.pos.z * me.side < 8, 0.1, 12.6);
					if (pl.valid) {
						Vec3 d = pl.stand - me.pos;
						double left = pl.t - sim.time;
						if (d.len() < 1.0 || left < 0.35 || d.len() < left * 2.6) {
							double r = rng.uni();
							ax = -sgn(opp.pos.x) * rng.uni(0.4, 0.95);
							ay = rng.uni(0, 0.7);
							key = r < 0.7 ? 0 : (r < 0.85 ? 1 : 2);
						} else dir8(d);
					}
				} else if (me.stroke == Stroke::PREP && key >= 0) {
					stick = { steer(me.aim.x, ax) * me.side, steer(me.aim.y, ay) };
					if (want < 0) want = 1 + rng.gauss(sd);
					if (taps ? me.prep_time > 0.05 : (me.ideal_t > 0 && sim.time >= me.ideal_t - Player::LEAD + want - 1)) key = -1;
				} else if (me.stroke == Stroke::FOLLOW) key = -1;
			}
		} else key = -1;
		Keys in;
		in.x = (int8_t)std::lround(stick.x * 100);
		in.y = (int8_t)std::lround(stick.y * 100);
		in.buttons = key >= 0 ? (uint8_t)(1 << key) : 0;
		return in;
	}

private:
	int key = -1, seen_rally = 0, seen_hitter = -1;
	double go = -1, want = -1, ax = 0, ay = 0, serve_go = -1;
};

class HumanBot : public HumanController {
public:
	BotBrain brain;
	HumanBot(Sim &s, Player &p) : HumanController(s, p) { brain.rng.seed(s.rng()); }
	void tick(double dt) override {
		feed(brain.think(sim, me.id));
		HumanController::tick(dt);
	}
};
