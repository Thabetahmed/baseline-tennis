#include "util.h"
#include <godot_cpp/classes/plane_mesh.hpp>
#include <godot_cpp/classes/time.hpp>

bool log_times = false;
void log_time(const char *what) {
	if (log_times) UtilityFunctions::print("load ", what, " ", Time::get_singleton()->get_ticks_msec() / 1000.0);
}

void MeshBuilder::box(Vector3 lo, Vector3 hi, Color col) {
	static const int F[6][4] = { { 0, 1, 3, 2 }, { 5, 4, 6, 7 }, { 4, 0, 2, 6 }, { 1, 5, 7, 3 }, { 2, 3, 7, 6 }, { 4, 5, 1, 0 } };
	for (auto &f : F) {
		int q[4];
		for (int i = 0; i < 4; i++) {
			int k = f[i];
			q[i] = add(Vector3(k & 1 ? hi.x : lo.x, k & 2 ? hi.y : lo.y, k & 4 ? lo.z : hi.z), col);
		}
		quad(q[0], q[1], q[2], q[3]);
	}
}

Ref<ArrayMesh> MeshBuilder::build() {
	for (int i = 0; i < n.size(); i++) n[i] = n[i].normalized();
	Array a;
	a.resize(Mesh::ARRAY_MAX);
	a[Mesh::ARRAY_VERTEX] = v;
	a[Mesh::ARRAY_NORMAL] = n;
	a[Mesh::ARRAY_COLOR] = c;
	a[Mesh::ARRAY_INDEX] = idx;
	Ref<ArrayMesh> m;
	m.instantiate();
	m->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, a);
	return m;
}

void loft_into(MeshBuilder &b, const std::vector<Ring> &rings, int segs, Color col, Transform3D xf) {
	int first = (int)b.v.size();
	for (const Ring &r : rings)
		for (int s = 0; s < segs; s++) {
			float a = (float)(2 * PI_ * s / segs);
			b.add(xf.xform(Vector3(r.ox + std::cos(a) * r.rx, r.y, r.oz + std::sin(a) * r.rz)), col);
		}
	for (size_t i = 0; i + 1 < rings.size(); i++)
		for (int s = 0; s < segs; s++) {
			int s2 = (s + 1) % segs, lo = first + (int)i * segs, hi = lo + segs;
			b.quad(lo + s, hi + s, hi + s2, lo + s2);
		}
	auto cap = [&](const Ring &r, int base, bool up) {
		int c = b.add(xf.xform(Vector3(r.ox, r.y, r.oz)), col);
		for (int s = 0; s < segs; s++) {
			int s2 = (s + 1) % segs;
			if (up) b.tri(c, base + s2, base + s);
			else b.tri(c, base + s, base + s2);
		}
	};
	cap(rings.front(), first, false);
	cap(rings.back(), first + (int)(rings.size() - 1) * segs, true);
}

Ref<ArrayMesh> loft(const std::vector<Ring> &rings, int segs) {
	MeshBuilder b;
	loft_into(b, rings, segs);
	return b.build();
}

MeshInstance3D *add_contact(Node *parent) {
	Ref<PlaneMesh> m;
	m.instantiate();
	m->set_size(Vector2(.30f, .44f));
	MeshInstance3D *c = add_mesh(parent, m, shader_mat("res://shaders/contact.gdshader"));
	c->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
	return c;
}
