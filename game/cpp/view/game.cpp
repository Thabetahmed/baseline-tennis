#include "game.h"
#include <godot_cpp/classes/config_file.hpp>
#include <godot_cpp/classes/curve.hpp>
#include <godot_cpp/classes/display_server.hpp>
#include <godot_cpp/classes/gradient.hpp>
#include <godot_cpp/classes/engine.hpp>
#include <godot_cpp/classes/canvas_layer.hpp>
#include <godot_cpp/classes/image.hpp>
#include <godot_cpp/classes/input.hpp>
#include <godot_cpp/classes/input_event_joypad_button.hpp>
#include <godot_cpp/classes/input_event_joypad_motion.hpp>
#include <godot_cpp/classes/input_event_key.hpp>
#include <godot_cpp/classes/input_event_mouse_button.hpp>
#include <godot_cpp/classes/input_event_mouse_motion.hpp>
#include <godot_cpp/classes/os.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/project_settings.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/scene_tree.hpp>
#include <godot_cpp/classes/sphere_mesh.hpp>
#include <godot_cpp/classes/time.hpp>
#include <godot_cpp/classes/viewport.hpp>
#include <godot_cpp/classes/viewport_texture.hpp>

static const Color LIME(.82f, .98f, .22f), WHITE(.96f, .97f, 1.f), RED(1.f, .42f, .36f), AMBER(1.f, .78f, .3f);

// physical positions, so the layout is the same on QWERTY and AZERTY
static const Key SHOT_KEYS[5][3] = { { KEY_J, KEY_SPACE, KEY_Z }, { KEY_L, KEY_X, KEY_NONE }, { KEY_K, KEY_C, KEY_NONE }, { KEY_I, KEY_V, KEY_NONE }, { KEY_U, KEY_B, KEY_NONE } };
static const JoyButton SHOT_PAD[5] = { JOY_BUTTON_A, JOY_BUTTON_B, JOY_BUTTON_X, JOY_BUTTON_Y, JOY_BUTTON_RIGHT_SHOULDER };

void TennisGame::parse_args() {
	PackedStringArray a = OS::get_singleton()->get_cmdline_user_args();
	for (int i = 0; i < a.size(); i++) {
		String k = a[i].get_slice("=", 0), v = a[i].get_slice("=", 1);
		if (k == "--bot") bot = true;
		if (k == "--shots") shots = v;
		if (k == "--every") shot_every = v.to_float();
		if (k == "--first") shot_next = v.to_float();
		if (k == "--count") shot_count = (int)v.to_int();
		if (k == "--quit-at") quit_at = v.to_float();
		if (k == "--surface") hud->set.surface = (int)v.to_int();
		if (k == "--opponent") hud->set.opponent = (int)v.to_int();
		if (k == "--time") hud->set.time = (int)v.to_int();
		if (k == "--level") hud->set.level = (int)v.to_int();
		if (k == "--format") hud->set.format = (int)v.to_int();
		if (k == "--profile") profile = std::max(1, (int)v.to_int()); // a number starts later in the list, 13 = only the quality levels
		if (k == "--quality") set_quality((int)v.to_int());
		if (k == "--replay") force_replay = (int)v.to_int(); // after every point: a replay from camera 0, 1 or 2, or 9 for the winner's close-up
		if (k == "--intro") force_intro = true;
		if (k == "--fast") fast = v.to_float();
		if (k == "--seed") film_seed = (int)v.to_int(), hud->film = true; // always the same match, and no tips on screen
		if (k == "--from") film_from = v.to_float();    // join it after this many seconds
		if (k == "--scout") scout = (int)v.to_int();    // lists the points of so many matches, to find good ones
		if (k == "--tv") tv = (int)v.to_int();          // live camera: 1 behind the player, 2 beside the court, 3 facing the player, 4 high up
		if (k == "--tour") tour = 0;                    // walks through the menu, then plays
		if (k == "--selftest") selftest = true;
		if (k == "--close") close = (int)v.to_int();
		if (k == "--log") test_log = true;
		if (k == "--bodytest") strip = -1;
		if (k == "--strip") strip = (int)v.to_int(); // 1-9: a stroke (see Swing), 20: movement
		if (k == "--strip-who") strip_who = (int)v.to_int();
		if (k == "--strip-skip") strip_skip = (int)v.to_int();
		if (k == "--strip-span") strip_from = v.get_slice(",", 0).to_float(), strip_to = v.get_slice(",", 1).to_float();
		if (k == "--strip-close") strip_close = 1; // body and both hands from near by
		if (k == "--strip-side") strip_side = v.to_float(); // 0 from the front, 1 from the side
		if (k == "--speed") Engine::get_singleton()->set_time_scale(v.to_float()); // tests: both copies must use the same
		if (k == "--meet") net.board = v;
		if (k == "--quiet") net.quiet = true; // online tests that stay on this computer
		if (k == "--name") hud->set.name = v;
		if (k == "--look") hud->set.look = (int)v.to_int();
		if (k == "--online") { // host, or an invitation to accept
			activate(9);
			if (v == "host") activate(405);
			else set_screen(Screen::JOIN), hud->online.typed = v, activate(500);
		}
		if (k == "--screen") activate(9), set_screen((Screen)v.to_int());
		if (k == "--play") activate(6);
		if (k == "--help-screen") activate(7);
	}
}

MeshInstance3D *TennisGame::ring(Color c, float inner, float size, float fill) {
	Ref<PlaneMesh> q;
	q.instantiate();
	q->set_size(Vector2(size, size));
	Ref<ShaderMaterial> m = shader_mat("res://shaders/ring.gdshader");
	m->set_shader_parameter("color", c);
	m->set_shader_parameter("inner", inner);
	m->set_shader_parameter("fill", fill);
	MeshInstance3D *r = add_mesh(this, q, m);
	r->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	r->set_visible(false);
	return r;
}

void TennisGame::_ready() {
	if (Engine::get_singleton()->is_editor_hint()) {
		set_process(false);
		return;
	}
	log_times = String(" ").join(OS::get_singleton()->get_cmdline_user_args()).contains("--shots");
	log_time("start");
	stadium.build(this);
	athletes[0].build(this);
	athletes[1].build(this);
	sfx.build(this);
	log_time("sound");

	Ref<SphereMesh> s;
	s.instantiate();
	s->set_radius(.045f); // slightly larger than life so it reads at 25 metres
	s->set_height(.09f);
	Ref<ShaderMaterial> bm = shader_mat("res://shaders/ball.gdshader");
	ball = add_mesh(this, s, bm);
	blob = ring(Color(0, 0, 0, .42f), 0, .20f, 1);
	land_ring = ring(Color(1, .82f, .25f, .75f), .72f, .62f);
	aim_ring = ring(Color(.82f, .98f, .22f, .85f), .62f, .80f);
	stand_ring = ring(Color(.35f, 1.f, .55f, .50f), .84f, 1.05f);

	trail_mesh.instantiate();
	Ref<StandardMaterial3D> tm = mat(Color(1, 1, 1));
	tm->set_shading_mode(BaseMaterial3D::SHADING_MODE_UNSHADED);
	tm->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	tm->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
	tm->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
	trail = add_mesh(this, trail_mesh, tm);
	trail->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);

	dust_mat = shader_mat("res://shaders/puff.gdshader");
	Ref<QuadMesh> puff;
	puff.instantiate();
	puff->set_size(Vector2(1, 1));
	puff->set_material(dust_mat);
	Ref<Curve> grow;
	grow.instantiate();
	grow->add_point(Vector2(0, .35f));
	grow->add_point(Vector2(1, 1));
	Ref<Gradient> fade;
	fade.instantiate();
	fade->set_color(0, Color(1, 1, 1, 1));
	fade->set_color(1, Color(1, 1, 1, 0));
	auto cloud = [&](int n, float life, float size, float speed, bool burst) {
		CPUParticles3D *c = memnew(CPUParticles3D);
		c->set_mesh(puff);
		c->set_amount(n);
		c->set_lifetime(life);
		c->set_one_shot(burst);
		c->set_explosiveness_ratio(burst ? .9f : 0.f);
		c->set_emitting(false);
		c->set_use_local_coordinates(false);
		c->set_direction(Vector3(0, 1, 0));
		c->set_spread(70);
		c->set_param_min(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, speed * .3f);
		c->set_param_max(CPUParticles3D::PARAM_INITIAL_LINEAR_VELOCITY, speed);
		c->set_param_min(CPUParticles3D::PARAM_SCALE, size * .5f);
		c->set_param_max(CPUParticles3D::PARAM_SCALE, size);
		c->set_param_min(CPUParticles3D::PARAM_DAMPING, 1.5f);
		c->set_param_max(CPUParticles3D::PARAM_DAMPING, 3.f);
		c->set_param_curve(CPUParticles3D::PARAM_SCALE, grow);
		c->set_color_ramp(fade);
		c->set_gravity(Vector3(0, -.5f, 0));
		add_child(c);
		return c;
	};
	dust = cloud(18, .7f, .20f, 1.5f, true);
	for (auto &k : skid) {
		k = cloud(26, .9f, .34f, .9f, false);
		k->set_emission_shape(CPUParticles3D::EMISSION_SHAPE_SPHERE);
		k->set_emission_sphere_radius(.14f);
	}

	cam = memnew(Camera3D);
	cam->set_far(300);
	lens.instantiate();
	cam->set_attributes(lens);
	add_child(cam);
	cam->make_current();
	cam_pos = Vector3(13, 6, 20);

	CanvasLayer *layer = memnew(CanvasLayer);
	add_child(layer);
	hud = memnew(Hud);
	layer->add_child(hud);
	hud->setup();
	begin(true);
	log_time("match");
	set_screen(Screen::MENU);
	Ref<ConfigFile> c;
	c.instantiate();
	c->load("user://settings.cfg");
	RenderingServer::get_singleton()->viewport_set_measure_render_time(get_viewport()->get_viewport_rid(), true);
	auto_quality = c->get_value("graphics", "auto", true);
	set_quality((int)c->get_value("graphics", "quality", 3));
	hud->set.name = String(c->get_value("player", "name", "Player")).substr(0, 14);
	hud->set.look = Math::clamp((int)c->get_value("player", "look", 0), 0, 4);
	net.board = c->get_value("online", "meeting_point", net.board);
	parse_args();
	log_time("ready");
}

void TennisGame::begin(bool demo_match) {
	demo = demo_match;
	online = hud->online.on = false;
	sim = std::make_unique<Sim>();
	sim->rng.seed((uint32_t)(Time::get_singleton()->get_ticks_usec() ^ (uint64_t)(Time::get_singleton()->get_unix_time_from_system() * 1000)));
	if (film_seed && !demo) sim->rng.seed(film_seed);
	const Settings &s = hud->set;
	human = nullptr;
	ai = add_ai(*sim, 1, s.opponent, demo ? 1 : s.level);
	int looks[2] = { -1, s.opponent };
	if (demo) {
		int o = (s.opponent + 1) % OPPONENT_COUNT;
		add_ai(*sim, 0, o, 1);
		looks[0] = o;
		if (hud->screen >= Screen::ONLINE) looks[1] = s.look - 1;
	} else {
		human = bot ? new HumanBot(*sim, sim->players[0]) : new HumanController(*sim, sim->players[0]);
		set_human_attributes(sim->players[0]);
		sim->controllers[0].reset(human);
	}
	for (int i = 0; i < 2; i++) athletes[i].set_look(looks[i]), athletes[i].restart();
	stadium.set_scene(s.surface, (Daytime)s.time);
	sim->start(demo ? (int)Score::BEST_OF_3 : s.format, s.surface, demo ? 1 : 0);
	if (!demo && !scout) while (sim->time < film_from) sim->step();
	sim->events.clear();
	reset_view();
}

/// Clears everything on screen that belonged to the previous match.
void TennisGame::reset_view() {
	hud->sim = sim.get();
	hud->ai = ai;
	hud->call_t = hud->timing_t = hud->serve_t = hud->hint_t = 0;
	hud->fade = 1;
	acc = slow = shake = 0;
	mark_t = mark_delay = 0;
	mood[0] = mood[1] = 0;
	points_seen = 0;
	hint_wait = 12;
	tail.clear();
	int surface = sim->surface_id;
	const Color DUST[] = { Color(.8f, .85f, .9f, .10f), Color(.80f, .47f, .28f, .42f), Color(.55f, .52f, .32f, .30f) };
	dust_mat->set_shader_parameter("tint", DUST[surface]);
	film.clear();
	replay_t = -1, react_t = replay_wait = 0, since_replay = 2;
	intro_t = demo || selftest || (bot && !force_intro) ? 0 : 3.2;
	stadium.show_near_end(demo || intro_t > 0);
	for (auto &k : skid) k->set_emitting(false);
	hud->mode = String();
	for (int k = 0; k < 40; k++)
		for (int i = 0; i < 2; i++) athletes[i].update(1 / 60.f, sim->players[i], *sim, 0);
}

void TennisGame::set_screen(Screen s) {
	hud->screen = s;
	hud->cursor = s == Screen::MENU ? 6 : (s == Screen::ONLINE ? 5 : 0);
}

void TennisGame::activate(int a) {
	sfx.play(Sfx::TICK);
	Settings &s = hud->set;
	auto cycle = [](int &v, int d, int n) { v = (v + d + n) % n; };
	if (a >= 100 && a < 300) {
		int d = a < 200 ? -1 : 1, row = a % 100;
		hud->cursor = row;
		if (hud->screen == Screen::ONLINE) {
			if (row == 1) cycle(s.look, d, 5);
			if (row == 2) cycle(s.surface, d, court::SURFACE_COUNT);
			if (row == 3) cycle(s.time, d, 3);
			if (row == 4) cycle(s.format, d, Score::FORMAT_COUNT);
			if (row >= 1 && row <= 3) begin(true);
			return;
		}
		if (row == 0) cycle(s.opponent, d, OPPONENT_COUNT);
		if (row == 1) cycle(s.level, d, LEVEL_COUNT);
		if (row == 2) cycle(s.surface, d, court::SURFACE_COUNT);
		if (row == 3) cycle(s.time, d, 3);
		if (row == 4) cycle(s.format, d, Score::FORMAT_COUNT);
		if (row == 5) cycle(s.assist, d, 3);
		if (row == 0 || row == 2 || row == 3) begin(true); // preview the opponent and court behind the menu
		return;
	}
	switch (a) {
		case 6: begin(false); set_screen(Screen::PLAY); break;
		case 7: after_help = Screen::MENU; set_screen(Screen::HELP); break;
		case 8: get_tree()->quit(); break;
		case 9:
			hud->online.error = String();
			set_screen(Screen::ONLINE);
			begin(true);
			break;
		case 405: { // create a match
			save_settings();
			Peer::Setup o;
			o.seed = (uint32_t)Time::get_singleton()->get_ticks_usec() ^ (uint32_t)(Time::get_singleton()->get_unix_time_from_system() * 1000);
			o.surface = s.surface, o.time = s.time, o.format = s.format;
			net.peer.name = String(s.name.is_empty() ? String("Player") : s.name).utf8().get_data();
			net.peer.look = s.look;
			net.host(o);
			hud->online.code = net.code;
			hud->online.lan = net.lan;
			if (test_log) UtilityFunctions::print("CODE ", net.code, " AT ", net.port());
			hud->online.copied = false;
			if (net.stage == Online::HOSTING) {
				set_screen(Screen::LOBBY);
				activate(450);
			}
			break;
		}
		case 406:
			save_settings();
			set_screen(Screen::JOIN);
			hud->online.typed = hud->online.error = hud->online.status = String();
			if (Online::looks_like_code(DisplayServer::get_singleton()->clipboard_get())) paste();
			break;
		case 407: set_screen(Screen::MENU); begin(true); break;
		case 450:
			DisplayServer::get_singleton()->clipboard_set(net.code);
			hud->online.copied = true;
			break;
		case 451:
		case 502:
			net.leave();
			hud->online.status = hud->online.error = String();
			set_screen(Screen::ONLINE);
			break;
		case 500:
			if (net.stage == Online::JOINING || hud->online.typed.is_empty()) break;
			net.peer.name = String(s.name.is_empty() ? String("Player") : s.name).utf8().get_data();
			net.peer.look = s.look;
			net.join(hud->online.typed);
			hud->online.error = net.error;
			break;
		case 501: paste(); break;
		case 20: set_screen(Screen::PLAY); break;
		case 21: after_help = Screen::PAUSE; set_screen(Screen::HELP); break;
		case 22:
			if (online) { end_online(String()); break; }
			begin(false);
			set_screen(Screen::PLAY);
			break;
		case 30:
			if (online) { net.peer.rematch = !hud->online.gone; break; }
			begin(false);
			set_screen(Screen::PLAY);
			break;
		case 23:
		case 31:
			if (online) { end_online(String()); break; }
			begin(true);
			set_screen(Screen::MENU);
			break;
		case 50: set_screen(after_help); break;
	}
}

void TennisGame::menu_move(int dx, int dy) {
	int &c = hud->cursor;
	if (hud->screen == Screen::MENU) {
		if (dx && c < 6) { activate(dx < 0 ? 100 + c : 200 + c); return; }
		static const int ACROSS[] = { 9, 8, 7, 6 }, DOWN[] = { 7, 7, 8, 8 }, UP[] = { 5, 6, 9, 5 }; // PLAY, HOW TO PLAY, QUIT, PLAY A FRIEND
		if (c < 6) c = std::max(0, c + dy);
		else c = dx ? ACROSS[c - 6] : (dy > 0 ? DOWN[c - 6] : UP[c - 6]);
	} else if (hud->screen == Screen::ONLINE) {
		if (dx && c < 5) { if (c) activate(dx < 0 ? 100 + c : 200 + c); return; }
		if (dx) c = c == 5 ? 6 : (c == 6 ? 5 : 7);
		else c = dy > 0 ? (c >= 5 ? 7 : c + 1) : (c == 7 ? 5 : (c >= 5 ? 4 : std::max(0, c - 1)));
	} else if (hud->screen == Screen::LOBBY) c = 1 - c;
	else if (hud->screen == Screen::JOIN) c = (c + (dx ? dx : dy) + 3) % 3;
	else if (hud->screen == Screen::PAUSE && dy) c = online ? (c + dy + 3) % 3 : (c + dy + 4) % 4;
	else if (hud->screen == Screen::RESULT) c = 1 - c;
	sfx.play(Sfx::TICK, .6f);
}

void TennisGame::_input(const Ref<InputEvent> &e) {
	if (!hud || !sim) return;
	Ref<InputEventKey> k = e;
	Ref<InputEventJoypadButton> j = e;
	Ref<InputEventJoypadMotion> jm = e;
	Ref<InputEventMouseMotion> mm = e;
	Ref<InputEventMouseButton> mb = e;
	if (k.is_valid()) hud->gamepad = false;
	if (j.is_valid() || (jm.is_valid() && std::fabs(jm->get_axis_value()) > .5f)) hud->gamepad = true;
	bool key = k.is_valid() && k->is_pressed() && !k->is_echo(), pad = j.is_valid() && j->is_pressed();
	Key code = key ? k->get_physical_keycode() : KEY_NONE;
	JoyButton pb = pad ? j->get_button_index() : JOY_BUTTON_INVALID;

	if (key && code == KEY_F11) {
		DisplayServer *ds = DisplayServer::get_singleton();
		bool full = ds->window_get_mode() == DisplayServer::WINDOW_MODE_FULLSCREEN;
		ds->window_set_mode(full ? DisplayServer::WINDOW_MODE_MAXIMIZED : DisplayServer::WINDOW_MODE_FULLSCREEN);
		return;
	}
	if (key && code == KEY_F9) { // graphics level by hand; this also stops the automatic choice
		set_quality((quality + 3) % 4);
		auto_quality = false;
		save_settings();
		const char *N[] = { "Low", "Medium", "High", "Ultra" };
		hud->hint = String("Graphics: ") + N[quality];
		hud->hint_t = 2.5f;
		return;
	}
	if (hud->screen == Screen::HELP) {
		if (key || pad || (mb.is_valid() && mb->is_pressed())) activate(50);
		return;
	}
	bool back = code == KEY_ESCAPE || pb == JOY_BUTTON_START;
	if (hud->screen == Screen::PLAY) {
		if (back) set_screen(Screen::PAUSE);
		return;
	}
	if (back && hud->screen == Screen::PAUSE) { set_screen(Screen::PLAY); return; }
	if (back && hud->screen == Screen::ONLINE) { activate(407); return; }
	if (back && hud->screen == Screen::LOBBY) { activate(451); return; }
	if (back && hud->screen == Screen::JOIN) { activate(502); return; }
	bool name_row = hud->screen == Screen::ONLINE && hud->cursor == 0, field = name_row || hud->screen == Screen::JOIN;
	if (field && k.is_valid() && k->is_pressed()) {
		bool move = code == KEY_UP || code == KEY_DOWN || code == KEY_ENTER || code == KEY_KP_ENTER || (!name_row && (code == KEY_LEFT || code == KEY_RIGHT));
		if (!move) { type(k); return; }
	}
	if (mm.is_valid() || (mb.is_valid() && mb->is_pressed() && mb->get_button_index() == MOUSE_BUTTON_LEFT)) {
		Vector2 at = mm.is_valid() ? mm->get_position() : mb->get_position();
		for (const Hud::Zone &z : hud->zones) {
			if (!z.rect.has_point(at)) continue;
			int a = z.action;
			bool friends = hud->screen >= Screen::ONLINE;
			if (mm.is_valid()) hud->cursor = a >= 100 ? a % 100 : (a >= 30 ? a - 30 : (a >= 20 ? a - 20 : a));
			else activate(friends && a < 100 ? a + (hud->screen == Screen::ONLINE ? 400 : (hud->screen == Screen::LOBBY ? 450 : 500)) : a);
			return;
		}
		return;
	}
	if (code == KEY_UP || code == KEY_W || pb == JOY_BUTTON_DPAD_UP) menu_move(0, -1);
	else if (code == KEY_DOWN || code == KEY_S || pb == JOY_BUTTON_DPAD_DOWN) menu_move(0, 1);
	else if (code == KEY_LEFT || code == KEY_A || pb == JOY_BUTTON_DPAD_LEFT) menu_move(-1, 0);
	else if (code == KEY_RIGHT || code == KEY_D || pb == JOY_BUTTON_DPAD_RIGHT) menu_move(1, 0);
	else if (code == KEY_ENTER || code == KEY_KP_ENTER || code == KEY_SPACE || pb == JOY_BUTTON_A) {
		int c = hud->cursor;
		if (hud->screen == Screen::MENU) activate(c < 6 ? 200 + c : c);
		else if (hud->screen == Screen::ONLINE) activate(c < 5 ? 200 + c : 400 + c);
		else if (hud->screen == Screen::LOBBY) activate(450 + c);
		else if (hud->screen == Screen::JOIN) activate(500 + c);
		else activate((hud->screen == Screen::PAUSE ? 20 : 30) + c);
	}
}

/// What the player holds right now. Presses that skip a replay or the intro do not reach the match.
Keys TennisGame::read_input() {
	Input *in = Input::get_singleton();
	auto k = [&](Key a, Key b) { return in->is_physical_key_pressed(a) || in->is_physical_key_pressed(b); };
	Vector2 s((float)k(KEY_D, KEY_RIGHT) - (float)k(KEY_A, KEY_LEFT), (float)k(KEY_W, KEY_UP) - (float)k(KEY_S, KEY_DOWN));
	Vector2 pad(in->get_joy_axis(0, JOY_AXIS_LEFT_X), -in->get_joy_axis(0, JOY_AXIS_LEFT_Y));
	pad.x += (float)in->is_joy_button_pressed(0, JOY_BUTTON_DPAD_RIGHT) - (float)in->is_joy_button_pressed(0, JOY_BUTTON_DPAD_LEFT);
	pad.y += (float)in->is_joy_button_pressed(0, JOY_BUTTON_DPAD_UP) - (float)in->is_joy_button_pressed(0, JOY_BUTTON_DPAD_DOWN);
	if (pad.length() > .22f) s = pad;
	if (s.length() > 1) s = s.normalized();
	uint8_t down = 0;
	for (int i = 0; i < 5; i++) {
		bool d = in->is_joy_button_pressed(0, SHOT_PAD[i]);
		for (Key key : SHOT_KEYS[i]) d = d || (key != KEY_NONE && in->is_physical_key_pressed(key));
		down |= (uint8_t)(d << i);
	}
	uint8_t fresh = down & ~held_before;
	held_before = down;
	swallow &= down;
	if (fresh && cinema()) { // any shot button skips to the next point
		swallow |= online ? 0 : fresh; // online, both players must want to move on, so the match has to know
		if (replay_t >= 0) end_replay();
		intro_t = std::min(intro_t, .01);
	} else if (fresh && !online && sim->phase == Phase::DEAD && sim->phase_t > .8 && mark_t <= 0 && mark_delay <= 0) sim->phase_t = sim->dead_time; // skip the wait
	Keys out;
	out.x = (int8_t)std::lround(s.x * 100), out.y = (int8_t)std::lround(s.y * 100);
	out.buttons = down & ~swallow;
	return out;
}

// ------------------------------------------------------------------ playing a friend

void TennisGame::type(const Ref<InputEventKey> &k) {
	bool name = hud->screen == Screen::ONLINE;
	String &t = name ? hud->set.name : hud->online.typed;
	if (!name && net.stage == Online::JOINING) return;
	Key code = k->get_keycode();
	if (code == KEY_BACKSPACE) t = t.substr(0, t.length() - 1);
	else if (code == KEY_V && (k->is_ctrl_pressed() || k->is_meta_pressed())) { if (!name) paste(); }
	else if (k->get_unicode() >= 32 && t.length() < (name ? 14 : 45)) t += name ? String::chr(k->get_unicode()) : String::chr(k->get_unicode()).to_upper();
	hud->online.error = String();
}

void TennisGame::paste() {
	String t = DisplayServer::get_singleton()->clipboard_get().strip_edges();
	if (Online::tidy(t).length() == 10 && !t.contains(".")) t = Online::tidy(t).substr(0, 5) + "-" + Online::tidy(t).substr(5);
	hud->online.typed = t.substr(0, 45);
	hud->online.error = String();
}

/// The connection has started a match (or a rematch): show it.
void TennisGame::begin_online() {
	Peer &p = net.peer;
	p.fresh = false;
	demo = false;
	online = hud->online.on = true;
	hud->online.asked = hud->online.gone = false;
	hud->online.waiting = hud->online.status = hud->online.error = String();
	sim = std::make_unique<Sim>();
	sim->state() = p.match.view();
	for (int i = 0; i < 2; i++) sim->controllers[i].reset(new HumanController(*sim, sim->players[i]));
	human = static_cast<HumanController *>(sim->controllers[0].get());
	ai = nullptr;
	int theirs = p.their_look % 5;
	if (theirs == p.look) theirs = (theirs + 1) % 5; // two of the same would be hard to tell apart
	athletes[0].set_look(p.look - 1), athletes[1].set_look(theirs - 1);
	for (Athlete &a : athletes) a.restart();
	stadium.set_scene(p.setup.surface, (Daytime)p.setup.time);
	online_bot.rng.seed(p.setup.seed + p.host);
	reset_view();
	set_screen(Screen::PLAY);
}

/// Leaves the match with a friend. `why` is shown if it was not our own choice.
void TennisGame::end_online(const String &why) {
	net.leave();
	set_screen(Screen::ONLINE);
	hud->online.error = why;
	if (test_log) UtilityFunctions::print("ENDED ", why), quit_at = hud->clock + .1;
	begin(true);
}

void TennisGame::run_online(double dt) {
	Peer &p = net.peer;
	Keys in;
	if (online && hud->screen == Screen::PLAY) in = bot ? online_bot.think(*sim, 0) : read_input();
	String was = net.status;
	net.tick(dt, in);
	if (test_log && net.status != was) UtilityFunctions::print("STATUS ", String::num(hud->clock, 1), " ", net.status, net.knows_outside() ? " (outside address known)" : "");
	if (test_log && net.stage == Online::FAILED) UtilityFunctions::print("FAILED ", net.error), quit_at = hud->clock + .1;
	String who = String::utf8(p.their_name.c_str());
	if (net.stage == Online::FAILED) {
		net.stage = Online::OFF;
		hud->online.status = String();
		hud->online.error = net.error;
		if (hud->screen == Screen::LOBBY) set_screen(Screen::ONLINE), hud->online.error = net.error;
		return;
	}
	if (net.stage != Online::PLAYING) {
		hud->online.status = net.status;
		return;
	}
	if (p.fresh) begin_online();
	if (p.state == Peer::LEFT || p.state == Peer::LOST) {
		if (hud->screen == Screen::RESULT) hud->online.gone = true, hud->online.waiting = String();
		else end_online(p.state == Peer::LEFT ? who + " left the match." : "The connection to " + who + " was lost.");
		return;
	}
	sim->state() = p.match.view();
	std::vector<Event> ev = p.match.take_events();
	for (const Event &e : ev) {
		handle(e);
		if (!test_log || (e.kind != Ev::POINT && e.kind != Ev::OVER)) continue; // in the host's terms, so the two logs can be compared
		const Score &c = p.match.sim.score;
		UtilityFunctions::print("CALL ", p.match_no, e.kind == Ev::OVER ? " over " : " point ", p.host ? e.player : 1 - e.player, " how ", (int)e.how, " margin ", String::num(e.margin, 9), e.kind == Ev::OVER ? " final " + String::num_int64(c.history[0].tb[0]) + "-" + String::num_int64(c.history[0].tb[1]) : String());
		if (e.kind == Ev::OVER) {
			UtilityFunctions::print("LINK ping ", String::num(p.rtt * 1000, 1), " ms, rewinds ", p.match.rewinds, ", longest ", p.match.deepest * 1000 / 120, " ms, corrections ", p.match.resyncs, ", tick ", p.match.tick);
			if (p.match_no < 2) p.rematch = true;
			else quit_at = hud->clock + 1.5;
		}
	}
	hud->online.ping = (int)std::lround(p.rtt * 1000);
	hud->online.asked = p.rematch;
	bool quiet_line = p.match.stalled || p.silence() > 1;
	hud->online.waiting = quiet_line ? "Waiting for " + who + "..." : (hud->screen == Screen::RESULT && p.their_rematch && !p.rematch ? who + " wants a rematch" : String());
}

// ------------------------------------------------------------------ frame

void TennisGame::_process(double delta) {
	if (!sim) return;
	double dt = std::min(delta, .1);
	if (strip < 0) return strip = 0, body_test();
	if (scout) return run_scout();
	if (tour >= 0) run_tour();
	if (strip && strip_cast.empty()) { // look for the wanted moment without drawing anything
		for (int i = 0; i < 90 && strip_cast.empty(); i++) {
			sim->step(), sim->step();
			sim->events.clear();
			for (int k = 0; k < 2; k++) athletes[k].update(1 / 60.f, sim->players[k], *sim, 0);
			run_strip(1 / 60.f);
		}
		return;
	}
	bool running = hud->screen == Screen::PLAY || hud->screen == Screen::MENU || hud->screen == Screen::RESULT || (hud->screen == Screen::HELP && after_help == Screen::MENU);
	double sdt = 0;
	if (net.stage != Online::OFF) run_online(std::min(delta, .5));
	if (online) {
		sdt = net.peer.match.stalled ? 0 : dt;
		acc = net.peer.match.acc;
		running = true;
	} else if (running) {
		Keys in;
		if (hud->screen == Screen::PLAY && human && !bot) in = read_input();
		slow = std::max(0.0, slow - dt);
		sdt = cinema() ? 0 : dt * (slow > 0 ? .45 : 1.0) * fast;
		acc += sdt;
		if (human && !bot) human->feed(in);
		while (acc >= Sim::DT) {
			acc -= Sim::DT;
			sim->step();
			std::vector<Event> ev;
			ev.swap(sim->events);
			for (const Event &e : ev) handle(e);
		}
	}
	if (replay_t >= 0) {
		if (running) run_replay((float)dt);
	} else update_world((float)(intro_t > 0 && running ? dt : sdt), (float)acc);
	tune_quality((float)dt);
	stadium.update((float)dt, *sim, hud->serve_kmh);
	update_markers((float)dt);
	update_camera((float)dt);
	if (hud->screen == Screen::PLAY && !cinema()) coach((float)dt);
	hud->tick((float)dt);

	if (strip) run_strip((float)dt);
	if (selftest) run_selftest(dt);
	if (profile) run_profile(dt);
	double now = hud->clock;
	if (!shots.is_empty() && shot_n < shot_count && now > shot_next) {
		shot_next = now + shot_every;
		get_viewport()->get_texture()->get_image()->save_png(shots + "/" + String::num_int64(shot_n++) + ".png");
		UtilityFunctions::print("shot ", shot_n, " at ", now, " s, ", Engine::get_singleton()->get_frames_per_second(), " fps, started after ", Time::get_singleton()->get_ticks_msec() / 1000.0 - now);
		if (shot_n == shot_count) get_tree()->quit();
	}
	if (quit_at > 0 && now > quit_at) get_tree()->quit();
}

static float near_vol(double z) { return (float)lerpd(1.0, .55, clampd((12 - z) / 26, 0, 1)); }

void TennisGame::handle(const Event &e) {
	if (film_seed && !demo && (e.kind == Ev::HIT || e.kind == Ev::POINT)) UtilityFunctions::print("FILM ", String::num(hud->clock, 2), e.kind == Ev::HIT ? " hit by " : " point to ", e.player, e.smash ? " smash" : "", e.serve ? " serve" : "");
	float pitch = (float)fx.uni(.95, 1.05), quiet = demo ? .30f : 1.f;
	switch (e.kind) {
		case Ev::HIT: {
			float v = near_vol(e.pos.z) * quiet * (float)clampd(e.kmh / 125, .45, 1.1);
			bool soft = e.shot == Shot::SLICE || e.shot == Shot::DROP || e.shot == Shot::LOB || e.safe;
			if (e.smash || (e.serve && e.kmh > 160)) sfx.play(Sfx::SMASH, v * .85f, pitch);
			else if (soft && !e.serve) sfx.play(Sfx::HIT_SOFT, v, pitch);
			else sfx.play((Sfx::Id)(Sfx::HIT_A + (int)fx.uni(0, 2.99)), v, pitch * (e.quality < .5 ? .88f : 1.f));
			if (e.smash) shake = .22;
			tail.clear();
			first_margin = 9;
			last_hit_t = film_t;
			replay_star = e.player;
			if (e.serve) {
				hud->serve_kmh = e.kmh;
				hud->serve_t = 3.2f;
			}
			if (demo || e.player != 0) break;
			hud->timing_ms = e.err * 1000;
			hud->timing_t = 1;
			double a = std::fabs(e.err);
			if (e.safe) hud->timing = "SAFE", hud->timing_col = WHITE, hud->timing_ms = 0;
			else if (a < .031) hud->timing = "PERFECT", hud->timing_col = LIME;
			else if (a < .065) hud->timing = "GOOD", hud->timing_col = WHITE;
			else hud->timing = e.err < 0 ? "EARLY" : "LATE", hud->timing_col = a < .11 ? AMBER : RED;
			if (e.stretch > .6 && a < .065) hud->timing = "STRETCHED", hud->timing_col = AMBER;
			break;
		}
		case Ev::BOUNCE: {
			float v = near_vol(e.pos.z) * quiet * (float)clampd(e.speed / 9, .1, 1);
			sfx.play(Sfx::BOUNCE, v * .8f, pitch);
			if (e.speed > 3) {
				Vector3 at = gv(e.pos);
				stadium.add_mark(at, std::atan2((float)sim->ball.vel.x, (float)sim->ball.vel.z));
				if (sim->surface_id != court::HARD) {
					dust->set_position(at);
					dust->restart();
				}
			}
			if (first_margin > 8 && sim->last_hitter >= 0) {
				first_bounce = e.pos;
				land_t = film_t;
				first_margin = sim->is_serve ? court::service_margin(e.pos, sim->serve_box_sign(), -sim->players[sim->last_hitter].side) : court::singles_margin(e.pos);
			}
			break;
		}
		case Ev::NET:
			sfx.play(Sfx::NET, .8f * quiet, pitch);
			break;
		case Ev::CORD:
			sfx.play(Sfx::NET, .5f * quiet, 1.6f);
			if (!demo && sim->rally > 1) sfx.play(Sfx::OOH, .45f, pitch);
			break;
		case Ev::FENCE: sfx.play(Sfx::FENCE, .6f * quiet, pitch); break;
		case Ev::WHIFF: sfx.play(Sfx::SWISH, .8f * quiet, pitch); break;
		case Ev::FAULT:
			if (demo) break;
			hud->show_call("FAULT", e.margin > -5 ? "Out by " + String::num_int64(std::max<int64_t>(1, (int64_t)std::lround(-e.margin * 100))) + " cm" : String("Into the net"), AMBER, 1.2f);
			break;
		case Ev::LET:
			if (!demo) hud->show_call("LET", "Clipped the net: replay the serve", WHITE, 1.2f);
			break;
		case Ev::CATCH:
			if (!demo) hud->hint = "Toss caught. No penalty, try again", hud->hint_t = 2;
			break;
		case Ev::SETUP:
			if (online) { // the match does not wait for our television
				if (replay_t >= 0) end_replay();
				if (react_t > 0) react_t = 1e-4;
				replay_wait = 0;
			}
			mood[0] = mood[1] = 0;
			mark_t = mark_delay = 0;
			break;
		case Ev::POINT: on_point(e); break;
		case Ev::OVER:
			if (demo) begin(true);
			else set_screen(Screen::RESULT);
			break;
		default: break;
	}
}

void TennisGame::on_point(const Event &e) {
	points_seen++;
	bool good = e.how == How::WINNER || e.how == How::ACE;
	float heat = (float)clampd(.25 + e.rally * .05 + (good ? .25 : 0) + (e.result != Score::POINT ? .3 : 0), 0, 1);
	stadium.cheer(heat);
	float q = demo ? .25f : 1.f;
	if (heat > .72f) sfx.play(Sfx::ROAR, .85f * q);
	else sfx.play(Sfx::CLAP, (.35f + .5f * heat) * q);
	if (!good && e.rally > 3) sfx.play(Sfx::OOH, .5f * q, (float)fx.uni(.94, 1.06));
	mood[e.player] = heat > .5f ? 1.f : .4f;
	mood[1 - e.player] = -.7f;
	if (demo) return;
	if (good && e.rally > 1 && !online) slow = .45;
	bool mine = e.player == 0;
	const char *NAME[] = { "WINNER", "ACE", "OUT", "NET", "DOUBLE FAULT" };
	String call = NAME[(int)e.how], sub;
	int64_t cm = std::max<int64_t>(1, (int64_t)std::lround(-e.margin * 100));
	if (e.how == How::OUT && e.margin > -4) sub = cm < 100 ? "Out by " + String::num_int64(cm) + " cm" : "Out by " + String::num(-e.margin, 1) + " m";
	if (e.rally >= 9) sub += (sub.is_empty() ? "" : "   |   ") + String::num_int64(e.rally) + "-shot rally";
	String who = mine ? String("YOU") : String(sim->players[1].name.c_str()).to_upper();
	if (e.result == Score::GAME) sub = call + (sub.is_empty() ? "" : "   |   " + sub), call = "GAME: " + who;
	if (e.result == Score::SET) sub = call, call = "SET: " + who;
	if (e.result == Score::MATCH) sub = call, call = "MATCH: " + who;
	hud->show_call(call, sub, mine ? LIME : RED, e.result == Score::POINT ? 1.9f : 2.8f);
	// line-call close-up
	bool close_out = e.how == How::OUT && e.margin > -.10, close_in = good && first_margin >= 0 && first_margin < .07;
	if (close_out || close_in) {
		mark_at = close_out ? gv(e.pos) : gv(first_bounce);
		mark_delay = .75f;
		if (close_in) hud->show_call(call, "In by " + String::num_int64(std::max<int64_t>(1, (int64_t)std::lround(first_margin * 100))) + " cm", mine ? LIME : RED, 2.6f);
		sim->dead_time += 1.1;
		return;
	}
	if (online) { // decided inside the match, so that both screens have time for it
		if (e.show == Show::REPLAY) replay_wait = 1.25, replay_shot = fx() % 3, replay_land = gv(first_bounce);
		if (e.show == Show::CLOSEUP) react_t = 2.0, react_who = e.player;
		return;
	}
	since_replay++;
	bool big = e.result != Score::POINT;
	if (e.result == Score::MATCH || fast > 1) return;
	if (force_replay == 9) big = true;
	else if (force_replay >= 0 || (good && (e.rally >= 3 || e.how == How::ACE) && since_replay >= 3 && film_t - last_hit_t < 6)) {
		since_replay = 0;
		replay_wait = 1.25; // first the reaction, then the replay
		replay_shot = force_replay >= 0 ? force_replay : (int)fx.uni(0, 2.99);
		replay_land = gv(first_bounce);
		sim->dead_time += 1.6;
	}
	if (big && replay_wait <= 0) {
		react_t = 2.0; // a close look at whoever won the game
		react_who = e.player;
		sim->dead_time += .9;
	}
}

void TennisGame::update_world(float dt, float alpha) {
	for (int i = 0; i < 2; i++) {
		if (dt > 0) athletes[i].update(dt, sim->players[i], *sim, sim->phase == Phase::DEAD || sim->phase == Phase::OVER ? mood[i] : 0);
		const Player &p = sim->players[i];
		double hard = (p.vel - p.wish * p.speed).len();
		squeak -= dt * .5;
		if (sim->surface_id == court::HARD && sim->phase == Phase::RALLY && hard > 5.5 && p.vel.len() > 3 && squeak <= 0) {
			sfx.play(Sfx::SQUEAK, near_vol(p.pos.z) * (demo ? .2f : .7f), (float)fx.uni(.8, 1.25));
			squeak = fx.uni(.5, 1.3);
		}
	}
	Vector3 b = gv(sim->ball.pos + sim->ball.vel * (double)alpha);
	if (sim->phase == Phase::PRE_SERVE) { // the server bounces the ball while getting ready
		const Player &s = sim->players[sim->score.server];
		bounce_ball += dt;
		Vector3 hand = athletes[s.id].ball_hand();
		b = hand;
		if (s.vel.len() < .3) {
			float t = std::fmod((float)bounce_ball, .85f) / .62f;
			if (t < 1) b.y = Math::lerp(.045f, hand.y, std::fabs(1 - 2 * t) * (2 - std::fabs(1 - 2 * t)));
		}
	}
	b.y = std::max(b.y, .045f);
	ball->set_position(b);
	blob->set_visible(true);
	blob->set_position(Vector3(b.x, .012f, b.z));
	float k = 1 + b.y * .35f;
	blob->set_scale(Vector3(k, 1, k));
	if (dt > 0) {
		if (sim->ball_live && sim->ball.vel.len() > 6) tail.push_front(b);
		else if (!tail.empty()) tail.pop_back();
		while (tail.size() > 13) tail.pop_back();
	}
	if (dt > 0) {
		Vector3 w = gv(sim->ball.spin);
		float r = std::min(w.length() * dt, 1.1f);
		if (r > 1e-3f) ball_turn = (Basis(w.normalized(), r) * ball_turn).orthonormalized();
		ball->set_basis(ball_turn);
		footwork(dt);
		film_t += dt;
		film.push_back({ film_t, { athletes[0].pose, athletes[1].pose }, b, sim->ball_live });
		while (film.size() > 2 && film_t - film.front().t > 9) film.pop_front();
	}
	update_trail();
}

/// Plays minutes of tennis without drawing and measures what a viewer would call wrong: sliding feet, jerks, stretched legs.
void TennisGame::body_test() {
	struct Sum { double t = 0, slide = 0, down = 0, slide_max = 0, jerk = 0, stretch = 0, miss = 0; int jumps = 0, hits = 0, contact_n = 0, swaps = 0; double contact = 0, contact_max = 0, gap = 0, gap_max = 0, face = 0, face_max = 0, off = 0, off_t = 0, off_max = 0, inside = 0; int twitch[2] = {}; double bent[2][3] = {}; Quaternion hand[2]; };
	Sum m[2];
	BodyPose last[2];
	Vector3 lv[2][5], lb[2][2];
	bool was[2] = {}, ld[2][2] = {};
	std::map<String, int> why;
	std::map<int, int> kinds;
	std::map<int, double> faces;
	double t0 = Time::get_singleton()->get_ticks_usec();
	const int N = 60 * 240;
	double cost = 0;
	int away = 0;
	String worst;
	for (int n = 0; n < N; n++) {
		bool hit[2] = {};
		for (int k = 0; k < 2; k++) {
			sim->step();
			for (const Event &e : sim->events) if (e.kind == Ev::HIT) hit[e.player] = true;
			sim->events.clear();
		}
		if (sim->phase == Phase::OVER) begin(false);
		double c0 = Time::get_singleton()->get_ticks_usec();
		for (int k = 0; k < 2; k++) athletes[k].update(1 / 60.f, sim->players[k], *sim, 0);
		cost += Time::get_singleton()->get_ticks_usec() - c0;
		for (int k = 0; k < 2; k++) {
			const Player &p = sim->players[k];
			const BodyPose &q = athletes[k].pose;
			const Mover &f = athletes[k].feet();
			Sum &s = m[k];
			Vector3 now[5] = { q.hip, q.hand[0], q.hand[1], q.ankle[0], q.ankle[1] }, old[5] = { last[k].hip, last[k].hand[0], last[k].hand[1], last[k].ankle[0], last[k].ankle[1] };
			for (int i = 0; i < 2; i++) away += (q.hand[i] - q.hip).length() > 1.4f || !q.hand[i].is_finite(); // a hand that isn't at the end of its arm
			if (n > 2) {
				s.t += 1 / 60.;
				double gap = (athletes[k].rig.palm(p.hand > 0 ? 0 : 1) - q.racquet).length(); // is the racquet in the hand?
				s.gap += gap, s.gap_max = std::max(s.gap_max, gap);
				for (int i = 0; i < 2; i++) { // hands: at the end of what a wrist can do, turning faster than one can, inside the body, off the racquet
					const Rig &r = athletes[k].rig;
					bool other = i != (p.hand > 0 ? 0 : 1);
					Rig::Wrist w = r.wrist_now(i);
					if (w.ext > 1.0f || w.ext < -1.05f) s.bent[other][0]++;
					if (w.dev > .60f || w.dev < -.34f) s.bent[other][1]++;
					if (std::fabs(w.pron) > 1.42f) s.bent[other][2]++;
					Vector3 y = q.hand_dir[i].normalized(), x = q.hand_across[i];
					x = (x - y * x.dot(y)).normalized();
					Quaternion h = Basis(x, y, x.cross(y)).get_rotation_quaternion();
					float turn = 2 * std::acos(std::min(1.f, std::fabs(h.dot(s.hand[other])))) * 60;
					if (turn > 22 && std::fabs(athletes[k].stroke_time()) > .16f) {
						s.twitch[other]++;
						why[String(other ? "free" : "racquet") + " hand spins, stroke " + String::num_int64((int)athletes[k].swing()) + (athletes[k].swing() == Swing::NONE ? "" : athletes[k].stroke_time() < 0 ? " before" : " after") + " phase " + String::num_int64((int)sim->phase)]++;
					}
					s.hand[other] = h;
					if ((r.outside(q.hand[i], -.01f) - q.hand[i]).length() > .005f) s.inside += 1 / 60.;
					if (other && athletes[k].both_hands()) {
						Vector3 d = r.palm(i) - q.racquet;
						double g = (d - q.racquet_dir * d.dot(q.racquet_dir)).length();
						s.off += g / 60, s.off_t += 1 / 60., s.off_max = std::max(s.off_max, g);
					}
				}
				for (int j = 0; j < 5; j++) {
					Vector3 v = (now[j] - old[j]) * 60;
					float a = (v - lv[k][j]).length();
					static const float LIMIT[5] = { 3.f, 13.f, 13.f, 13.f, 13.f }; // change of speed within one frame that no muscle could make
					if (a > LIMIT[j] && !(j > 0 && j < 3 && std::fabs(athletes[k].stroke_time()) < .14f)) {
						s.jumps++;
						why[String("part ") + String::num_int64(j) + " stroke " + String::num_int64((int)athletes[k].swing()) + (f.travelling ? " run" : " stand") + (sim->phase == Phase::RALLY ? "" : " between")]++;
						if (a > 45) worst += String(" [") + String::num_int64(k) + " part " + String::num_int64(j) + " " + String::num(a, 1) + " m/s, stroke " + String::num_int64((int)athletes[k].swing()) + " at " + String::num(athletes[k].stroke_time(), 2) + (f.travelling ? " running" : " standing") + " for " + String::num(f.travel_t, 2) + " phase " + String::num_int64((int)sim->phase) + " speed " + String::num(p.vel.len(), 1) + "]";
					}
					lv[k][j] = v;
				}
				for (int i = 0; i < 2; i++) {
					if (f.down[i] && ld[k][i]) {
						Vector3 d = f.ball[i] - lb[k][i];
						double v = Vector2(d.x, d.z).length() * 60;
						s.down += 1 / 60., s.slide += v / 60, s.slide_max = std::max(s.slide_max, v);
					}
					Vector3 ball_now = q.ankle[i] + q.toe[i] * athletes[k].rig.foot_len;
					float reach = (q.ankle[i] - athletes[k].rig.hip_joint(i)).length() - (athletes[k].rig.thigh + athletes[k].rig.shin);
					if (reach > .01f) s.stretch += 1 / 60.;
					(void)ball_now;
				}
			}
			for (int i = 0; i < 2; i++) ld[k][i] = f.down[i], lb[k][i] = f.ball[i];
			if (hit[k]) {
				kinds[(int)athletes[k].swing()]++;
				Vector3 sweet = q.racquet + q.racquet_dir * .53f;
				double miss = (sweet - athletes[k].meeting()).length();
				double face = std::acos(std::min(1.f, std::fabs(q.racquet_front.normalized().z))) * 57.3; // strings looking at the net
				faces[(int)athletes[k].swing()] += face;
				s.face += face, s.face_max = std::max(s.face_max, face);
				s.hits++, s.contact += miss, s.contact_max = std::max(s.contact_max, miss);
			}
			if (f.travelling != was[k]) s.swaps++;
			was[k] = f.travelling;
			last[k] = q;
		}
	}
	for (int k = 0; k < 2; k++) {
		const Sum &s = m[k];
		UtilityFunctions::print("BODY ", k, ": feet on the ground slide ", String::num(s.slide / std::max(s.down, .1) * 100, 1), " cm/s (worst ", String::num(s.slide_max, 2), " m/s), jerks ", String::num(s.jumps / s.t * 60, 1), " a minute, legs overstretched ", String::num(s.stretch / s.t * 100, 2), " %, ", s.hits, " hits: racquet to ball ", String::num(s.contact / std::max(s.hits, 1) * 100, 1), " cm, worst ", String::num(s.contact_max * 100, 1), ", racquet off the palm ", String::num(s.gap / s.t / 60 * 100, 1), " cm, worst ", String::num(s.gap_max * 100, 1), ", stand/run changes ", String::num(s.swaps / s.t * 60, 1), " a minute");
	}
	for (int k = 0; k < 2; k++) {
		const Sum &s = m[k];
		double f = 100 / 60. / s.t;
		UtilityFunctions::print("HANDS ", k, ": strings off the net direction at contact ", String::num(s.face / std::max(s.hits, 1), 0), " degrees, worst ", String::num(s.face_max, 0), "; wrist at its limit, racquet hand ", String::num(s.bent[0][0] * f, 1), " % back/in, ", String::num(s.bent[0][1] * f, 1), " % sideways, ", String::num(s.bent[0][2] * f, 1), " % turned; free hand ", String::num(s.bent[1][0] * f, 1), ", ", String::num(s.bent[1][1] * f, 1), ", ", String::num(s.bent[1][2] * f, 1), " %; spins a minute ", String::num(s.twitch[0] / s.t * 60, 1), " and ", String::num(s.twitch[1] / s.t * 60, 1), "; inside the body ", String::num(s.inside / s.t * 100, 2), " %; second hand off the racquet ", String::num(s.off / std::max(s.off_t, .01) * 100, 1), " cm, worst ", String::num(s.off_max * 100, 1));
	}
	String ks;
	for (auto &k : kinds) ks += String::num_int64(k.first) + "x" + String::num_int64(k.second) + " (strings " + String::num(faces[k.first] / k.second, 0) + ") ";
	UtilityFunctions::print("BODY strokes ", ks, ", ", String::num(cost / N, 0), " us per frame for both, hands away from the body ", away, " times, took ", String::num((Time::get_singleton()->get_ticks_usec() - t0) / 1e6, 1), " s", worst.substr(0, 500));
	std::vector<std::pair<int, String>> top;
	for (auto &w : why) top.push_back({ w.second, w.first });
	std::sort(top.begin(), top.end(), [](auto &a, auto &b) { return a.first > b.first; });
	String t;
	for (size_t i = 0; i < top.size() && i < 14; i++) t += String::num_int64(top[i].first) + "x " + top[i].second + "; ";
	UtilityFunctions::print("BODY jerks: ", t);
	get_tree()->quit();
}

/// Films one player until the wanted stroke or run has happened, then lays its phases out side by side.
void TennisGame::run_strip(float dt) {
	const int N = 9;
	if (strip_cast.empty()) {
		const Athlete &a = athletes[strip_who];
		const Player &p = sim->players[strip_who];
		float t = strip >= 20 ? (strip_film.empty() ? 0 : strip_film.back().t + dt) : a.stroke_time();
		if (strip >= 20) { // running, waiting for the ball, between points, getting ready to serve, getting ready to return
			bool on = sim->phase == Phase::RALLY && p.vel.len() + (strip_film.empty() ? 0 : 9) > 2.0;
			if (strip == 21) on = sim->phase == Phase::RALLY && p.vel.len() < 1.5 && a.swing() == Swing::NONE;
			if (strip == 22) on = sim->phase == Phase::DEAD;
			if (strip == 23 || strip == 24) on = sim->phase == Phase::PRE_SERVE && (sim->score.server == strip_who) == (strip == 23);
			if (!on) strip_film.clear();
			else strip_film.push_back({ t, a.pose, gv(p.pos), Swing::NONE, a.feet().travelling });
			if (strip_film.empty() || t < strip_to - strip_from) return;
			strip_from = 0, strip_to = t;
		} else {
			if (t < 5 && (int)a.swing() == strip && (strip_film.empty() || t > strip_film.back().t)) strip_film.push_back({ t, a.pose, gv(p.pos), a.swing(), a.feet().travelling });
			else if (!strip_film.empty() && (strip_film.back().t < strip_to - .05f || strip_film.front().t > strip_from + .25f)) strip_film.clear();
			if (strip_film.empty() || strip_film.back().t < strip_to - .05f || strip_film.front().t > strip_from + .25f) return;
		}
		if (strip_skip-- > 0) { strip_film.clear(); return; }
		String times;
		Vector3 first = strip_film.front().at;
		for (int i = 0; i < N; i++) {
			float want = Math::lerp(strip_from, strip_to, (float)i / (N - 1));
			const Phase1 *b = &strip_film[0];
			for (const Phase1 &f : strip_film) if (std::fabs(f.t - want) < std::fabs(b->t - want)) b = &f;
			times += String::num(b->t, 2) + (b->travel ? "r " : " ");
			strip_cast.emplace_back(new Athlete());
			Athlete &c = *strip_cast.back();
			c.build(this, strip_who ? (int)hud->set.opponent : -1);
			BodyPose q = b->pose;
			Basis turn(Vector3(0, 1, 0), strip_side * 1.5708f); // 0 seen from the net, 1 from the side
			Vector3 to(strip_close ? 0 : (i - (N - 1) * .5f) * 1.35f, 0, 0);
			for (Vector3 *v : { &q.hip, &q.racquet, &q.hand[0], &q.hand[1], &q.ankle[0], &q.ankle[1] }) *v = to + turn.xform(*v - b->at);
			for (Vector3 *v : { &q.spine, &q.pelvis_up, &q.front, &q.chest_front, &q.look, &q.racquet_dir, &q.racquet_front, &q.hand_dir[0], &q.hand_dir[1], &q.hand_across[0], &q.hand_across[1], &q.elbow[0], &q.elbow[1], &q.toe[0], &q.toe[1], &q.knee[0], &q.knee[1] }) *v = turn.xform(*v);
			q.eyes = Vector3();
			c.show(q);
			if (strip_close) c.show_all(false);
		}
		UtilityFunctions::print("STRIP at ", Time::get_singleton()->get_ticks_msec() / 1000.0, " s, match time ", sim->time, ": ", times, " moved ", String::num((strip_film.back().at - first).length(), 2));
		for (Athlete &x : athletes) x.show_all(false);
		ball->set_visible(false), hud->set_visible(false);
		strip_wait = .5f;
	}
	float s = (float)sim->players[strip_who].side;
	if (strip_close) { // rows: from the front, from behind, racquet hand, other hand
		const int n = strip_shot / 4, row = strip_shot % 4;
		Athlete &c = *strip_cast[n];
		const BodyPose &q = c.pose;
		int ra = sim->players[strip_who].hand > 0 ? 0 : 1, limb = row == 2 ? ra : 1 - ra;
		Vector3 chest = q.hip + q.spine * .42f, at = row < 2 ? chest : c.rig.palm(limb);
		Vector3 out = (at - chest) * Vector3(1, 0, 1), from = row == 0 ? Vector3(.45f * s, .10f, -s) : Vector3(-.12f * s, .22f, s);
		if (row >= 2) from = (out.normalized() + Vector3(0, .25f, -s * .6f)).normalized();
		c.show_all(true);
		cam->set_position(at + from.normalized() * (row < 2 ? 3.1f : .85f));
		cam->look_at(at);
		cam->set_fov(row < 2 ? 30 : 26);
		if ((strip_wait -= dt) > 0 && ++strip_look < 7) return;
		strip_look = 0, strip_wait = .2f;
		Ref<Image> shot = get_viewport()->get_texture()->get_image();
		shot->convert(Image::FORMAT_RGB8);
		const int W = shot->get_width();
		if (strip_sheet.is_null()) strip_sheet = Image::create_empty(W * N, W * 4, false, Image::FORMAT_RGB8);
		strip_sheet->blit_rect(shot, Rect2i(0, 0, W, W), Vector2i(n * W, row * W));
		c.show_all(false);
		if (++strip_shot < N * 4) return;
		strip_sheet->save_png(shots + "/strip.png");
		get_tree()->quit();
		return;
	}
	cam->set_position(Vector3(0, 1.5f, -11.f * s));
	cam->look_at(Vector3(0, 1.10f, 0));
	cam->set_fov(15);
	strip_wait -= dt;
	if (strip_wait > 0 || shots.is_empty()) return;
	get_viewport()->get_texture()->get_image()->save_png(shots + "/strip.png");
	get_tree()->quit();
}

/// Every step sounds, leaves a mark on clay and grass, and kicks up dust.
void TennisGame::footwork(float dt) {
	if (dt <= 0) return;
	bool clay = sim->surface_id == court::CLAY, hard = sim->surface_id == court::HARD;
	for (int i = 0; i < 2; i++) {
		const Player &p = sim->players[i];
		const Mover &m = athletes[i].feet();
		float speed = (float)p.vel.len();
		bool skidding = false;
		for (int f = 0; f < 2; f++) {
			Vector3 at(m.ball[f].x, 0, m.ball[f].z);
			bool landed = m.down[f] && !foot_down[i][f];
			foot_down[i][f] = m.down[f];
			float a = std::atan2(m.toe[f].x, m.toe[f].z), dragged = (at - trod[i][f]).length();
			if (landed) {
				float loud = Math::clamp(.12f + speed * .12f, .12f, .8f) * (clay ? .75f : (hard ? 1.f : .5f));
				sfx.play(Sfx::STEP, near_vol(p.pos.z) * loud * (demo ? .4f : 1.f), (float)fx.uni(.85, 1.2));
				if (!hard && dragged > .10f) stadium.add_scuff(at, a, .16f), trod[i][f] = at;
			} else if (clay && m.down[f] && m.slid > .4f * dt && dragged > .12f) { // one long smear behind a sliding foot
				Vector3 d = at - trod[i][f];
				if (dragged < .8f) stadium.add_scuff(at - d * .5f, std::atan2(d.x, d.z), dragged + .12f);
				trod[i][f] = at;
				skid[i]->set_position(at + Vector3(0, .05f, 0));
				skidding = true;
			}
		}
		if (!skidding && !(clay && m.slid > .4f * dt)) skid[i]->set_position(gv(p.pos) + Vector3(0, .06f, 0));
		skid[i]->set_emitting((clay && m.slid > .4f * dt) || (!hard && speed > 5.2f));
	}
}

// ------------------------------------------------------------------ television

/// Sharp at `distance`, softly blurred behind.
void TennisGame::focus(float distance, float depth, float amount) {
	bool on = amount > 0 && quality > 0;
	lens->set_dof_blur_far_enabled(on);
	if (!on) return;
	lens->set_dof_blur_far_distance(distance + depth);
	lens->set_dof_blur_far_transition(depth * 1.6f);
	lens->set_dof_blur_amount(amount);
}

void TennisGame::end_replay() {
	replay_t = -1;
	replay_wait = 0;
	hud->mode = String();
	hud->fade = .7f;
	stadium.show_near_end(false);
	tail.clear();
	const Player &me = sim->players[0];
	cam_pos = Vector3((float)me.pos.x * .52f, 7.0f, 27.f), cam_look = Vector3(0, .5f, 2.5f);
	if (!online) sim->phase_t = std::max(sim->phase_t, sim->dead_time - .35);
}

void TennisGame::run_replay(float dt) {
	replay_t += dt * (replay_t > last_hit_t - .30 && replay_t < last_hit_t + .22 ? .26 : (replay_t > last_hit_t ? .80 : .60)); // slowest around the hit
	size_t k = 1;
	while (k + 1 < film.size() && film[k].t < replay_t) k++;
	if (film.size() < 3 || replay_t >= replay_end) {
		end_replay();
		return;
	}
	const Frame &a = film[k - 1], &b = film[k];
	float t = satf((float)((replay_t - a.t) / std::max(1e-6, b.t - a.t)));
	for (int i = 0; i < 2; i++) athletes[i].show(BodyPose::mix(a.pose[i], b.pose[i], t));
	Vector3 at = a.ball.lerp(b.ball, t);
	Vector3 move = at - ball->get_position();
	ball->set_position(at);
	ball->rotate_object_local(Vector3(1, 0, 0), std::min(move.length() * 6, .5f));
	blob->set_position(Vector3(at.x, .012f, at.z));
	if (move.length() > .02f && move.length() < 3) tail.push_front(at);
	else if (move.length() >= 3) tail.clear();
	while (tail.size() > 16) tail.pop_back();
	update_trail();
}

/// Trades detail for smoothness when the graphics card cannot keep up, one step at a time.
void TennisGame::tune_quality(float dt) {
	if (!auto_quality || !shots.is_empty() || selftest || profile || !DisplayServer::get_singleton()->window_is_focused()) return;
	float fps = (float)Engine::get_singleton()->get_frames_per_second();
	float gpu = (float)RenderingServer::get_singleton()->viewport_get_measured_render_time_gpu(get_viewport()->get_viewport_rid());
	slow_fps = fps > 1 && fps < 54 ? slow_fps + dt : std::max(0.f, slow_fps - dt * 2);
	// Another program may have been using the graphics card for a while, so climb back up once there is clear room.
	const float ROOM[] = { 10.3f, 9.2f, 8.5f, 0 }; // the next level costs about half as much again
	spare = fps >= 57 && gpu > .1f && gpu < ROOM[quality] ? spare + dt : 0;
	if (slow_fps > 2.5f && quality > 0) set_quality(quality - 1);
	else if (spare > 8 && quality < 3) set_quality(quality + 1);
	else return;
	UtilityFunctions::print("Graphics level ", quality, " (", fps, " fps, ", String::num(gpu, 1), " ms) after ", String::num(hud->clock, 0), " s");
	slow_fps = -2;
	spare = 0;
	save_settings();
}

/// So the next start uses the right level straight away.
void TennisGame::save_settings() {
	Ref<ConfigFile> c;
	c.instantiate();
	c->load("user://settings.cfg");
	c->set_value("player", "name", hud->set.name);
	c->set_value("player", "look", hud->set.look);
	c->set_value("graphics", "quality", quality);
	c->set_value("graphics", "auto", auto_quality);
	c->save("user://settings.cfg");
}

/// 3 = best, 0 = lightest. F9 steps through them.
void TennisGame::set_quality(int q) {
	quality = Math::clamp(q, 0, 3);
	Viewport *v = get_viewport();
	v->set_msaa_3d(quality >= 3 ? Viewport::MSAA_4X : Viewport::MSAA_DISABLED);
	v->set_screen_space_aa(quality >= 3 ? Viewport::SCREEN_SPACE_AA_DISABLED : Viewport::SCREEN_SPACE_AA_SMAA);
	const float SCALE[] = { .62f, .74f, .87f, 1.f };
	v->set_scaling_3d_mode(quality >= 3 ? Viewport::SCALING_3D_MODE_BILINEAR : Viewport::SCALING_3D_MODE_FSR);
	v->set_scaling_3d_scale(SCALE[quality]);
	stadium.set_detail(quality);
}

void TennisGame::update_trail() {
	trail_mesh->clear_surfaces();
	int n = (int)tail.size();
	if (n < 3) return;
	PackedVector3Array v;
	PackedColorArray c;
	Vector3 eye = cam->get_position();
	for (int i = 0; i < n; i++) {
		Vector3 d = tail[std::max(i - 1, 0)] - tail[std::min(i + 1, n - 1)];
		Vector3 s = d.cross(eye - tail[i]);
		s = s.length_squared() > 1e-8f ? s.normalized() : Vector3(0, 1, 0);
		float t = 1 - (float)i / (n - 1);
		v.push_back(tail[i] + s * (.040f * t));
		v.push_back(tail[i] - s * (.040f * t));
		Color k(.90f, 1.f, .45f, .42f * t * t);
		c.push_back(k);
		c.push_back(k);
	}
	Array a;
	a.resize(Mesh::ARRAY_MAX);
	a[Mesh::ARRAY_VERTEX] = v;
	a[Mesh::ARRAY_COLOR] = c;
	trail_mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLE_STRIP, a);
}

void TennisGame::update_markers(float dt) {
	bool on = hud->screen == Screen::PLAY && human && !cinema() && react_t <= 0 && !tv;
	hud->clean = cinema() || react_t > 0 || tv;
	hud->show_keys = points_seen < 6 && !film_seed;
	int assist = hud->set.assist;
	const Player &me = sim->players[0];
	bool in = on && human->incoming();
	float beat = .5f + .5f * std::sin(hud->clock * 9);

	bool land = in && assist < 2 && sim->bounces == 0 && sim->path_b1 >= 0;
	land_ring->set_visible(land);
	if (land) {
		Vector3 p = gv(sim->path[sim->path_b1]);
		p.y = .016f;
		land_ring->set_position(p);
		float s = 1 + .12f * beat;
		land_ring->set_scale(Vector3(s, 1, s));
	}

	stand_t -= dt;
	bool guide = in && assist == 0 && me.stroke == Stroke::IDLE;
	if (guide && stand_t <= 0) {
		stand_t = .12;
		Plan p = sim->plan_contact(me, me.top_speed(), me.pos.z < 8, .06, 12.8);
		guide = p.valid;
		if (p.valid) {
			Vector3 np = gv(p.stand) + Vector3(0, .014f, 0);
			stand_pos = stand_ring->is_visible() ? stand_pos.lerp(np, .5f) : np;
		}
	}
	stand_ring->set_visible(guide);
	stand_ring->set_position(stand_pos);

	bool toss = on && sim->phase == Phase::TOSS && sim->score.server == 0, prep = in && me.stroke == Stroke::PREP;
	aim_ring->set_visible(assist == 0 && (toss || prep));
	if (toss) {
		float half = (float)court::HALF_W * .5f;
		aim_ring->set_position(Vector3((float)sim->serve_box_sign() * half + (float)me.aim.x * (half - .28f), .018f, -(float)court::SERVICE + 1.0f));
	} else if (prep) {
		float y = (float)me.aim.y;
		aim_ring->set_position(Vector3((float)me.aim.x * 3.78f, .018f, -(y >= 0 ? Math::lerp(9.0f, 10.6f, y) : Math::lerp(9.0f, 5.6f, -y))));
	}

	hud->player_px = cam->unproject_position(gv(me.pos));
	hud->show_ring = assist < 2 && (prep || toss) && !me.safe;
	if (hud->show_ring) {
		hud->ring = (float)(me.ideal_t - Player::LEAD - sim->time);
		Vector3 at = toss ? ball->get_position() : (me.plan.valid ? gv(me.plan.ball) : ball->get_position());
		hud->contact_px = cam->unproject_position(at);
	}
}

void TennisGame::update_camera(float dt) {
	const Player &me = sim->players[0];
	Vector3 want, look;
	float fov = 29, rate = 5.0f;
	if (mark_delay > 0) {
		mark_delay -= dt;
		if (mark_delay <= 0) mark_t = 1.5f;
	}
	if (replay_wait > 0) {
		replay_wait -= dt;
		if (replay_wait <= 0 && film.size() > 10) {
			replay_t = std::max(film.front().t, last_hit_t - .75);
			replay_end = std::min(film.back().t, std::max(land_t, last_hit_t) + .40);
			hud->mode = "REPLAY";
			hud->fade = .8f;
			hud->call_t = 0;
			stadium.show_near_end(true);
			tail.clear();
		}
	}
	float blur = 0, depth = 3, sharp = 5;
	if (hud->screen == Screen::MENU || (hud->screen == Screen::HELP && demo)) {
		// the chosen opponent, up close
		const Player &p = sim->players[1];
		float a = .42f * std::sin(hud->clock * .13f) + .12f;
		Vector3 c = gv(p.pos) + Vector3(0, 1.02f, 0);
		want = c + Vector3(std::sin(a) * 5.4f, .28f + .10f * std::sin(hud->clock * .21f), std::cos(a) * 5.4f);
		look = c + Vector3(-.14f, 0, 0);
		fov = 30;
		rate = 9;
		sharp = 5.4f, depth = 1.0f, blur = .17f;
	} else if (replay_t >= 0) {
		Vector3 who = athletes[replay_star].pose.hip, b = ball->get_position();
		float s = (float)sim->players[replay_star].side, hit = smooth01((float)((replay_t - last_hit_t) / .35));
		if (replay_shot == 0) { // behind the hitter, low
			want = Vector3(who.x + (who.x > 0 ? -1.3f : 1.3f), 1.55f, who.z + s * 4.0f);
			look = who.lerp(replay_land + Vector3(0, .6f, 0), .35f + .25f * hit) + Vector3(0, .2f, 0);
			fov = 40, sharp = 5, depth = 16, blur = .05f;
		} else if (replay_shot == 1) { // from the side of the court
			want = Vector3(who.x > 0 ? 7.6f : -6.1f, 1.25f, who.z - s * 3.4f);
			look = (who + Vector3(0, .25f, 0)).lerp(b, .25f + .55f * hit);
			fov = 34, sharp = (who - want).length(), depth = 2.5f, blur = .10f;
		} else { // a long lens from behind the other player
			want = Vector3(Math::clamp(replay_land.x * .8f, -5.f, 5.f), 1.9f, -s * 16.5f);
			look = (who + Vector3(0, .1f, 0)).lerp(b, .15f + .45f * hit);
			fov = Math::lerp(13.f, 24.f, hit), sharp = (who - want).length(), depth = 5, blur = .09f;
		}
		rate = 14;
		if (hud->fade > .7f) cam_pos = want, cam_look = look, cam_fov = fov;
	} else if (intro_t > 0) {
		intro_t -= dt;
		float t = smooth01(1 - (float)intro_t / 3.2f);
		float z = 27;
		want = Vector3(-15, 12.5f, 2).lerp(Vector3(-9, 10, 24), t).lerp(Vector3(-9, 10, 24).lerp(Vector3((float)me.pos.x * .52f, 7, z), t), t);
		look = Vector3(4, 1, -9).lerp(Vector3((float)me.pos.x * .30f, .5f, z - 24.5f), t);
		fov = Math::lerp(46.f, 29.f, t);
		cam_pos = want, cam_look = look, cam_fov = fov;
		if (intro_t <= 0) stadium.show_near_end(false);
	} else if (react_t > 0) {
		if (react_t > 1.99f) hud->fade = .5f, stadium.show_near_end(true);
		react_t -= dt;
		const Player &p = sim->players[react_who];
		Vector3 c = gv(p.pos) + Vector3(0, 1.30f, 0);
		want = c + Vector3(1.1f + (float)react_t * .25f, -.05f, -(float)p.side * 3.4f);
		look = c + Vector3(0, .05f, 0);
		fov = 32, sharp = 3.6f, depth = 1.8f, blur = .11f;
		cam_pos = want, cam_look = look, cam_fov = fov;
		if (react_t <= 0) hud->fade = .6f, stadium.show_near_end(false), cam_pos = Vector3((float)me.pos.x * .52f, 7.0f, 27.f), cam_look = Vector3(0, .5f, 2.5f), cam_fov = 29;
	} else if (mark_t > 0) {
		mark_t -= dt;
		want = mark_at + Vector3(mark_at.x > 0 ? -.55f : .55f, .75f, 1.05f);
		look = mark_at;
		sharp = 1.3f, depth = .8f, blur = .08f;
		cam_pos = want; // hard cut
		cam_look = look;
		fov = 40;
		if (mark_t <= 0) cam_pos = Vector3((float)me.pos.x * .52f, 7.0f, 27.f), cam_look = Vector3(0, .5f, 2.5f);
	} else if (tv && !demo) {
		stadium.show_near_end(true);
		Vector3 who = gv(me.pos), b = ball->get_position(), chest = who + Vector3(0, 1.05f, 0);
		float across = Math::clamp(b.x, -5.f, 5.f);
		rate = 3.2f;
		if (tv == 1) want = Vector3(who.x * .85f + 1.1f, 1.8f, who.z + 6.2f), look = Vector3(who.x * .6f + across * .2f, .55f, who.z - 9), fov = 33, sharp = 7, depth = 30, blur = .03f;
		else if (tv == 2) want = Vector3(7.0f, 1.35f, 2.6f), look = chest + Vector3(0, .12f, -.8f), fov = 18, sharp = (chest - want).length(), depth = 14, blur = .04f;
		else if (tv == 3) want = Vector3(who.x * .35f - 1.8f, 1.5f, 1.2f), look = chest + Vector3(0, .10f, 0), fov = 16, sharp = (chest - want).length(), depth = 4, blur = .09f;
		else want = Vector3(11 * std::sin(hud->clock * .09f), 13.5f, 27), look = Vector3(0, 0, 1), fov = 40;
		if (hud->fade > .7f) cam_pos = want, cam_look = look, cam_fov = fov;
	} else {
		// a long broadcast lens keeps the far player readable
		float z = Math::clamp((float)me.pos.z + 14.5f, 22.0f, 29.5f);
		want = Vector3((float)me.pos.x * .52f, 7.0f, z);
		look = Vector3((float)me.pos.x * .30f + (float)sim->ball.pos.x * .08f * (float)sim->ball_live, .5f, z - 24.5f);
	}
	if (close) {
		const Player &p = sim->players[close > 3 ? 1 : 0];
		Vector3 c = gv(p.pos) + Vector3(0, .95f, 0);
		const Vector3 off[] = { Vector3(3.0f, .5f, .3f), Vector3(1.2f, .4f, -3.0f), Vector3(-2.4f, .6f, 2.0f), Vector3(1.2f, .4f, 3.0f) };
		want = c + off[close - 1];
		look = c;
		fov = 42;
		rate = 60;
	}
	cam_pos = cam_pos.lerp(want, damp(rate, dt));
	cam_look = cam_look.lerp(look, damp(rate, dt));
	cam_fov = mark_t > 0 ? fov : Math::lerp(cam_fov, fov, damp(4, dt));
	shake = std::max(0.0, shake - dt);
	Vector3 jig = Vector3(std::sin(hud->clock * 71), std::sin(hud->clock * 83), 0) * (float)(shake * .16);
	cam->set_fov(cam_fov);
	focus(sharp, depth, blur);
	cam->look_at_from_position(cam_pos + jig, cam_look + jig * .5f);
	const Score &s = sim->score;
	bool tense = !demo && (s.would(0, Score::SET) || s.would(1, Score::SET));
	sfx.set_murmur((demo ? .10f : .20f) * (sim->phase == Phase::RALLY || sim->phase == Phase::TOSS ? (tense ? .25f : .45f) : 1.f));
}

/// Plays matches without drawing them and lists their points: when to join, the score, shots, how it ended.
void TennisGame::run_scout() {
	for (int m = film_seed ? film_seed : 1, n = 0; n < scout; m++, n++) {
		film_seed = m;
		begin(false);
		double join = 0;
		int volleys = 0, smashes = 0, slices = 0, drops = 0; // by the near player
		float stretch = 0, kmh = 0;
		String score;
		for (Phase was = Phase::DEAD; sim->phase != Phase::OVER && sim->time < 3600; was = sim->phase) {
			sim->step();
			if (sim->phase == Phase::PRE_SERVE && was != Phase::PRE_SERVE && !sim->second_serve) {
				join = sim->time, volleys = smashes = slices = drops = 0, stretch = 0;
				const Score &c = sim->score;
				score = String::num_int64(c.games[0]) + "-" + String::num_int64(c.games[1]) + " " + c.point_text(0).c_str() + ":" + c.point_text(1).c_str();
			}
			for (const Event &e : sim->events) {
				if (e.kind == Ev::HIT && !e.player) volleys += e.volley, smashes += e.smash, slices += e.shot == Shot::SLICE, drops += e.shot == Shot::DROP, stretch = std::max(stretch, (float)e.stretch), kmh = (float)e.kmh;
				if (e.kind == Ev::POINT) UtilityFunctions::print("PT ", m, " ", String::num(join, 1), " ", String::num(sim->time - join, 1), " rally ", e.rally, " by ", e.player, " how ", (int)e.how, " kmh ", String::num(kmh, 0), " volleys ", volleys, " smashes ", smashes, " slices ", slices, " drops ", drops, " stretch ", String::num(stretch, 1), " result ", (int)e.result, " score ", score);
			}
			sim->events.clear();
		}
	}
	get_tree()->quit();
}

/// The menu as a visitor would try it: every opponent, every court, then into the match.
void TennisGame::run_tour() {
	static const float WHEN[] = { 2.6f, 3.9f, 5.2f, 6.5f, 7.8f, 8.7f, 9.6f, 10.5f, 11.4f };
	static const int WHAT[] = { 200, 200, 200, 200, 202, 202, 202, 203, 6 };
	int i = (int)tour;
	if (i < 9 && hud->clock > WHEN[i]) activate(WHAT[i]), tour++;
}

/// Short, contextual tips: the controls at first, then what the opponent has noticed about you.
void TennisGame::coach(float dt) {
	if (film_seed) return;
	if (hud->set.assist < 2 && points_seen < 3 && hud->hint_t <= .2f) {
		String k = hud->gamepad ? String("A") : Hud::key_name(KEY_J);
		if (sim->phase == Phase::PRE_SERVE && sim->score.server == 0) hud->hint = "Hold " + k + " to toss, let go when the rings meet. Left and right to aim", hud->hint_t = .4f;
		else if (sim->phase == Phase::PRE_SERVE) hud->hint = "Get ready to return: move, then hold " + k + " and let go as the ball arrives", hud->hint_t = .4f;
		else if (human->incoming() && hud->set.assist == 0) hud->hint = "Run to the green ring, hold " + k + ", let go when the rings meet", hud->hint_t = .4f;
	}
	if (!ai) return;
	hint_wait -= dt;
	double h = ai->habit();
	if (hint_wait <= 0 && points_seen >= 4 && sim->phase == Phase::PRE_SERVE && ai->reads > 14 && std::fabs(h) > .40) {
		bool from_right = sim->players[0].pos.x > 0, line = from_right == (h > 0);
		String n = String(sim->players[1].name.c_str()).get_slice(" ", 1);
		hud->hint = n + " is leaning towards your " + (line ? "down-the-line" : "cross-court") + " shots. Go the other way";
		hud->hint_t = 4;
		hint_wait = 40;
	}
}

/// Developer tool: switches parts of the picture off one at a time and prints what each one costs.
void TennisGame::run_profile(double dt) {
	static const char *NAMES[] = { "warm up", "everything", "no crowd", "no seats", "no officials", "no steps/rails", "no msaa", "no ssao", "no sun shadow", "no glow", "no players", "half pixels", "quality 3", "quality 2", "quality 1", "quality 0" };
	const int N = 16;
	shots = ""; // taking pictures would end the run early
	RenderingServer *rs = RenderingServer::get_singleton();
	RID vp = get_viewport()->get_viewport_rid();
	auto apply = [&](int k) {
		for (const char *n : { "crowd", "seats", "official", "steps" }) stadium.toggle(n, true);
		if (k >= 2 && k <= 5) stadium.toggle(k == 2 ? "crowd" : (k == 3 ? "seats" : (k == 4 ? "official" : "steps")), false);
		set_quality(k >= 12 ? 15 - k : 3);
		if (k == 6) get_viewport()->set_msaa_3d(Viewport::MSAA_DISABLED);
		for (const char *n : { "shadow", "glow" }) stadium.toggle(n, true);
		if (k >= 7 && k <= 9) stadium.toggle(k == 7 ? "ssao" : (k == 8 ? "shadow" : "glow"), false);
		for (Athlete &a : athletes) a.rig.root->set_visible(k != 10);
		if (k == 11) get_viewport()->set_scaling_3d_scale(.7f);
	};
	bool first = prof_first;
	if (prof_first && prof_t == 0) apply(profile - 1);
	prof_t += dt;
	if (prof_t > (first ? 2.2 : .8)) prof_n++, prof_cpu += rs->viewport_get_measured_render_time_cpu(vp) + rs->get_frame_setup_time_cpu(), prof_gpu += rs->viewport_get_measured_render_time_gpu(vp), prof_dt += dt;
	if (prof_t < (first ? 5 : 2.6)) return;
	UtilityFunctions::print("profile ", String(NAMES[profile - 1]).rpad(18), " frame ", String::num(prof_dt / prof_n * 1000, 1), " ms, gpu ", String::num(prof_gpu / prof_n, 1), ", render cpu ", String::num(prof_cpu / prof_n, 1), ", triangles ", (int64_t)rs->get_rendering_info(RenderingServer::RENDERING_INFO_TOTAL_PRIMITIVES_IN_FRAME) / 1000, "k, draws ", (int64_t)rs->get_rendering_info(RenderingServer::RENDERING_INFO_TOTAL_DRAW_CALLS_IN_FRAME));
	prof_t = prof_cpu = prof_gpu = prof_dt = prof_n = 0;
	prof_first = false;
	if (++profile > N) { get_tree()->quit(); return; }
	apply(profile - 1);
}
