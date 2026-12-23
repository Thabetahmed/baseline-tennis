#pragma once
#include "crowd.h"
#include "athlete.h"
#include "painter.h"
#include "rig.h"
#include "sim.h"
#include <godot_cpp/classes/directional_light3d.hpp>
#include <godot_cpp/classes/environment.hpp>
#include <godot_cpp/classes/panorama_sky_material.hpp>
#include <godot_cpp/classes/spot_light3d.hpp>

enum class Daytime { DAY, SUNSET, NIGHT };

/// Court, net, stands, crowd, officials, screens and light.
class Stadium {
public:
	void build(Node3D *parent);
	void set_scene(int surface, Daytime time);
	void update(float dt, const Sim &sim, double serve_kmh);
	void cheer(float amount) { target = std::max(target, amount); }
	void add_mark(Vector3 pos, float angle);
	/// A shoe dragging over clay or grass.
	void add_scuff(Vector3 pos, float angle, float length);
	void clear_marks();
	/// The camera end is left open during play; replays and the menu show the full bowl.
	void show_near_end(bool on);
	/// 3 = everything, 0 = lightest
	void set_detail(int level);
	void toggle(const String &part, bool on); // for measuring

private:
	struct Official { Rig rig; BodyPose pose; Vector3 pos, front; float phase; };
	struct Scuff { Vector3 p; float angle, len; };
	Node3D *root = nullptr, *near_end = nullptr;
	Ref<ShaderMaterial> court_mat, board_mat[2], screen_mat;
	Ref<StandardMaterial3D> wall, wall_trim, seat, concrete, steel, lamp, glow;
	Ref<PanoramaSkyMaterial> sky;
	Ref<Environment> env;
	DirectionalLight3D *sun = nullptr;
	SpotLight3D *flood[4] = {};
	Crowd crowd;
	Painter *screen = nullptr, *ads = nullptr, *letters = nullptr, *scuffs = nullptr;
	std::vector<Official> officials;
	std::vector<Scuff> fresh;
	std::vector<Seat> seats;
	String shown;
	int kind = 0, next_mark = 0;
	Daytime time = Daytime::DAY;
	float excite = 0, target = 0, clock = 0;
	Array marks;
	const Sim *match = nullptr;
	double serve_speed = 0;

	void build_net();
	void build_stands();
	void build_roof();
	void build_furniture();
	void build_screens();
	void build_officials();
	void tier(Node3D *to, Vector3 origin, Vector3 out, Vector3 along, float len, float fill, unsigned seed);
};
