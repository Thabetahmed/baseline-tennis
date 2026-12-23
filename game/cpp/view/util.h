#pragma once
#include "vec.h"
#include <godot_cpp/classes/array_mesh.hpp>
#include <godot_cpp/classes/mesh_instance3d.hpp>
#include <godot_cpp/classes/resource_loader.hpp>
#include <godot_cpp/classes/shader.hpp>
#include <godot_cpp/classes/shader_material.hpp>
#include <godot_cpp/classes/standard_material3d.hpp>
#include <godot_cpp/variant/utility_functions.hpp>
#include <vector>

using namespace godot;

inline Vector3 gv(const Vec3 &v) { return Vector3((real_t)v.x, (real_t)v.y, (real_t)v.z); }
inline float damp(float rate, float dt) { return 1.0f - std::exp(-rate * dt); }
inline float smooth01(float t) { t = t < 0 ? 0 : (t > 1 ? 1 : t); return t * t * (3 - 2 * t); }
inline float satf(float t) { return t < 0 ? 0 : (t > 1 ? 1 : t); }

inline Ref<StandardMaterial3D> mat(Color c, float rough = 0.85f, float metal = 0.0f) {
	Ref<StandardMaterial3D> m;
	m.instantiate();
	m->set_albedo(c);
	m->set_roughness(rough);
	m->set_metallic(metal);
	return m;
}
inline Ref<ShaderMaterial> shader_mat(const String &path) {
	Ref<ShaderMaterial> m;
	m.instantiate();
	m->set_shader(ResourceLoader::get_singleton()->load(path));
	return m;
}
inline MeshInstance3D *add_mesh(Node *parent, const Ref<Mesh> &mesh, const Ref<Material> &material, Vector3 pos = Vector3()) {
	MeshInstance3D *mi = memnew(MeshInstance3D);
	mi->set_mesh(mesh);
	mi->set_material_override(material);
	mi->set_position(pos);
	parent->add_child(mi);
	return mi;
}

/// The soft dark patch under a shoe, 30 by 44 cm.
MeshInstance3D *add_contact(Node *parent);

/// Triangle soup with smooth normals.
struct MeshBuilder {
	PackedVector3Array v, n;
	PackedColorArray c;
	PackedInt32Array idx;
	int add(Vector3 p, Color col = Color(1, 1, 1)) {
		v.push_back(p);
		n.push_back(Vector3());
		c.push_back(col);
		return (int)v.size() - 1;
	}
	/// a, b, c counter-clockwise seen from outside.
	void tri(int a, int b, int d) {
		Vector3 nn = (v[b] - v[a]).cross(v[d] - v[a]);
		n[a] += nn;
		n[b] += nn;
		n[d] += nn;
		idx.push_back(a);
		idx.push_back(d);
		idx.push_back(b);
	}
	void quad(int a, int b, int d, int e) {
		tri(a, b, d);
		tri(a, d, e);
	}
	void box(Vector3 lo, Vector3 hi, Color col = Color(1, 1, 1));
	Ref<ArrayMesh> build();
};

/// One cross-section of a lofted limb: height along the limb, half-widths, and offset.
struct Ring { float y, rx, rz, ox = 0, oz = 0; };
void loft_into(MeshBuilder &b, const std::vector<Ring> &rings, int segs, Color col = Color(1, 1, 1), Transform3D xf = Transform3D());
Ref<ArrayMesh> loft(const std::vector<Ring> &rings, int segs = 14);

/// Prints how long loading has taken so far (developer runs only).
extern bool log_times;
void log_time(const char *what);
