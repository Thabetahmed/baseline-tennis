#include "game.h"
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/scene_tree.hpp>

/// Plays through the interface with real key events: menu, serve, movement, return, pause, quit.
/// Run with: play.sh --headless -- --selftest
static void key(Key k, bool down) {
	Ref<InputEventKey> e;
	e.instantiate();
	e->set_physical_keycode(k);
	e->set_keycode(k);
	e->set_pressed(down);
	Input::get_singleton()->parse_input_event(e);
}
static void tap(Key k) {
	key(k, true);
	key(k, false);
}

void TennisGame::run_selftest(double dt) {
	test_t += dt;
	auto pass = [&](bool ok, const String &what) {
		UtilityFunctions::print(ok ? "  ok    " : "  FAIL  ", what);
		test_fail += !ok;
		test_step++;
		test_t = 0;
	};
	const Player &me = sim->players[0];
	bool stuck = test_t > 25;
	switch (test_step) {
		case 0:
			if (test_t < .5) break;
			tap(KEY_UP); // from PLAY up to the assists row
			test_step++;
			test_t = 0;
			break;
		case 1:
			if (test_t < .2) break;
			pass(hud->cursor == 5, "arrow keys move the menu cursor");
			tap(KEY_DOWN);
			break;
		case 2:
			if (test_t < .2) break;
			tap(KEY_ENTER);
			test_step++;
			test_t = 0;
			break;
		case 3:
			if (test_t < .2) break;
			pass(hud->screen == Screen::PLAY && human && !demo, "Enter starts the match");
			break;
		case 4:
			if (sim->ready_to_serve()) {
				key(KEY_J, true);
				pass(true, "ready to serve, holding J");
			} else if (stuck) pass(false, "never ready to serve");
			break;
		case 5:
			if (me.stroke == Stroke::TOSS && sim->time >= me.ideal_t - Player::LEAD - .008) {
				key(KEY_J, false);
				test_step++;
				test_t = 0;
			} else if (stuck) pass(false, "J did not toss the ball");
			break;
		case 6:
			if (sim->phase == Phase::RALLY || sim->phase == Phase::DEAD || stuck)
				pass(!stuck && std::fabs(hud->timing_ms) < 40, "releasing J hits the serve: " + hud->timing + " (" + String::num(hud->timing_ms, 0) + " ms), " + String::num(hud->serve_kmh, 0) + " km/h");
			break;
		case 7: // wait for a ball to come back, then run for it with the movement keys
			if (human->incoming()) {
				test_x = me.pos.x;
				key(KEY_D, true);
				pass(true, "a return is coming, holding D");
			} else if (sim->phase == Phase::PRE_SERVE && sim->score.server == 0 && sim->ready_to_serve() && human->held() < 0) {
				test_step = 4; // fault, ace or winner: serve again
				test_t = 0;
			} else if (test_t > 60) pass(false, "no return ever came");
			break;
		case 8:
			if (test_t > .3 || !human->incoming()) {
				key(KEY_D, false);
				pass(me.pos.x > test_x + .15 || !human->incoming(), "D runs right: moved " + String::num(me.pos.x - test_x, 2) + " m");
				key(KEY_K, true);
			}
			break;
		case 9:
			if (test_t > .12) {
				bool prep = me.stroke == Stroke::PREP || !human->incoming();
				key(KEY_K, false);
				pass(prep, "holding K prepares a slice");
			}
			break;
		case 10:
			if (test_t < .3) break;
			tap(KEY_ESCAPE);
			test_step++;
			test_t = 0;
			break;
		case 11: {
			if (test_t < .3) break;
			double before = sim->time;
			pass(hud->screen == Screen::PAUSE, "Esc pauses");
			test_x = before;
			tap(KEY_UP); // wraps to QUIT TO MENU
			break;
		}
		case 12:
			if (test_t < .3) break;
			pass(sim->time == test_x, "the match stands still while paused");
			tap(KEY_ENTER);
			break;
		case 13:
			if (test_t < .3) break;
			pass(hud->screen == Screen::MENU && demo, "quit to menu");
			UtilityFunctions::print(test_fail ? "SELFTEST: FAILED" : "SELFTEST: ALL PASS");
			get_tree()->quit(test_fail);
			break;
	}
}
