#pragma once
#include "sim.h"

/// Turns raw input (keyboard, gamepad or a test bot) into strokes.
class HumanController : public Controller {
public:
	HumanController(Sim &s, Player &p) : Controller(s, p) {}

	/// What the person is doing right now. Presses and releases are worked out from the change since last time.
	void feed(const Keys &in);
	void press(int kind);
	void release(int kind);
	int held() const { return hand().held; }
	bool incoming() const;
	bool human() const override { return true; }
	void tick(double dt) override;

protected:
	Hand &hand() { return sim.hands[me.id]; }
	const Hand &hand() const { return sim.hands[me.id]; }

private:
	void pre_serve(const Vec3 &world, double dt);
	void rally(double dt);
	void begin(int kind);
	void safe_swing();
	void make_plan();
};

/// The player character's abilities: a solid all-rounder without the monster serve.
void set_human_attributes(Player &p);
