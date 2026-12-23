#include "stadium.h"
#include "physics.h"
#include <godot_cpp/classes/box_mesh.hpp>
#include <godot_cpp/classes/cylinder_mesh.hpp>
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/quad_mesh.hpp>
#include <godot_cpp/classes/rendering_server.hpp>
#include <godot_cpp/classes/sky.hpp>
#include <godot_cpp/classes/world_environment.hpp>
#include <random>

struct Theme { Color inner, outer, wall, trim, seat; };
static const Theme THEMES[3] = {
	{ Color(.045f, .155f, .42f), Color(.025f, .20f, .205f), Color(.012f, .040f, .11f), Color(.05f, .38f, .75f), Color(.020f, .075f, .19f) },
	{ Color(.400f, .212f, .128f), Color(.345f, .176f, .103f), Color(.018f, .085f, .050f), Color(.72f, .46f, .12f), Color(.030f, .115f, .065f) },
	{ Color(.115f, .245f, .038f), Color(.090f, .205f, .034f), Color(.018f, .060f, .034f), Color(.26f, .085f, .36f), Color(.028f, .095f, .050f) },
};
struct Light { const char *sky; Color sun; Vector3 sun_rot; float sun_energy, sky_energy, ambient, exposure, sky_turn, glow, saturation; };
static const Light LIGHTS[3] = {
	{ "sky_day", Color(1, .95f, .87f), Vector3(-47, 128, 0), 2.7f, 1.0f, 1.25f, 1.45f, 0, .30f, 1.14f },
	{ "sky_sunset", Color(1, .66f, .38f), Vector3(-21, 122, 0), 2.7f, .85f, .62f, 1.32f, 0, .32f, 1.06f },
	{ "sky_night", Color(.55f, .65f, 1.f), Vector3(-60, 40, 0), 0.f, .10f, .55f, 1.35f, 0, .55f, 1.12f },
};
static const float BX = (float)court::FENCE_X + .4f, BZ = (float)court::FENCE_Z + .4f, STEP = .85f, RISE = .47f, BASE = 1.35f;
constexpr int ROWS = 19, DECK = 10; // rows before the upper deck starts

static Ref<BoxMesh> box(Vector3 size) {
	Ref<BoxMesh> b;
	b.instantiate();
	b->set_size(size);
	return b;
}
static Ref<CylinderMesh> cyl(float r, float h, int seg = 14) {
	Ref<CylinderMesh> c;
	c.instantiate();
	c->set_top_radius(r);
	c->set_bottom_radius(r);
	c->set_height(h);
	c->set_radial_segments(seg);
	return c;
}
/// Box between two corners, with hard edges.
static void slab(MeshBuilder &b, Vector3 a, Vector3 c, Color col = Color(1, 1, 1)) { b.box(a.min(c), a.max(c), col); }
static MeshInstance3D *flat(MeshInstance3D *m) {
	m->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	return m;
}

void Stadium::build(Node3D *p) {
	root = p;
	near_end = memnew(Node3D);
	p->add_child(near_end);
	near_end->set_visible(false);
	Ref<PlaneMesh> pm;
	pm.instantiate();
	pm->set_size(Vector2(60, 90));
	court_mat = shader_mat("res://shaders/court.gdshader");
	add_mesh(p, pm, court_mat);

	letters = Painter::make(p, Vector2i(1024, 256), false, [](Painter *c) {
		c->draw_rect(Rect2(0, 0, 1024, 256), Color(0, 0, 0));
		c->text(Vector2(512, 120), "BASELINE OPEN", 176, Color(1, 1, 1), 1);
	});
	court_mat->set_shader_parameter("lettering", letters->texture());
	scuffs = Painter::make(p, Vector2i(1024, 2048), true, [this](Painter *c) {
		for (const Scuff &s : fresh) {
			Vector2 at((s.p.x / 20 + .5f) * 1024, (s.p.z / 40 + .5f) * 2048);
			c->draw_set_transform(at, -s.angle, Vector2(1, 1));
			float l = s.len * 51.2f; // canvas pixels per metre
			// red darkens the groove, green lifts the loose clay beside it
			for (int k = 0; k < 4; k++) c->draw_rect(Rect2(-2.6f + k * 1.1f, -l / 2 + k * .8f, 1.6f, l * (1 - .12f * k)), Color(.65f, 0, 0, .30f));
			c->draw_rect(Rect2(-4.6f, -l / 2, 1.8f, l), Color(0, .8f, 0, .32f));
			c->draw_rect(Rect2(2.8f, -l / 2, 1.8f, l), Color(0, .8f, 0, .32f));
			c->draw_rect(Rect2(-4.0f, l / 2 - 1, 8.0f, 4.f), Color(0, .9f, 0, .5f));
		}
		fresh.clear();
	});
	court_mat->set_shader_parameter("scuffs", scuffs->texture());

	wall = mat(Color(1, 1, 1), .7f);
	wall_trim = mat(Color(1, 1, 1), .5f);
	seat = mat(Color(1, 1, 1), .55f);
	concrete = mat(Color(.19f, .195f, .205f), .9f);
	concrete->set_flag(BaseMaterial3D::FLAG_ALBEDO_FROM_VERTEX_COLOR, true);
	steel = mat(Color(.42f, .44f, .47f), .38f, .75f);
	lamp = mat(Color(1, 1, 1), .5f);
	lamp->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
	glow = mat(Color(.05f, .04f, .03f), .8f);
	glow->set_feature(BaseMaterial3D::FEATURE_EMISSION, true);
	glow->set_emission(Color(1.f, .70f, .38f));
	build_net();
	log_time("net");
	build_stands();
	log_time("stands");
	build_roof();
	build_screens();
	build_furniture();
	log_time("screens");
	build_officials();
	log_time("officials");

	sun = memnew(DirectionalLight3D);
	sun->set_shadow(true);
	sun->set_param(Light3D::PARAM_SHADOW_MAX_DISTANCE, 70);
	sun->set_param(Light3D::PARAM_SHADOW_NORMAL_BIAS, 1.0);
	sun->set_shadow_mode(DirectionalLight3D::SHADOW_PARALLEL_2_SPLITS);
	sun->set_param(Light3D::PARAM_SHADOW_SPLIT_1_OFFSET, .42);
	sun->set_blend_splits(true);
	sun->set_param(Light3D::PARAM_SHADOW_BLUR, 1.6);
	p->add_child(sun);
	for (int i = 0; i < 4; i++) { // floodlights on the roof edge
		SpotLight3D *s = memnew(SpotLight3D);
		Vector3 at((i & 1 ? 1.f : -1.f) * 15.5f, 17.5f, (i & 2 ? 1.f : -1.f) * 15.f);
		p->add_child(s);
		s->look_at_from_position(at, Vector3(at.x * -.10f, 0, at.z * .22f));
		s->set_param(Light3D::PARAM_RANGE, 60);
		s->set_param(Light3D::PARAM_SPOT_ANGLE, 52);
		s->set_param(Light3D::PARAM_SPOT_ATTENUATION, .6);
		s->set_param(Light3D::PARAM_ATTENUATION, .55);
		s->set_param(Light3D::PARAM_SHADOW_BLUR, 1.5);
		s->set_param(Light3D::PARAM_SHADOW_NORMAL_BIAS, 1.4);
		s->set_color(Color(.93f, .96f, 1.f));
		s->set_shadow(true);
		flood[i] = s;
	}
	p->get_viewport()->set_positional_shadow_atlas_size(4096);
	for (int i = 0; i < 4; i++) p->get_viewport()->set_positional_shadow_atlas_quadrant_subdiv(i, Viewport::SHADOW_ATLAS_QUADRANT_SUBDIV_1);

	sky.instantiate();
	Ref<Sky> s;
	s.instantiate();
	s->set_material(sky);
	env.instantiate();
	env->set_background(Environment::BG_SKY);
	env->set_sky(s);
	env->set_ambient_source(Environment::AMBIENT_SOURCE_SKY);
	env->set_tonemapper(Environment::TONE_MAPPER_AGX);
	env->set_ssao_enabled(true);
	env->set_ssao_radius(1.2);
	env->set_ssao_intensity(2.2);
	env->set_glow_enabled(true);
	env->set_glow_bloom(.03);
	env->set_adjustment_enabled(true);
	WorldEnvironment *we = memnew(WorldEnvironment);
	we->set_environment(env);
	p->add_child(we);
	log_time("light");
}

void Stadium::set_scene(int id, Daytime when) {
	kind = id;
	time = when;
	const Theme &t = THEMES[id];
	const Light &l = LIGHTS[(int)when];
	court_mat->set_shader_parameter("inner", t.inner);
	court_mat->set_shader_parameter("outer", t.outer);
	court_mat->set_shader_parameter("kind", id);
	const char *D[] = { "res://textures/court_hard.png", "res://textures/court_clay.png", "res://textures/court_grass.png" };
	court_mat->set_shader_parameter("detail", ResourceLoader::get_singleton()->load(D[id]));
	wall->set_albedo(t.wall);
	wall_trim->set_albedo(t.trim);
	seat->set_albedo(t.seat);

	bool night = when == Daytime::NIGHT;
	sky->set_panorama(ResourceLoader::get_singleton()->load(String("res://textures/") + l.sky + ".hdr"));
	sky->set_energy_multiplier(l.sky_energy);
	env->set_sky_rotation(Vector3(0, l.sky_turn, 0));
	env->set_ambient_light_energy(l.ambient);
	env->set_tonemap_exposure(l.exposure);
	env->set_glow_intensity(l.glow);
	env->set_adjustment_saturation(l.saturation);
	env->set_adjustment_contrast(1.10);
	if (night) { // indoors-like light: what the floodlights bounce around the bowl
		env->set_ambient_source(Environment::AMBIENT_SOURCE_COLOR);
		env->set_ambient_light_color(Color(.30f, .36f, .52f));
	} else {
		env->set_ambient_source(Environment::AMBIENT_SOURCE_SKY);
	}
	sun->set_visible(!night);
	sun->set_color(l.sun);
	sun->set_param(Light3D::PARAM_ENERGY, l.sun_energy);
	sun->set_rotation_degrees(l.sun_rot);
	for (SpotLight3D *f : flood) {
		f->set_visible(night);
		f->set_param(Light3D::PARAM_ENERGY, 5.2);
		f->set_param(Light3D::PARAM_SPECULAR, .22); // or the hard court turns grey with glare
	}
	lamp->set_emission(Color(.95f, .97f, 1.f));
	lamp->set_emission_energy_multiplier(night ? 14.f : (when == Daytime::SUNSET ? 3.f : .4f));
	glow->set_emission_energy_multiplier(night ? 1.5f : (when == Daytime::SUNSET ? .6f : .06f));
	for (auto &b : board_mat) b->set_shader_parameter("power", night ? .55f : (when == Daytime::SUNSET ? .60f : .85f));
	screen_mat->set_shader_parameter("power", night ? 1.0f : 1.4f);
	crowd.material->set_shader_parameter("flashes", night ? 1.f : (when == Daytime::SUNSET ? .4f : 0.f));
	ads->refresh();
	clear_marks();
}

void Stadium::clear_marks() {
	marks.clear();
	for (int i = 0; i < 12; i++) marks.push_back(Vector4());
	court_mat->set_shader_parameter("marks", marks);
	fresh.clear();
	scuffs->wipe();
}

void Stadium::add_mark(Vector3 pos, float angle) {
	marks[next_mark] = Vector4(pos.x, pos.z, angle, kind == 1 ? .85f : .35f);
	next_mark = (next_mark + 1) % 12;
	court_mat->set_shader_parameter("marks", marks);
}

void Stadium::add_scuff(Vector3 pos, float angle, float len) {
	if (kind == 0) return;
	fresh.push_back({ pos, angle, len });
	scuffs->view->set_clear_mode(SubViewport::CLEAR_MODE_NEVER);
	scuffs->refresh();
}

void Stadium::show_near_end(bool on) { near_end->set_visible(on); }

void Stadium::set_detail(int level) {
	RenderingServer *rs = RenderingServer::get_singleton();
	env->set_ssao_enabled(level >= 2);
	rs->environment_set_ssao_quality(level >= 3 ? RenderingServer::ENV_SSAO_QUALITY_MEDIUM : RenderingServer::ENV_SSAO_QUALITY_VERY_LOW, true, .5, 2, 60, 120);
	rs->directional_soft_shadow_filter_set_quality(level >= 3 ? RenderingServer::SHADOW_QUALITY_SOFT_MEDIUM : (level >= 1 ? RenderingServer::SHADOW_QUALITY_SOFT_LOW : RenderingServer::SHADOW_QUALITY_SOFT_VERY_LOW));
	rs->positional_soft_shadow_filter_set_quality(level >= 3 ? RenderingServer::SHADOW_QUALITY_SOFT_MEDIUM : RenderingServer::SHADOW_QUALITY_SOFT_LOW);
	rs->directional_shadow_atlas_set_size(level >= 2 ? 4096 : 2048, true);
	rs->sub_surface_scattering_set_quality(level >= 3 ? RenderingServer::SUB_SURFACE_SCATTERING_QUALITY_MEDIUM : (level >= 1 ? RenderingServer::SUB_SURFACE_SCATTERING_QUALITY_LOW : RenderingServer::SUB_SURFACE_SCATTERING_QUALITY_DISABLED));
	rs->environment_glow_set_use_bicubic_upscale(level >= 3);
	sun->set_param(Light3D::PARAM_SHADOW_BLUR, level >= 2 ? 1.6f : .7f); // a wide blur turns grainy with few samples
	for (Light3D *l : flood) l->set_shadow_caster_mask(level >= 2 ? 3 : 1); // officials are on layer 2: their floodlight shadows go first
}

void Stadium::toggle(const String &part, bool on) {
	if (part == "ssao") env->set_ssao_enabled(on);
	else if (part == "glow") env->set_glow_enabled(on);
	else if (part == "shadow") sun->set_shadow(on);
	else if (part == "official") for (Official &o : officials) o.rig.root->set_visible(on);
	else {
		for (Node3D *n : { root, near_end })
			for (int i = 0; i < n->get_child_count(); i++) {
				GeometryInstance3D *g = Object::cast_to<GeometryInstance3D>(n->get_child(i));
				if (!g) continue;
				Ref<Material> m = g->get_material_override();
				if ((part == "crowd" && m == crowd.material) || (part == "seats" && m == seat) || (part == "steps" && (m == concrete || m == steel))) g->set_visible(on);
			}
	}
}

void Stadium::update(float dt, const Sim &sim, double kmh) {
	clock += dt;
	target = std::max(0.f, target - dt * .45f);
	excite = Math::lerp(excite, std::min(target, 1.f), damp(target > excite ? 7 : 2.5f, dt));
	crowd.material->set_shader_parameter("excite", excite);
	// the big screen repaints only when something changed
	match = &sim;
	serve_speed = kmh;
	String now = String::num_int64((int64_t)kmh) + sim.players[0].name.c_str() + sim.players[1].name.c_str() + String::num_int64(sim.score.server) + sim.score.situation().c_str();
	for (int i = 0; i < 2; i++) now += String(sim.score.point_text(i).c_str()) + "," + String::num_int64(sim.score.games[i]) + "," + String::num_int64((int64_t)sim.score.history.size());
	if (now != shown) shown = now, screen->refresh();
	for (int i = 0; i < 2; i++) { // adverts change every few seconds, all together
		float t = std::fmod(clock, 14.f) / 14.f, slot = std::floor(clock / 14.f), slide = smooth01((t - .94f) / .06f);
		board_mat[i]->set_shader_parameter("window", Vector4((slot + slide + i * 2) * .25f, 0, i == 0 ? 2.f : 1.0f, 1));
	}
	// officials and ball kids follow the ball
	Vector3 b = gv(sim.ball.pos);
	bool live = sim.phase == Phase::RALLY || sim.phase == Phase::TOSS;
	for (Official &o : officials) {
		BodyPose p = o.pose;
		Vector3 eye = o.pos + Vector3(0, 1.5f, 0), to = live ? (b - eye).normalized() : (o.front - Vector3(0, .12f, 0)).normalized();
		if (to.dot(o.front) < .1f) to = (to + o.front * .8f).normalized();
		o.pose.look = o.pose.look.lerp(to, damp(9, dt)).normalized();
		p.look = o.pose.look;
		p.eyes = live ? b : Vector3();
		p.spine = (p.spine + Vector3(std::sin(clock * .7f + o.phase), 0, std::sin(clock * .9f + o.phase * 2)) * .012f).normalized();
		o.rig.solve(p);
		o.rig.apply();
	}
}

// ------------------------------------------------------------------ building

void Stadium::build_net() {
	const int N = 48;
	const float X = (float)court::POST_X;
	PackedVector3Array v, n;
	PackedVector2Array uv;
	PackedInt32Array idx;
	MeshBuilder tape;
	for (int i = 0; i <= N; i++) {
		float x = Math::lerp(-X, X, (float)i / N), h = (float)court::net_height(x);
		v.push_back(Vector3(x, 0.01f, 0));
		v.push_back(Vector3(x, h - .02f, 0));
		uv.push_back(Vector2(x, 0));
		uv.push_back(Vector2(x, h - .02f));
		n.push_back(Vector3(0, 0, 1));
		n.push_back(Vector3(0, 0, 1));
		if (i < N) {
			int b = i * 2;
			for (int k : { b, b + 1, b + 2, b + 2, b + 1, b + 3 }) idx.push_back(k);
			float x2 = Math::lerp(-X, X, (i + 1.f) / N), h2 = (float)court::net_height(x2);
			for (float s : { 1.f, -1.f }) {
				int a = tape.add(Vector3(x, h - .065f, s * .012f)), c = tape.add(Vector3(x2, h2 - .065f, s * .012f));
				int d = tape.add(Vector3(x2, h2, s * .012f)), e = tape.add(Vector3(x, h, s * .012f));
				if (s > 0) tape.quad(a, c, d, e);
				else tape.quad(c, a, e, d);
			}
			int a = tape.add(Vector3(x, h, .012f)), c = tape.add(Vector3(x2, h2, .012f)), d = tape.add(Vector3(x2, h2, -.012f)), e = tape.add(Vector3(x, h, -.012f));
			tape.quad(a, c, d, e);
		}
	}
	Array arr;
	arr.resize(Mesh::ARRAY_MAX);
	arr[Mesh::ARRAY_VERTEX] = v;
	arr[Mesh::ARRAY_NORMAL] = n;
	arr[Mesh::ARRAY_TEX_UV] = uv;
	arr[Mesh::ARRAY_INDEX] = idx;
	Ref<ArrayMesh> m;
	m.instantiate();
	m->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, arr);
	add_mesh(root, m, shader_mat("res://shaders/net.gdshader"));
	Ref<StandardMaterial3D> white = mat(Color(.80f, .80f, .80f), .8f), post = mat(Color(.03f, .035f, .04f), .35f, .5f);
	add_mesh(root, tape.build(), white);
	add_mesh(root, box(Vector3(.05f, .90f, .030f)), white, Vector3(0, .45f, 0));
	for (float s : { -1.f, 1.f }) {
		add_mesh(root, cyl(.045f, 1.10f), post, Vector3(s * X, .55f, 0));
		add_mesh(root, cyl(.050f, .02f), white, Vector3(s * X, 1.11f, 0));
	}
}

/// One block of seating: steps, stairs with rails, seats, and the people in them.
void Stadium::tier(Node3D *to, Vector3 origin, Vector3 out, Vector3 along, float len, float fill, unsigned seed) {
	std::mt19937 g(seed);
	auto u = [&](float a, float b) { return a + (b - a) * std::uniform_real_distribution<float>(0, 1)(g); };
	const float yaw = std::atan2(-out.x, -out.z), half = len / 2, BLOCK = 8.4f, AISLE = 1.15f;
	MeshBuilder steps, rails;
	std::vector<Transform3D> chairs;
	auto P = [&](float o, float y, float t) { return origin + out * o + Vector3(0, y, 0) + along * t; };
	auto aisle = [&](float t) { return std::fmod(t + half + 200 * BLOCK + BLOCK / 2, BLOCK) < AISLE; };
	const Color tread(.62f, .63f, .66f), dark(.36f, .37f, .40f), stair(1.15f, 1.15f, 1.12f), edge(1.9f, 1.55f, .35f);
	for (int r = 0; r < ROWS; r++) {
		bool up = r >= DECK;
		float y = BASE + r * RISE + (up ? 1.9f : 0), d = r * STEP + (up ? 1.5f : 0);
		slab(steps, P(d, y - RISE - (r == DECK ? 1.9f : .1f), -half), P(d + STEP, y, half), r == DECK ? dark : tread);
		slab(steps, P(d + STEP - .02f, y - .5f, -half), P(d + STEP + .02f, y, half), dark);
		for (float t = -half; t < half - .05f; t += .05f) {
			if (aisle(t) && !aisle(t - .05f)) {
				float e = std::min(t + AISLE, half);
				slab(steps, P(d - .02f, y + .001f, t), P(d + STEP * .5f, y + RISE * .5f, e), stair);
				slab(steps, P(d - .025f, y + RISE * .5f - .03f, t), P(d + .04f, y + RISE * .5f + .004f, e), edge);
				slab(steps, P(d + STEP * .5f - .01f, y + RISE - .035f, t), P(d + STEP * .5f + .05f, y + RISE * .5f + .004f, e), stair);
			}
		}
		for (float t = -half + .35f; t < half - .3f; t += .56f) {
			if (aisle(t - .20f) || aisle(t + .20f)) continue;
			Basis b(Vector3(0, 1, 0), yaw);
			chairs.push_back(Transform3D(b, P(d + STEP * .62f, y, t)));
			if (u(0, 1) > fill) continue;
			Vector3 pos = P(d + STEP * .50f, y - .06f, t + u(-.05f, .05f));
			Basis q = Basis(Vector3(0, 1, 0), yaw + u(-.22f, .22f)).scaled(Vector3(1, 1, 1) * u(.92f, 1.04f));
			seats.push_back({ Transform3D(q, pos), Vector2(pos.x, pos.z * .8f).length() * (r < 2 && std::fabs(pos.x) < 10 ? .85f : 1.f) }); // the front rows are seen in close-ups
		}
	}
	// front rail, deck rail and stair rails
	auto rod = [&](Vector3 a, Vector3 b, float r) {
		Vector3 d = (b - a).normalized(), x = std::fabs(d.y) > .9f ? Vector3(1, 0, 0) : Vector3(0, 1, 0).cross(d).normalized(), z = d.cross(x);
		int f = (int)rails.v.size();
		for (int e = 0; e < 2; e++)
			for (int k = 0; k < 6; k++) rails.add((e ? b : a) + x * (std::cos(k * 1.0472f) * r) + z * (std::sin(k * 1.0472f) * r));
		for (int k = 0; k < 6; k++) rails.quad(f + k, f + (k + 1) % 6, f + 6 + (k + 1) % 6, f + 6 + k);
	};
	float dy = BASE + DECK * RISE + 1.9f, dd = DECK * STEP + 1.5f;
	for (float h : { .55f, .95f }) rod(P(dd, dy + h, -half), P(dd, dy + h, half), .02f);
	for (float t = -half; t <= half; t += 2.1f) rod(P(dd, dy, t), P(dd, dy + .95f, t), .02f);
	for (float t = -half; t < half - .05f; t += .05f)
		if (aisle(t) && !aisle(t - .05f)) {
			float m = t + AISLE / 2;
			rod(P(.6f, BASE + .5f + .9f, m), P((DECK - 1) * STEP, BASE + (DECK - 1) * RISE + 1.35f, m), .022f);
			for (int r = 1; r < DECK; r += 2) rod(P(r * STEP, BASE + r * RISE + .2f, m), P(r * STEP, BASE + r * RISE + 1.38f, m), .018f);
		}
	flat(add_mesh(to, steps.build(), concrete));
	flat(add_mesh(to, rails.build(), steel));
	// the concourse between the decks, with lit doorways
	for (float t = -half + BLOCK * .5f; t < half; t += BLOCK) flat(add_mesh(to, box(Vector3(std::fabs(along.x) * 1.7f + std::fabs(out.x) * .06f, 1.65f, std::fabs(along.z) * 1.7f + std::fabs(out.z) * .06f)), glow, P(dd - .02f, dy - 1.35f, t)));

	MeshBuilder cb; // one plastic seat
	loft_into(cb, { { 0, .20f, .19f, 0, .02f }, { .035f, .22f, .21f, 0, .02f }, { .05f, .20f, .19f, 0, .02f } }, 8, Color(1, 1, 1), Transform3D(Basis(), Vector3(0, .40f, 0)));
	cb.box(Vector3(-.21f, .42f, -.21f), Vector3(.21f, .82f, -.17f));
	cb.box(Vector3(-.03f, 0, -.16f), Vector3(.03f, .41f, -.10f));
	Ref<MultiMesh> mm;
	mm.instantiate();
	mm->set_transform_format(MultiMesh::TRANSFORM_3D);
	mm->set_mesh(cb.build());
	mm->set_instance_count((int)chairs.size());
	for (int i = 0; i < (int)chairs.size(); i++) mm->set_instance_transform(i, chairs[i]);
	MultiMeshInstance3D *mi = memnew(MultiMeshInstance3D);
	mi->set_multimesh(mm);
	mi->set_material_override(seat);
	mi->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	to->add_child(mi);
}

void Stadium::build_stands() {
	const float H = 1.25f;
	// perimeter walls
	for (float s : { -1.f, 1.f }) {
		Node3D *to = s > 0 ? near_end : root;
		add_mesh(to, box(Vector3(BX * 2 + .6f, H, .3f)), wall, Vector3(0, H / 2, s * (BZ + .15f)));
		add_mesh(to, box(Vector3(BX * 2 + .6f, .07f, .36f)), wall_trim, Vector3(0, H + .03f, s * (BZ + .15f)));
		add_mesh(root, box(Vector3(.3f, H, BZ * 2 + 4)), wall, Vector3(s * (BX + .15f), H / 2, 2));
		add_mesh(root, box(Vector3(.36f, .07f, BZ * 2 + 4)), wall_trim, Vector3(s * (BX + .15f), H + .03f, 2));
	}
	const Vector3 X(1, 0, 0), Z(0, 0, 1);
	tier(root, Vector3(0, 0, -BZ - .3f), -Z, X, BX * 2 + 1, .94f, 1);
	for (float s : { -1.f, 1.f }) {
		tier(root, Vector3(s * (BX + .3f), 0, 1), X * s, Z, 40, .93f, 2 + (s > 0));
		tier(root, Vector3(s * (BX + 9.1f), 0, -BZ - .3f), -Z, X, 17, .90f, 4 + (s > 0)); // corners
		tier(near_end, Vector3(s * (BX + 9.1f), 0, BZ + 2.5f), Z, X, 17, .90f, 6 + (s > 0));
	}
	size_t split = seats.size();
	tier(near_end, Vector3(0, 0, BZ + .3f), Z, X, BX * 2 + 1, .92f, 9);
	std::vector<Seat> close(seats.begin() + (long)split, seats.end());
	seats.resize(split);
	crowd.build(root, seats);
	Ref<ShaderMaterial> keep = crowd.material;
	Crowd second;
	second.build(near_end, close);
	for (int i = 0; i < near_end->get_child_count(); i++) { // one material, so the whole bowl reacts together
		MultiMeshInstance3D *mi = Object::cast_to<MultiMeshInstance3D>(near_end->get_child(i));
		if (mi && mi->get_material_override() == second.material) mi->set_material_override(keep);
	}
}

/// A ring roof on trusses, with the floodlights along its inner edge.
void Stadium::build_roof() {
	const float IX = BX + 8.5f, IZ = BZ + 8.5f, OX = BX + 21, OZ = BZ + 21, Y = 17.2f;
	MeshBuilder r, t, l;
	for (float s : { -1.f, 1.f }) {
		slab(r, Vector3(s * IX, Y, -OZ), Vector3(s * OX, Y + .5f, OZ));
		slab(r, Vector3(-IX, Y, s * IZ), Vector3(IX, Y + .5f, s * OZ));
		slab(l, Vector3(s * (IX - .15f), Y - .55f, -IZ), Vector3(s * (IX + .15f), Y - .15f, IZ));
		slab(l, Vector3(-IX, Y - .55f, s * (IZ - .15f)), Vector3(IX, Y - .15f, s * (IZ + .15f)));
		for (float z = -IZ; z <= IZ + .1f; z += IZ / 4) slab(t, Vector3(s * IX, Y - .9f, z - .12f), Vector3(s * OX, Y, z + .12f)), slab(t, Vector3(s * (OX - 1), 0, z - .3f), Vector3(s * (OX - .4f), Y, z + .3f));
		for (float x = -IX; x <= IX + .1f; x += IX / 3) slab(t, Vector3(x - .12f, Y - .9f, s * IZ), Vector3(x + .12f, Y, s * OZ)), slab(t, Vector3(x - .3f, 0, s * (OZ - 1)), Vector3(x + .3f, Y, s * (OZ - .4f)));
		// back walls close the bowl
		slab(t, Vector3(s * OX, 0, -OZ), Vector3(s * (OX + .3f), Y, OZ));
		slab(t, Vector3(-OX, 0, s * OZ), Vector3(OX, Y, s * (OZ + .3f)));
	}
	add_mesh(root, r.build(), mat(Color(.55f, .57f, .60f), .8f));
	flat(add_mesh(root, t.build(), mat(Color(.085f, .095f, .115f), .7f)));
	flat(add_mesh(root, l.build(), lamp));
}

void Stadium::build_screens() {
	// four adverts side by side on one strip
	ads = Painter::make(root, Vector2i(4096, 128), false, [this](Painter *c) {
		const char *N[] = { "NORDLUFT AIR", "KOVA WATCHES", "BASELINE OPEN", "SOLARA" };
		const Color B[] = { Color(.015f, .05f, .12f), Color(.02f, .02f, .025f), THEMES[kind].wall, Color(.10f, .045f, .01f) };
		const Color F[] = { Color(.62f, .80f, 1.f), Color(.88f, .78f, .55f), Color(.92f, .95f, 1.f), Color(1.f, .66f, .22f) };
		for (int i = 0; i < 4; i++) {
			float x = i * 1024.f;
			c->draw_rect(Rect2(x, 0, 1024, 128), B[i].linear_to_srgb());
			for (int k = 0; k < 2; k++) {
				float cx = x + 256 + k * 512, w = c->text(Vector2(cx + 14, 62), N[i], 66, F[i], 1);
				Vector2 m(cx - w / 2 - 34, 62);
				if (i == 0) c->draw_arc(m, 17, .6f, 5.0f, 20, F[i], 7, true);
				if (i == 1) c->draw_arc(m, 18, 0, 6.2832f, 24, F[i], 4, true), c->draw_line(m, m + Vector2(0, -12), F[i], 4), c->draw_line(m, m + Vector2(8, 4), F[i], 4);
				if (i == 2) c->draw_circle(m, 18, Color(.82f, .98f, .22f)), c->draw_arc(m + Vector2(-20, 0), 17, -.8f, .8f, 12, Color(1, 1, 1), 3, true);
				if (i == 3) c->draw_circle(m, 13, F[i]), c->draw_arc(m, 21, 0, 6.2832f, 24, Color(1.f, .66f, .22f, .5f), 3, true);
			}
		}
	});
	for (int i = 0; i < 2; i++) {
		board_mat[i] = shader_mat("res://shaders/led.gdshader");
		board_mat[i]->set_shader_parameter("picture", ads->texture());
		board_mat[i]->set_shader_parameter("lamps", i == 0 ? Vector2(2600, 62) : Vector2(1300, 62));
	}
	auto panel = [&](Node3D *to, Vector2 size, const Ref<Material> &m, Vector3 pos, float yaw) {
		Ref<QuadMesh> q;
		q.instantiate();
		q->set_size(size);
		MeshInstance3D *mi = flat(add_mesh(to, q, m, pos));
		mi->set_rotation(Vector3(0, yaw, 0));
	};
	for (float s : { -1.f, 1.f }) panel(root, Vector2(40, .92f), board_mat[0], Vector3(s * (BX - .012f), .66f, 2), -s * (float)PI_ / 2);
	panel(near_end, Vector2(BX * 2, .92f), board_mat[1], Vector3(0, .66f, BZ - .012f), (float)PI_);
	// the far wall stays plain behind the ball, with a quiet tournament name
	Painter *back = Painter::make(root, Vector2i(2048, 128), false, [](Painter *c) {
		c->draw_rect(Rect2(0, 0, 2048, 128), Color(0, 0, 0, 0));
		for (float x : { 330.f, 1718.f }) c->text(Vector2(x, 60), "BASELINE OPEN", 80, Color(.60f, .70f, .86f), 1);
	});
	back->view->set_transparent_background(true);
	Ref<StandardMaterial3D> bm = mat(Color(.75f, .75f, .75f), .7f);
	bm->set_transparency(BaseMaterial3D::TRANSPARENCY_ALPHA);
	bm->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, back->texture());
	panel(root, Vector2(BX * 2, 1.17f), bm, Vector3(0, .62f, -BZ + .012f), 0);

	// scoreboards: two low ones beside the far wall, two big ones under the roof
	screen = Painter::make(root, Vector2i(768, 320), false, [this](Painter *c) {
		c->draw_rect(Rect2(0, 0, 768, 320), Color(.012f, .02f, .045f));
		c->draw_rect(Rect2(0, 0, 768, 8), Color(.82f, .98f, .22f));
		if (!match) return;
		const Score &s = match->score;
		c->text(Vector2(28, 42), "BASELINE OPEN", 36, Color(.70f, .78f, .92f));
		String sit = s.situation().c_str();
		if (!sit.is_empty()) c->text(Vector2(740, 42), sit, 36, Color(1.f, .76f, .25f), 2);
		else if (serve_speed > 0) c->text(Vector2(740, 42), String::num_int64((int64_t)serve_speed) + " KM/H", 36, Color(.82f, .98f, .22f), 2);
		for (int i = 0; i < 2; i++) {
			float y = 124 + i * 106;
			c->draw_rect(Rect2(16, y - 46, 736, 96), Color(.05f, .08f, .16f));
			if (s.server == i) c->draw_circle(Vector2(44, y), 11, Color(.82f, .98f, .22f));
			String n = String(match->players[i].name.c_str()).to_upper();
			c->text(Vector2(70, y), n.length() > 13 ? n.get_slice(" ", 1) : n, 62, Color(1, 1, 1), 0, false);
			float x = 634;
			c->draw_rect(Rect2(x, y - 46, 118, 96), Color(.82f, .98f, .22f));
			c->text(Vector2(x + 59, y), s.point_text(i).c_str(), 72, Color(.03f, .05f, .01f), 1);
			if (s.format != Score::TIEBREAK) c->text(Vector2(x - 40, y), String::num_int64(s.games[i]), 72, Color(1, 1, 1), 1);
			for (int h = (int)s.history.size() - 1, k = 1; h >= 0; h--, k++) c->text(Vector2(x - 40 - k * 52, y), String::num_int64(s.history[h].games[i]), 56, Color(.6f, .68f, .8f), 1);
		}
	});
	screen_mat = shader_mat("res://shaders/led.gdshader");
	screen_mat->set_shader_parameter("picture", screen->texture());
	screen_mat->set_shader_parameter("lamps", Vector2(384, 160));
	Ref<StandardMaterial3D> frame = mat(Color(.015f, .018f, .024f), .5f);
	auto board = [&](Vector2 size, Vector3 pos, float yaw) {
		MeshInstance3D *f = flat(add_mesh(root, box(Vector3(size.x + .24f, size.y + .24f, .30f)), frame, pos - Vector3(std::sin(yaw), 0, std::cos(yaw)) * .17f));
		f->set_rotation(Vector3(0, yaw, 0));
		panel(root, size, screen_mat, pos, yaw);
	};
	for (float s : { -1.f, 1.f }) {
		board(Vector2(4.8f, 2.0f), Vector3(s * (BX - 1.6f), 2.75f, -BZ - .05f), -s * .16f);
		board(Vector2(12, 5), Vector3(s * 17, 13.2f, -BZ - 9), -s * .55f);
	}
}

void Stadium::build_furniture() {
	Ref<StandardMaterial3D> metal = mat(Color(.62f, .64f, .66f), .35f, .6f), dark = mat(Color(.02f, .025f, .035f), .6f), towel = mat(Color(.86f, .87f, .89f), .95f), bag = mat(Color(.05f, .06f, .08f), .75f), wood = mat(Color(.30f, .17f, .08f), .6f);
	Node3D *chair = memnew(Node3D); // umpire
	root->add_child(chair);
	chair->set_position(Vector3(-7.0f, 0, 0));
	for (float x : { -.36f, .36f })
		for (float z : { -.34f, .34f }) add_mesh(chair, cyl(.022f, 1.62f), metal, Vector3(x, .81f, z));
	for (float y : { .40f, .80f, 1.20f }) add_mesh(chair, box(Vector3(.06f, .025f, .68f)), metal, Vector3(.38f, y, 0));
	add_mesh(chair, box(Vector3(.80f, .05f, .74f)), dark, Vector3(0, 1.62f, 0));
	add_mesh(chair, box(Vector3(.46f, .06f, .52f)), wood, Vector3(-.10f, 2.03f, 0));
	add_mesh(chair, box(Vector3(.05f, .62f, .52f)), wood, Vector3(-.34f, 2.36f, 0));
	for (float z : { -.30f, .30f }) add_mesh(chair, box(Vector3(.44f, .04f, .05f)), wood, Vector3(-.08f, 2.26f, z));
	add_mesh(chair, box(Vector3(.05f, .40f, .72f)), wall_trim, Vector3(.40f, 1.44f, 0));
	for (float s : { -1.f, 1.f }) { // player benches: towels, bags, drinks, sunshade
		float z = s * 2.9f, x = -8.3f;
		add_mesh(root, box(Vector3(.46f, .05f, 1.9f)), wood, Vector3(x, .45f, z));
		add_mesh(root, box(Vector3(.05f, .40f, 1.9f)), wood, Vector3(x - .26f, .78f, z));
		for (float k : { -.8f, .8f }) add_mesh(root, box(Vector3(.42f, .43f, .05f)), metal, Vector3(x, .21f, z + k));
		add_mesh(root, box(Vector3(.52f, .03f, .52f)), towel, Vector3(x, .49f, z - .5f));
		add_mesh(root, box(Vector3(.03f, .46f, .52f)), towel, Vector3(x - .22f, .72f, z - .5f));
		MeshInstance3D *b = add_mesh(root, loft({ { -.40f, .06f, .05f }, { -.36f, .15f, .13f }, { .30f, .17f, .15f }, { .40f, .08f, .06f } }, 12), bag, Vector3(x + .10f, .17f, z + 1.45f * s));
		b->set_rotation(Vector3((float)PI_ / 2, .2f * s, 0));
		add_mesh(root, box(Vector3(.45f, .55f, .45f)), wall_trim, Vector3(x - .3f, .275f, z - 1.4f * s)); // cool box
		add_mesh(root, box(Vector3(.47f, .06f, .47f)), towel, Vector3(x - .3f, .58f, z - 1.4f * s));
		for (int k = 0; k < 3; k++) add_mesh(root, cyl(.033f, .24f, 10), k == 1 ? towel : wall_trim, Vector3(x + .32f, .12f, z - .2f + k * .13f));
		add_mesh(root, cyl(.025f, 2.5f), metal, Vector3(x - .55f, 1.25f, z));
		Ref<CylinderMesh> cone;
		cone.instantiate();
		cone->set_top_radius(.05f), cone->set_bottom_radius(1.15f), cone->set_height(.36f), cone->set_radial_segments(8);
		add_mesh(root, cone, wall_trim, Vector3(x - .62f, 2.50f, z));
	}
}

void Stadium::build_officials() {
	const Vector3 up(0, 1, 0);
	static const Look KIT = { "you", "skin_a", Color(1, .96f, .93f), "short01", Color(.10f, .06f, .035f), "eye_brown", "eyebrow001", Color(.80f, .62f, .12f), Color(.02f, .05f, .14f), Color(.02f, .05f, .14f), Color(.02f, .05f, .14f), Color(.8f, .6f, .1f) };
	Ref<ShaderMaterial> uniform;
	auto add = [&](bool kid, Vector3 pos, Vector3 front, int style) {
		Official o;
		o.rig.load(root, kid ? "res://models/ballkid.glb" : "res://models/official.glb");
		if (!o.rig.root) return;
		o.rig.mesh->set_lod_bias(.12f);
		o.rig.mesh->set_layer_mask(2);
		Look k = KIT;
		if (!kid) k.hair = "short03", k.hair_col = officials.size() % 2 ? Color(.22f, .20f, .19f) : Color(.12f, .07f, .04f);
		o.rig.dress([&](const String &part) -> Ref<Material> {
			if (kid && part != "shoes") return person_material(part, k);
			if (part == "shoes") {
				Ref<StandardMaterial3D> m = mat(Color(1, 1, 1), .5f);
				m->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, ResourceLoader::get_singleton()->load(kid ? "res://textures/shoes06.png" : "res://textures/shoes03.png"));
				return m;
			}
			if (part == "shirt" || part == "shorts") {
				Ref<StandardMaterial3D> m = mat(Color(1.7f, 1.65f, 1.5f), .85f);
				m->set_texture(BaseMaterial3D::TEXTURE_ALBEDO, ResourceLoader::get_singleton()->load("res://textures/official.png"));
				m->set_feature(BaseMaterial3D::FEATURE_NORMAL_MAPPING, true);
				m->set_texture(BaseMaterial3D::TEXTURE_NORMAL, ResourceLoader::get_singleton()->load("res://textures/official_normal.png"));
				m->set_cull_mode(BaseMaterial3D::CULL_DISABLED);
				return m;
			}
			return person_material(part, k);
		});
		Vector3 F = front.normalized(), R = F.cross(up);
		BodyPose p;
		p.front = p.chest_front = F;
		p.look = F;
		p.spine = up;
		float hh = o.rig.hip_h;
		for (int i = 0; i < 2; i++) {
			Vector3 s = R * (i ? -1.f : 1.f);
			p.toe[i] = F + s * .3f, p.knee[i] = F + s * .15f, p.elbow[i] = s * .7f - F * .6f - up * .3f;
			p.hand_dir[i] = -up, p.hand_across[i] = F;
			if (style == 0) { // standing, hands behind the back
				p.hip = pos + up * (hh - .015f);
				p.ankle[i] = pos + s * .16f + up * o.rig.ankle_h;
				p.hand[i] = pos + s * .05f - F * .17f + up * (hh - .06f);
				p.elbow[i] = s - F * .3f;
			} else if (style == 1) { // leaning forward, hands on knees
				p.hip = pos + up * (hh - .16f) - F * .22f;
				p.spine = (up * .75f + F * .66f).normalized();
				p.ankle[i] = pos + s * .20f + up * o.rig.ankle_h;
				p.hand[i] = pos + s * .19f + F * .17f + up * .60f;
				p.elbow[i] = s - F * .1f;
			} else if (style == 2) { // kneeling at the net post, ready to run
				p.hip = pos + up * .50f;
				p.spine = (up + F * .28f).normalized();
				bool down = i == 0;
				p.ankle[i] = down ? pos - F * .42f + s * .10f + up * .11f : pos + F * .30f + s * .12f + up * o.rig.ankle_h;
				p.toe[i] = down ? F * .5f - up : F;
				p.knee[i] = down ? F * .4f - up : F + up * .8f;
				p.hand[i] = down ? pos + F * .16f + s * .14f + up * .30f : pos + F * .30f + s * .14f + up * .60f;
			} else { // seated in the umpire's chair
				p.hip = pos;
				p.spine = (up + F * .06f).normalized();
				p.ankle[i] = pos + F * .40f + s * .12f - up * .32f;
				p.knee[i] = F * .4f + up;
				p.hand[i] = pos + F * .30f + s * .13f + up * .13f;
				p.hand_dir[i] = F, p.hand_across[i] = -s;
			}
		}
		for (int i = 0; i < 2 && pos.y < .1f; i++) {
			MeshInstance3D *c = add_contact(root);
			c->set_transform(Transform3D(Basis(up.cross(F), up, F), Vector3(p.ankle[i].x, .009f, p.ankle[i].z) + F * .07f));
			c->set_instance_shader_parameter("strength", .55f);
		}
		o.pose = p, o.pos = pos, o.front = F, o.phase = (float)officials.size() * 1.7f;
		officials.push_back(o);
	};
	add(false, Vector3(-7.08f, 2.16f, 0), Vector3(1, 0, 0), 3);
	for (float s : { -1.f, 1.f }) {
		add(false, Vector3(s * 5.3f, 0, -BZ + .55f), Vector3(0, 0, 1), 1);
		add(true, Vector3(s * 8.2f, 0, -BZ + .5f), Vector3(-s * .3f, 0, 1), 0);
		add(true, Vector3(s * 8.4f, 0, BZ - .5f), Vector3(-s * .3f, 0, -1), 0);
	}
	add(true, Vector3(6.0f, 0, .25f), Vector3(-1, 0, 0), 2);
	add(false, Vector3(9.2f, 0, -11.9f), Vector3(-1, 0, 0), 0);
	add(false, Vector3(9.2f, 0, 6.4f), Vector3(-1, 0, 0), 0);
}
