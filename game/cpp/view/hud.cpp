#include "hud.h"
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/os.hpp>
#include <map>

static const char *LOOK_NAMES[] = { "Blue and lime", "Orange", "Crimson", "White and navy", "Black and gold" };
static const Color INK(.96f, .97f, 1.f), DIM(.68f, .74f, .84f), PANEL(.025f, .045f, .09f, .86f), LIME(.82f, .98f, .22f), RED(1.f, .36f, .32f), AMBER(1.f, .76f, .25f), BLUE(.25f, .62f, 1.f);

void Hud::setup() {
	bold = ResourceLoader::get_singleton()->load("res://fonts/BarlowCondensed-ExtraBoldItalic.ttf");
	semi = ResourceLoader::get_singleton()->load("res://fonts/BarlowCondensed-SemiBold.ttf");
	set_anchors_preset(PRESET_FULL_RECT);
	set_mouse_filter(MOUSE_FILTER_IGNORE);
}

String Hud::key_name(int physical) {
	static std::map<int, String> names;
	auto it = names.find(physical);
	if (it != names.end()) return it->second;
	Key k = (Key)physical;
	DisplayServer *ds = DisplayServer::get_singleton();
	if (ds->get_name() != "headless") { // shows the right letter on AZERTY and others
		Key label = ds->keyboard_get_label_from_physical(k);
		if (label != KEY_NONE) k = label;
	}
	return names[physical] = OS::get_singleton()->get_keycode_string(k);
}

void Hud::tick(float dt) {
	clock += dt;
	for (float *t : { &call_t, &timing_t, &serve_t, &hint_t }) *t = std::max(0.f, *t - dt);
	fade = std::max(0.f, fade - dt * 2.5f);
	queue_redraw();
}

void Hud::show_call(const String &t, const String &sub, Color c, float s) {
	call = t;
	call_sub = sub;
	call_col = c;
	call_t = s;
}

float Hud::text(Vector2 p, const String &s, int size, Color c, int align, bool heavy) {
	const Ref<Font> &f = heavy ? bold : semi;
	float w = f->get_string_size(s, HORIZONTAL_ALIGNMENT_LEFT, -1, size).x;
	Vector2 at(p.x - (align == 1 ? w / 2 : (align == 2 ? w : 0)), p.y + size * .36f);
	draw_string(f, at, s, HORIZONTAL_ALIGNMENT_LEFT, -1, size, c);
	return w;
}

void Hud::slab(Rect2 r, Color c, float sl) {
	PackedVector2Array p;
	p.push_back(r.position + Vector2(sl, 0));
	p.push_back(r.position + Vector2(r.size.x + sl, 0));
	p.push_back(r.position + r.size);
	p.push_back(r.position + Vector2(0, r.size.y));
	draw_colored_polygon(p, c);
}

void Hud::_draw() {
	if (!sim || bold.is_null()) return;
	sz = get_viewport_rect().size;
	zones.clear();
	switch (screen) {
		case Screen::MENU: draw_menu(); break;
		case Screen::HELP: draw_help(); break;
		case Screen::PLAY: draw_play(); break;
		case Screen::PAUSE: draw_play(); draw_pause(); break;
		case Screen::RESULT: draw_result(); break;
		case Screen::ONLINE: draw_online(); break;
		case Screen::LOBBY: draw_lobby(); break;
		case Screen::JOIN: draw_join(); break;
	}
	if (fade > 0) draw_rect(Rect2(Vector2(), sz), Color(.02f, .03f, .06f, fade));
}

// ------------------------------------------------------------------ in play

void Hud::draw_score() {
	const Score &s = sim->score;
	const float x = 34, y = 30, h = 34, name_w = 196;
	int cols = (int)s.history.size() + (s.winner < 0 && s.format != Score::TIEBREAK ? 1 : 0);
	for (int i = 0; i < 2; i++) {
		float yy = y + i * (h + 2);
		slab(Rect2(x, yy, name_w, h), PANEL, 6);
		if (s.server == i && s.winner < 0) draw_circle(Vector2(x + 20, yy + h / 2), 5, LIME);
		text(Vector2(x + 36, yy + h / 2), String(sim->players[i].name.c_str()).to_upper(), 22, INK, 0, false);
		float cx = x + name_w + 4;
		for (int c = 0; c < cols; c++) {
			bool past = c < (int)s.history.size();
			int g = past ? s.history[c].games[i] : s.games[i];
			bool won = past && s.history[c].games[i] > s.history[c].games[1 - i];
			slab(Rect2(cx, yy, 32, h), past ? Color(.10f, .15f, .24f, .9f) : Color(.10f, .30f, .62f, .95f), 6);
			text(Vector2(cx + 19, yy + h / 2), String::num_int64(g), 24, past && !won ? DIM : INK, 1);
			cx += 34;
		}
		if (s.winner < 0) {
			slab(Rect2(cx, yy, 48, h), LIME, 6);
			text(Vector2(cx + 27, yy + h / 2), s.point_text(i).c_str(), 25, Color(.05f, .08f, .02f), 1);
		}
	}
	String sit = s.situation().c_str();
	if (!sit.is_empty() && s.winner < 0 && sim->phase != Phase::DEAD) {
		float w = 40 + bold->get_string_size(sit, HORIZONTAL_ALIGNMENT_LEFT, -1, 19).x;
		slab(Rect2(x - 6, y + 2 * h + 6, w, 26), sit == String("DEUCE") ? Color(.10f, .30f, .62f, .95f) : Color(.80f, .18f, .20f, .95f), 6);
		text(Vector2(x + 14, y + 2 * h + 19), sit, 19, INK);
	}
}

void Hud::key_cap(Vector2 p, const String &k, const String &label, Color c) {
	float w = std::max(28.f, semi->get_string_size(k, HORIZONTAL_ALIGNMENT_LEFT, -1, 18).x + 16);
	draw_rect(Rect2(p.x, p.y - 13, w, 26), Color(.93f, .95f, 1.f, .92f));
	draw_rect(Rect2(p.x, p.y + 11, w, 3), c);
	text(Vector2(p.x + w / 2, p.y - 1), k, 18, Color(.05f, .07f, .12f), 1, false);
	text(Vector2(p.x + w + 8, p.y), label, 18, INK, 0, false);
}

void Hud::draw_play() {
	draw_score();
	if (!mode.is_empty()) { // television replay
		float w = 40 + bold->get_string_size(mode, HORIZONTAL_ALIGNMENT_LEFT, -1, 34).x;
		slab(Rect2(sz.x - w - 60, 30, w, 48), Color(.80f, .10f, .13f, .95f), 8);
		text(Vector2(sz.x - w / 2 - 56, 54), mode, 34, INK, 1);
		if (!film) text(Vector2(sz.x - 52, sz.y - 30), "Press a shot button to skip", 17, DIM, 2, false);
		for (float y : { 0.f, sz.y - 6 }) draw_rect(Rect2(0, y, sz.x, 6), Color(0, 0, 0, .8f));
	}
	if (clean) {
		if (call_t > 0) {
			float w = bold->get_string_size(call, HORIZONTAL_ALIGNMENT_LEFT, -1, 46).x;
			slab(Rect2(sz.x / 2 - w / 2 - 36, sz.y - 128, w + 64, 62), PANEL, 12);
			text(Vector2(sz.x / 2, sz.y - 97), call, 46, call_col, 1);
		}
		return;
	}
	const Player &me = sim->players[0];
	// energy
	for (int i = 0; i < 2; i++) {
		const Player &p = sim->players[i];
		float x = i == 0 ? 34 : sz.x - 214, y = sz.y - 34, e = (float)p.energy;
		slab(Rect2(x - 14, y - 27, 208, 42), Color(.02f, .04f, .08f, .50f), 6);
		text(Vector2(x, y - 14), i == 0 && p.name == "You" ? String("YOUR ENERGY") : String(p.name.c_str()).to_upper() + String("  ENERGY"), 15, DIM, 0, false);
		draw_rect(Rect2(x, y, 180, 7), Color(0, 0, 0, .55f));
		draw_rect(Rect2(x, y, 180 * e, 7), e > .55f ? LIME : (e > .3f ? AMBER : RED));
		draw_rect(Rect2(x + 180 * (float)p.energy_cap, y, 180 * (1 - (float)p.energy_cap), 7), Color(1, 1, 1, .13f));
	}
	// shot in preparation
	if (me.stroke == Stroke::PREP || me.stroke == Stroke::TOSS) {
		String n = me.stroke == Stroke::TOSS ? (me.shot == Shot::FLAT ? "FLAT SERVE" : (me.shot == Shot::SLICE ? "SLICE SERVE" : "KICK SERVE")) : shot_name(me.shot);
		Vector2 at = player_px + Vector2(player_px.x > sz.x * .7f ? -150.f : 72.f, -58);
		text(at, n, 22, INK);
		float q = satf((float)me.prep_time / .55f);
		draw_rect(Rect2(at.x, at.y + 15, 84, 6), Color(0, 0, 0, .5f));
		draw_rect(Rect2(at.x, at.y + 15, 84 * q, 6), q >= 1 ? LIME : BLUE);
	}
	// timing ring: release when the outer ring meets the inner one
	if (show_ring && ring > -.16f && ring < .75f) {
		const float R = 15;
		float r = R + std::max(ring, 0.f) * 95;
		bool now = std::fabs(ring) < .033f;
		Color c = now ? LIME : Color(1, 1, 1, .85f);
		draw_arc(contact_px, R, 0, 6.2832f, 36, Color(1, 1, 1, .45f), 2, true);
		if (ring > -.05f) draw_arc(contact_px, r, 0, 6.2832f, 48, c, now ? 5 : 3, true);
	}
	if (timing_t > 0) {
		float a = std::min(1.f, timing_t * 2.5f), up = (1 - timing_t) * 14;
		Color c = timing_col;
		c.a = a;
		text(player_px + Vector2(0, -196 - up), timing, 30, c, 1);
		if (std::fabs(timing_ms) >= 1) {
			Color d = INK;
			d.a = a * .8f;
			text(player_px + Vector2(0, -170 - up), String::num_int64((int64_t)std::fabs(timing_ms)) + (timing_ms < 0 ? " ms early" : " ms late"), 17, d, 1, false);
		}
	}
	if (serve_t > 0) {
		float a = std::min(1.f, serve_t * 2), x = sz.x - 214;
		slab(Rect2(x, 30, 180, 58), Color(PANEL.r, PANEL.g, PANEL.b, PANEL.a * a), 8);
		text(Vector2(x + 22, 46), "SERVE SPEED", 15, Color(DIM.r, DIM.g, DIM.b, a), 0, false);
		float w = text(Vector2(x + 20, 69), String::num_int64((int64_t)serve_kmh), 34, Color(LIME.r, LIME.g, LIME.b, a));
		text(Vector2(x + 28 + w, 72), "KM/H", 18, Color(1, 1, 1, a));
	}
	if (online.on) {
		if (online.ping > 0) text(Vector2(sz.x / 2, sz.y - 66), String::num_int64(online.ping) + " ms", 14, online.ping < 130 ? DIM : AMBER, 1, false);
		if (!online.waiting.is_empty()) {
			float w = semi->get_string_size(online.waiting, HORIZONTAL_ALIGNMENT_LEFT, -1, 24).x;
			slab(Rect2(sz.x / 2 - w / 2 - 30, sz.y * .44f - 24, w + 56, 48), PANEL, 8);
			text(Vector2(sz.x / 2, sz.y * .44f), online.waiting, 24, AMBER, 1, false);
		}
	}
	if (call_t > 0) {
		float in = smooth01((1.f - satf(call_t - .2f)) * 0 + std::min(1.f, call_t * 4));
		float size = 74, w = bold->get_string_size(call, HORIZONTAL_ALIGNMENT_LEFT, -1, (int)size).x;
		Color bg = PANEL, c = call_col, s = INK;
		bg.a *= in, c.a = in, s.a = in;
		float y = sz.y * .27f;
		slab(Rect2(sz.x / 2 - w / 2 - 50, y - 44, w + 88, call_sub.is_empty() ? 88 : 122), bg, 16);
		text(Vector2(sz.x / 2, y), call, (int)size, c, 1);
		if (!call_sub.is_empty()) text(Vector2(sz.x / 2, y + 54), call_sub, 23, s, 1, false);
	}
	if (hint_t > 0 && !hint.is_empty()) {
		float a = std::min(1.f, hint_t * 2), w = semi->get_string_size(hint, HORIZONTAL_ALIGNMENT_LEFT, -1, 20).x;
		slab(Rect2(sz.x / 2 - w / 2 - 24, 32, w + 44, 36), Color(PANEL.r, PANEL.g, PANEL.b, PANEL.a * a), 6);
		text(Vector2(sz.x / 2, 50), hint, 20, Color(1, 1, 1, a), 1, false);
	}
	if (set.assist < 2 && show_keys) { // control reminder, only while you learn
		String keys[5] = { key_name(KEY_J), key_name(KEY_L), key_name(KEY_K), key_name(KEY_I), key_name(KEY_U) };
		if (gamepad) keys[0] = "A", keys[1] = "B", keys[2] = "X", keys[3] = "Y", keys[4] = "RB";
		const char *lab[] = { "Topspin", "Flat", "Slice", "Lob", "Drop" };
		const Color col[] = { LIME, RED, BLUE, AMBER, Color(.85f, .5f, 1) };
		float x = sz.x / 2 - 262;
		slab(Rect2(x - 26, sz.y - 53, 562, 46), Color(.02f, .04f, .08f, .62f), 8);
		for (int i = 0; i < 5; i++) key_cap(Vector2(x + i * 108, sz.y - 30), keys[i], lab[i], col[i]);
	}
}

// ------------------------------------------------------------------ menus

void Hud::button(Rect2 r, const String &s, int action, bool on) {
	slab(r, on ? LIME : Color(.10f, .15f, .25f, .88f), 10);
	text(r.position + Vector2(r.size.x / 2 + 5, r.size.y / 2), s, 28, on ? Color(.05f, .08f, .02f) : INK, 1);
	zones.push_back({ r, action });
}

/// A shade behind the options that fades out completely before it reaches the player.
void Hud::shade(float strength) {
	const Vector2 X[] = { Vector2(0, .95f), Vector2(.34f, .78f), Vector2(.48f, .40f), Vector2(.66f, 0) }; // position, strength
	for (int i = 0; i < 3; i++) {
		PackedVector2Array p;
		PackedColorArray c;
		for (Vector2 v : { Vector2(X[i].x, 0), Vector2(X[i + 1].x, 0), Vector2(X[i + 1].x, 1), Vector2(X[i].x, 1) }) p.push_back(v * sz);
		for (int k : { i, i + 1, i + 1, i }) c.push_back(Color(.02f, .035f, .08f, X[k].y * strength));
		draw_polygon(p, c);
	}
}

void Hud::row(int i, float y, const String &label, const String &value, bool arrows) {
	const float x = 72;
	bool on = cursor == i;
	slab(Rect2(x, y, 440, 42), on ? Color(.13f, .22f, .38f, .95f) : Color(.06f, .10f, .18f, .80f), 8);
	if (on) slab(Rect2(x, y, 6, 42), LIME, 8);
	text(Vector2(x + 26, y + 21), label, 19, DIM, 0, false);
	text(Vector2(x + 296, y + 21), value, 25, INK, 1);
	if (!arrows) {
		zones.push_back({ Rect2(x, y, 440, 42), 200 + i });
		return;
	}
	text(Vector2(x + 168, y + 20), "<", 26, on ? LIME : DIM, 1);
	text(Vector2(x + 424, y + 20), ">", 26, on ? LIME : DIM, 1);
	zones.push_back({ Rect2(x + 150, y, 60, 42), 100 + i });
	zones.push_back({ Rect2(x + 210, y, 238, 42), 200 + i });
}

static const char *TIME[] = { "Afternoon", "Sunset", "Night session" };

void Hud::draw_menu() {
	shade(1);
	float x = 72;
	text(Vector2(x, 104), "BASELINE", 118, INK);
	draw_rect(Rect2(x + 4, 160, 420, 5), LIME);
	text(Vector2(x + 4, 186), "EVERY BALL IS REAL PHYSICS. EVERY MISS IS YOURS.", 20, DIM, 0, false);

	const Opponent &o = OPPONENTS[set.opponent];
	static const char *ASSIST[] = { "Full", "Landing spot only", "None" };
	const String rows[6][2] = { { "OPPONENT", o.name }, { "DIFFICULTY", LEVEL_NAMES[set.level] }, { "SURFACE", court::SURFACES[set.surface].name }, { "TIME", TIME[set.time] }, { "MATCH", Score::format_name(set.format) }, { "ASSISTS", ASSIST[set.assist] } };
	for (int i = 0; i < 6; i++) row(i, 218 + i * 46, rows[i][0], rows[i][1]);
	button(Rect2(x, 502, 214, 54), "PLAY", 6, cursor == 6);
	button(Rect2(x + 224, 502, 214, 54), "PLAY A FRIEND", 9, cursor == 9);
	button(Rect2(x, 566, 214, 42), "HOW TO PLAY", 7, cursor == 7);
	button(Rect2(x + 224, 566, 214, 42), "QUIT", 8, cursor == 8);
	text(Vector2(x + 4, sz.y - 36), "Arrow keys or mouse, Enter to confirm. Gamepads work too. F9: graphics quality", 18, DIM, 0, false);

	// opponent card
	float cx = sz.x - 416, cy = 236;
	slab(Rect2(cx, cy, 350, 330), PANEL, 0);
	slab(Rect2(cx, cy, 350, 6), Color(o.shirt.r, o.shirt.g, o.shirt.b), 0);
	text(Vector2(cx + 24, cy + 40), String(o.name).to_upper(), 40, INK);
	text(Vector2(cx + 24, cy + 72), String(o.title) + (o.hand < 0 ? "  |  Left-handed" : "  |  Right-handed"), 19, LIME, 0, false);
	draw_multiline_string(semi, Vector2(cx + 24, cy + 106), o.blurb, HORIZONTAL_ALIGNMENT_LEFT, 306, 19, 4, DIM);
	const char *ln[] = { "Power", "Consistency", "Serve", "Speed", "Stamina" };
	const float lv[] = { (float)(o.power - .8) / .30f, (float)(o.control - .9) / .22f, (float)(o.serve_power - .7) / .40f, (float)(o.speed - 6.2) / .5f, (float)(o.stamina - .7) / .65f };
	for (int i = 0; i < 5; i++) {
		float y = cy + 196 + i * 25;
		text(Vector2(cx + 24, y), ln[i], 18, INK, 0, false);
		draw_rect(Rect2(cx + 130, y - 4, 196, 8), Color(1, 1, 1, .12f));
		draw_rect(Rect2(cx + 130, y - 4, 196 * Math::clamp(lv[i], .08f, 1.f), 8), LIME);
	}
}

// ------------------------------------------------------------------ playing a friend

void Hud::draw_online() {
	shade(1);
	const float x = 72;
	text(Vector2(x, 96), "PLAY A FRIEND", 84, INK);
	draw_rect(Rect2(x + 4, 140, 420, 5), LIME);
	text(Vector2(x + 4, 168), "Each on your own computer, anywhere.", 20, DIM, 0, false);
	bool typing = cursor == 0;
	row(0, 204, "YOUR NAME", set.name + (typing && std::fmod(clock, 1.f) < .55f ? "|" : ""), false);
	row(1, 250, "PLAYER", LOOK_NAMES[set.look]);
	row(2, 296, "SURFACE", court::SURFACES[set.surface].name);
	row(3, 342, "TIME", TIME[set.time]);
	row(4, 388, "MATCH", Score::format_name(set.format));
	button(Rect2(x, 448, 214, 54), "CREATE MATCH", 5, cursor == 5);
	button(Rect2(x + 224, 448, 214, 54), "JOIN MATCH", 6, cursor == 6);
	button(Rect2(x, 512, 438, 42), "BACK", 7, cursor == 7);
	text(Vector2(x + 4, 580), "Whoever creates the match picks the surface, time and length.", 18, DIM, 0, false);
	if (!online.error.is_empty()) {
		slab(Rect2(x, 604, 560, 64), Color(.45f, .10f, .13f, .94f), 6);
		draw_multiline_string(semi, Vector2(x + 24, 632), online.error, HORIZONTAL_ALIGNMENT_LEFT, 520, 18, 2, INK);
	} else text(Vector2(x + 4, sz.y - 36), "Type your name. Arrow keys or mouse, Enter to confirm, Esc to go back", 18, DIM, 0, false);
}

void Hud::draw_lobby() {
	draw_rect(Rect2(Vector2(), sz), Color(.02f, .035f, .08f, .72f));
	float c = sz.x / 2;
	text(Vector2(c, 130), "SEND THIS CODE TO YOUR FRIEND", 44, INK, 1);
	slab(Rect2(c - 290, 190, 570, 130), PANEL, 14);
	text(Vector2(c, 254), online.code, 104, LIME, 1);
	text(Vector2(c, 348), online.copied ? "Copied. Paste it in a chat with Ctrl+V" : "", 20, INK, 1, false);
	int dots = (int)(clock * 2.5f) % 4;
	text(Vector2(c, 404), online.status.trim_suffix("...") + (online.status.ends_with("...") ? String("....").substr(0, dots) : String()), 26, AMBER, 1, false);
	text(Vector2(c, 446), "They choose PLAY A FRIEND, then JOIN MATCH, and paste the code. The match starts by itself.", 19, DIM, 1, false);
	button(Rect2(c - 226, 490, 214, 54), "COPY AGAIN", 0, cursor == 0);
	button(Rect2(c + 6, 490, 214, 54), "CANCEL", 1, cursor == 1);
	if (!online.lan.is_empty()) text(Vector2(c, 590), "Same network or VPN? They can also type: " + online.lan, 18, DIM, 1, false);
}

void Hud::draw_join() {
	draw_rect(Rect2(Vector2(), sz), Color(.02f, .035f, .08f, .72f));
	float c = sz.x / 2;
	bool busy = !online.status.is_empty();
	text(Vector2(c, 130), "TYPE OR PASTE THE CODE", 44, INK, 1);
	slab(Rect2(c - 290, 190, 570, 130), PANEL, 14);
	if (online.typed.is_empty()) text(Vector2(c, 254), "K7PQ2-M9XTR", 90, Color(1, 1, 1, .10f), 1);
	else text(Vector2(c, 254), online.typed + (!busy && std::fmod(clock, 1.f) < .55f ? "|" : ""), online.typed.length() > 12 ? 52 : 90, LIME, 1);
	int dots = (int)(clock * 2.5f) % 4;
	if (busy) text(Vector2(c, 384), online.status.trim_suffix("...") + (online.status.ends_with("...") ? String("....").substr(0, dots) : String()), 26, AMBER, 1, false);
	else if (!online.error.is_empty()) draw_multiline_string(semi, Vector2(c - 330, 376), online.error, HORIZONTAL_ALIGNMENT_CENTER, 660, 21, 3, RED);
	else text(Vector2(c, 384), "Your friend gets a code after choosing CREATE MATCH", 20, DIM, 1, false);
	button(Rect2(c - 336, 470, 214, 54), busy ? "CONNECTING" : "CONNECT", 0, cursor == 0);
	button(Rect2(c - 108, 470, 214, 54), "PASTE", 1, cursor == 1);
	button(Rect2(c + 120, 470, 214, 54), "BACK", 2, cursor == 2);
}

void Hud::draw_help() {
	draw_rect(Rect2(Vector2(), sz), Color(.02f, .035f, .08f, .90f));
	text(Vector2(72, 72), "HOW TO PLAY", 64, INK);
	draw_rect(Rect2(76, 108, 250, 5), LIME);
	String mv = key_name(KEY_W) + key_name(KEY_A) + key_name(KEY_S) + key_name(KEY_D);
	const String L[][2] = {
		{ "MOVE", mv + " or arrow keys (left stick). Run to where the ball will arrive, not where it bounces." },
		{ "HIT", "Hold a shot button to take the racquet back, let go as the ball reaches you. The outer ring meeting the inner ring is perfect." },
		{ "AIM", "While holding, the movement keys steer the target. The longer you push, the closer to the line. It starts deep down the middle." },
		{ "TIMING", "Early drags the ball across your body and into the net. Late pushes it wide and long. A long hold adds power." },
		{ "TAP", "A quick tap blocks the ball back safely, with no pace. It keeps you alive, and good opponents will punish it." },
		{ "SERVE", "Hold to toss, aim with left and right, let go at the top. Flat is fast and risky; the topspin kick is the safe second serve." },
		{ "ENERGY", "Sprints and big hitting tire you: slower legs, wilder shots. Opponents tire too." },
	};
	float y = 150;
	for (auto &r : L) {
		text(Vector2(76, y), r[0], 24, LIME);
		draw_multiline_string(semi, Vector2(190, y + 7), r[1], HORIZONTAL_ALIGNMENT_LEFT, sz.x - 270, 21, 2, INK);
		y += 54;
	}
	const String K[5] = { key_name(KEY_J) + " / Space", key_name(KEY_L), key_name(KEY_K), key_name(KEY_I), key_name(KEY_U) };
	const char *P[] = { "A", "B", "X", "Y", "RB" };
	const char *lab[] = { "Topspin", "Flat", "Slice", "Lob", "Drop shot" };
	const char *why[] = { "safe, heavy, dips in", "fast, thin margin", "stays low, buys time", "over a net rusher", "when they are deep" };
	const Color col[] = { LIME, RED, BLUE, AMBER, Color(.85f, .5f, 1) };
	for (int i = 0; i < 5; i++) {
		float x = 76 + i * (sz.x - 150) / 5;
		slab(Rect2(x, 540, (sz.x - 150) / 5 - 14, 92), Color(.07f, .11f, .20f, .95f), 0);
		draw_rect(Rect2(x, 540, (sz.x - 150) / 5 - 14, 4), col[i]);
		text(Vector2(x + 14, 564), lab[i], 25, INK);
		text(Vector2(x + 14, 590), K[i] + String("   pad ") + String(P[i]), 18, col[i], 0, false);
		text(Vector2(x + 14, 614), why[i], 17, DIM, 0, false);
	}
	text(Vector2(76, sz.y - 36), "Press any key to go back", 20, DIM, 0, false);
	zones.push_back({ Rect2(Vector2(), sz), 50 });
}

void Hud::draw_pause() {
	draw_rect(Rect2(Vector2(), sz), Color(.02f, .035f, .08f, .72f));
	text(Vector2(sz.x / 2, 200), online.on ? "MATCH MENU" : "PAUSED", 82, INK, 1);
	const char *b[] = { "RESUME", "HOW TO PLAY", online.on ? "LEAVE MATCH" : "RESTART MATCH", "QUIT TO MENU" };
	if (online.on) text(Vector2(sz.x / 2, 256), "Your friend keeps playing: online matches cannot be paused", 19, AMBER, 1, false);
	for (int i = 0; i < (online.on ? 3 : 4); i++) button(Rect2(sz.x / 2 - 160, 280 + i * 62, 310, 52), b[i], 20 + i, cursor == i);
}

void Hud::draw_result() {
	draw_rect(Rect2(Vector2(), sz), Color(.02f, .035f, .08f, .80f));
	const Score &s = sim->score;
	bool won = s.winner == 0;
	text(Vector2(sz.x / 2, 84), won ? "GAME, SET, MATCH: YOU" : String("GAME, SET, MATCH: ") + String(sim->players[1].name.c_str()).to_upper(), 56, won ? LIME : INK, 1);
	String line;
	for (size_t i = 0; i < s.history.size(); i++) {
		const auto &h = s.history[i];
		if (s.format == Score::TIEBREAK) line += String::num_int64(h.tb[0]) + "-" + String::num_int64(h.tb[1]);
		else {
			line += String::num_int64(h.games[0]) + "-" + String::num_int64(h.games[1]);
			if (h.tiebreak) line += " (" + String::num_int64(h.tb[0]) + "-" + String::num_int64(h.tb[1]) + ")";
		}
		line += "   ";
	}
	text(Vector2(sz.x / 2, 136), line.strip_edges(), 36, INK, 1);
	const Stats *a = sim->stats;
	auto n = [](int v) { return String::num_int64(v); };
	auto pct = [](int x, int of) { return of > 0 ? String::num_int64((int64_t)std::lround(100.0 * x / of)) + "%" : String("-"); };
	String rows[9][3];
	const char *lab[] = { "Points won", "Aces", "Double faults", "First serves in", "Won on first serve", "Won on second serve", "Winners", "Unforced errors", "Fastest serve" };
	for (int i = 0; i < 2; i++) {
		int in1 = a[i].first - a[i].second, k = i * 2;
		rows[0][k] = n(a[i].points), rows[1][k] = n(a[i].aces), rows[2][k] = n(a[i].df), rows[3][k] = pct(in1, a[i].first);
		rows[4][k] = pct(a[i].first_won, in1), rows[5][k] = pct(a[i].second_won, a[i].second), rows[6][k] = n(a[i].winners), rows[7][k] = n(a[i].ue);
		rows[8][k] = n((int)a[i].top_serve) + " km/h";
	}
	for (int i = 0; i < 9; i++) {
		float y = 192 + i * 38;
		slab(Rect2(sz.x / 2 - 310, y - 17, 620, 34), Color(.07f, .11f, .20f, i % 2 ? .65f : .92f), 0);
		text(Vector2(sz.x / 2 - 280, y), rows[i][0], 25, INK);
		text(Vector2(sz.x / 2, y), lab[i], 20, DIM, 1, false);
		text(Vector2(sz.x / 2 + 280, y), rows[i][2], 25, INK, 2);
	}
	String foe = String(sim->players[1].name.c_str()).to_upper();
	button(Rect2(sz.x / 2 - 312, 566, 300, 54), online.gone ? foe + " HAS LEFT" : (online.asked ? "WAITING FOR " + foe : String("REMATCH")), 30, cursor == 0 && !online.gone);
	if (online.on && !online.gone && !online.waiting.is_empty()) text(Vector2(sz.x / 2, 650), online.waiting, 20, AMBER, 1, false);
	button(Rect2(sz.x / 2 + 2, 566, 300, 54), "MENU", 31, cursor == 1);
}
