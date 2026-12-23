#pragma once
#include "ai.h"
#include "sim.h"
#include "util.h"
#include <godot_cpp/classes/control.hpp>
#include <godot_cpp/classes/font.hpp>

enum class Screen { MENU, HELP, PLAY, PAUSE, RESULT, ONLINE, LOBBY, JOIN };

struct Settings {
	int opponent = 0, level = 1, surface = 0, time = 0, format = 1, assist = 0;
	String name = "Player"; // online
	int look = 0;
};

/// Everything 2D: broadcast scoreboard, timing feedback, menus. Drawn directly, no widgets.
class Hud : public Control {
	GDCLASS(Hud, Control)

public:
	struct Zone { Rect2 rect; int action; };

	Screen screen = Screen::MENU;
	Settings set;
	int cursor = 0;
	const Sim *sim = nullptr;
	const AIController *ai = nullptr;
	bool gamepad = false;

	// live feedback, filled in by the game
	float call_t = 0, timing_t = 0, serve_t = 0, hint_t = 0, sub_t = 0, fade = 1;
	String call, call_sub, timing, hint;
	Color call_col, timing_col;
	double serve_kmh = 0, timing_ms = 0;
	Vector2 player_px, contact_px;
	bool show_ring = false, clean = false, show_keys = true;
	bool film = false; // no "press a button" on screen
	String mode; // REPLAY while one is running
	float ring = 0; // seconds until the perfect release
	std::vector<Zone> zones;
	float clock = 0;

	// playing a friend
	struct {
		bool on = false;      // a match with a friend is running
		String code, status, error, lan, typed;
		bool copied = false;
		String waiting;       // what we are waiting for, shown over the match
		int ping = 0;
		bool asked = false, gone = false; // rematch: we asked, they left
	} online;

	void setup();
	void tick(float dt);
	void _draw() override;
	void show_call(const String &t, const String &sub, Color c, float secs = 1.8f);
	static String key_name(int physical);

protected:
	static void _bind_methods() {}

private:
	Ref<Font> bold, semi;
	Vector2 sz;

	float text(Vector2 p, const String &s, int size, Color c, int align = 0, bool heavy = true);
	void slab(Rect2 r, Color c, float slant = 0);
	void draw_score();
	void draw_play();
	void draw_menu();
	void draw_help();
	void draw_pause();
	void draw_result();
	void draw_online();
	void draw_lobby();
	void draw_join();
	void shade(float strength);
	void row(int i, float y, const String &label, const String &value, bool arrows = true);
	void button(Rect2 r, const String &s, int action, bool on);
	void key_cap(Vector2 p, const String &k, const String &label, Color c);
};
