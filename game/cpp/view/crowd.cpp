#include "crowd.h"
#include <godot_cpp/classes/multi_mesh.hpp>
#include <godot_cpp/classes/multi_mesh_instance3d.hpp>
#include <godot_cpp/classes/surface_tool.hpp>
#include <random>

// Poses are written facing +Z with the seat edge at the origin.
static BodyPose seated(const Rig &r, int kind) {
	const Vector3 F(0, 0, 1), up(0, 1, 0), R = F.cross(up);
	BodyPose p;
	p.front = p.chest_front = F;
	p.hip = Vector3(0, .53f, -.12f);
	p.spine = kind == 1 ? Vector3(0, .88f, .48f).normalized() : Vector3(0, .99f, kind == 2 ? -.10f : .10f).normalized();
	p.look = (F - up * .22f).normalized();
	for (int i = 0; i < 2; i++) {
		Vector3 s = R * (i ? -1.f : 1.f);
		p.ankle[i] = s * (kind == 1 ? .19f : .14f) + F * (kind == 2 ? .46f : .34f) + up * .09f;
		p.toe[i] = F + s * .2f;
		p.knee[i] = F * .6f + up + s * .25f;
		p.hand[i] = kind == 1 ? s * .05f + F * .44f + up * .72f : s * (kind == 2 ? .06f : .13f) + F * (kind == 2 ? .16f : .26f) + up * (kind == 2 ? .74f : .70f);
		p.hand_dir[i] = F;
		p.hand_across[i] = -s + up * .3f;
		p.elbow[i] = s * .8f - up * .5f - F * .2f;
	}
	return p;
}
static BodyPose cheering(const Rig &r, int kind) {
	const Vector3 F(0, 0, 1), up(0, 1, 0), R = F.cross(up);
	BodyPose p;
	p.front = p.chest_front = F;
	p.hip = Vector3(0, r.hip_h - .03f, .16f);
	p.spine = Vector3(0, 1, kind == 1 ? .06f : -.05f).normalized();
	p.look = (F - up * .12f).normalized();
	for (int i = 0; i < 2; i++) {
		Vector3 s = R * (i ? -1.f : 1.f);
		p.ankle[i] = s * .13f + F * .16f + up * .09f;
		p.toe[i] = F + s * .3f;
		p.knee[i] = F + s * .1f;
		bool high = kind != 2 || i == 0;
		p.hand[i] = p.hip + s * (high ? .34f : .16f) + up * (high ? 1.06f : .42f) + F * (high ? .10f : .30f);
		p.hand_dir[i] = high ? up : F;
		p.hand_across[i] = -s;
		p.elbow[i] = s - up * .3f + F * .2f;
		p.curl[i] = .7f;
	}
	return p;
}
static BodyPose clapping(const Rig &r, int kind) {
	BodyPose p = seated(r, kind);
	const Vector3 F(0, 0, 1), up(0, 1, 0), R = F.cross(up);
	for (int i = 0; i < 2; i++) {
		Vector3 s = R * (i ? -1.f : 1.f);
		p.hand[i] = p.hip + p.spine * .42f + F * .34f + s * .035f;
		p.hand_dir[i] = F * .5f + up;
		p.hand_across[i] = up - F * .5f;
		p.elbow[i] = s - up * .4f;
	}
	return p;
}

void Crowd::build(Node3D *parent, const std::vector<Seat> &seats) {
	material = shader_mat("res://shaders/crowd.gdshader");
	std::mt19937 g(11);
	auto u = [&](float a, float b) { return a + (b - a) * std::uniform_real_distribution<float>(0, 1)(g); };
	const int SECTIONS = 14;
	int people[3] = {}, triangles[3] = {};
	const int KINDS = 6; // man or woman, three ways to sit
	std::vector<int> who(seats.size());
	for (int &w : who) w = (int)u(0, KINDS - .01f);
	const Color shirts[] = { Color(.80f, .81f, .84f), Color(.72f, .72f, .70f), Color(.035f, .055f, .14f), Color(.42f, .035f, .045f), Color(.045f, .17f, .32f), Color(.62f, .44f, .14f), Color(.03f, .03f, .035f), Color(.22f, .36f, .52f), Color(.045f, .16f, .075f), Color(.55f, .24f, .28f), Color(.84f, .84f, .86f), Color(.30f, .30f, .33f) };

	Rig rigs[2];
	rigs[0].load(nullptr, "res://models/crowd_m.glb");
	rigs[1].load(nullptr, "res://models/crowd_f.glb");
	for (int k = 0; k < KINDS; k++) {
		Rig &r = rigs[k % 2];
		if (!r.root) return;
		PackedVector3Array v, n, v1, v2, n1;
		PackedVector2Array uv;
		PackedInt32Array idx;
		int pose = k / 2;
		r.solve(cheering(r, pose)), r.bake(v1, n1, uv, idx);
		r.solve(clapping(r, pose)), r.bake(v2, n1, uv, idx);
		r.solve(seated(r, pose)), r.bake(v, n, uv, idx);
		PackedFloat32Array c0, c1;
		for (int i = 0; i < v.size(); i++) {
			Vector3 a = v1[i] - v[i], b = v2[i] - v[i];
			for (float f : { a.x, a.y, a.z }) c0.push_back(f);
			for (float f : { b.x, b.y, b.z }) c1.push_back(f);
		}
		Array arr;
		arr.resize(Mesh::ARRAY_MAX);
		arr[Mesh::ARRAY_VERTEX] = v, arr[Mesh::ARRAY_NORMAL] = n, arr[Mesh::ARRAY_TEX_UV] = uv, arr[Mesh::ARRAY_INDEX] = idx, arr[Mesh::ARRAY_CUSTOM0] = c0, arr[Mesh::ARRAY_CUSTOM1] = c1;
		const int64_t fmt = ((int64_t)Mesh::ARRAY_CUSTOM_RGB_FLOAT << Mesh::ARRAY_FORMAT_CUSTOM0_SHIFT) | ((int64_t)Mesh::ARRAY_CUSTOM_RGB_FLOAT << Mesh::ARRAY_FORMAT_CUSTOM1_SHIFT);
		for (int far = 0; far < 3; far++) { // fewer triangles for people further away
			const float D0[] = { 0, 14, 21 }, D1[] = { 14, 21, 999 };
			std::vector<int> pick[SECTIONS]; // in sections around the court, so the ones behind the camera cost nothing
			bool any = false;
			for (int i = 0; i < (int)seats.size(); i++)
				if (who[i] == k && seats[i].dist >= D0[far] && seats[i].dist < D1[far]) {
					const Vector3 &o = seats[i].at.origin;
					pick[(int)((std::atan2(o.z, o.x) + 3.14159265f) / 6.2831853f * SECTIONS) % SECTIONS].push_back(i);
					any = true;
				}
			if (!any) continue;
			Array a2 = arr.duplicate();
			if (far) {
				Ref<SurfaceTool> st;
				st.instantiate();
				st->create_from_arrays(arr);
				PackedInt32Array low = st->generate_lod(far == 1 ? .06f : .25f, (int)idx.size() / (far == 1 ? 3 : 10));
				if (low.size() > 100) a2[Mesh::ARRAY_INDEX] = low;
			}
			Ref<ArrayMesh> mesh;
			mesh.instantiate();
			mesh->add_surface_from_arrays(Mesh::PRIMITIVE_TRIANGLES, a2, TypedArray<Array>(), Dictionary(), fmt);
			for (const std::vector<int> &part : pick) {
				if (part.empty()) continue;
				people[far] += (int)part.size(), triangles[far] += (int)part.size() * (int)PackedInt32Array(a2[Mesh::ARRAY_INDEX]).size() / 3;
				Ref<MultiMesh> mm;
				mm.instantiate();
				mm->set_transform_format(MultiMesh::TRANSFORM_3D);
				mm->set_use_colors(true);
				mm->set_use_custom_data(true);
				mm->set_mesh(mesh);
				mm->set_instance_count((int)part.size());
				for (int i = 0; i < (int)part.size(); i++) {
					mm->set_instance_transform(i, seats[part[i]].at);
					Color c = shirts[(int)u(0, 11.99f)] * u(.6f, 1.1f);
					c.a = 1;
					mm->set_instance_color(i, c);
					mm->set_instance_custom_data(i, Color(u(0, 1), u(0, 1), 0, 0));
				}
				MultiMeshInstance3D *mi = memnew(MultiMeshInstance3D);
				mi->set_multimesh(mm);
				mi->set_material_override(material);
				mi->set_cast_shadows_setting(GeometryInstance3D::SHADOW_CASTING_SETTING_OFF);
				mi->set_extra_cull_margin(1.2f); // room for standing up
				parent->add_child(mi);
			}
		}
	}
	for (int i = 0; i < 3; i++) log_time((String("crowd detail ") + String::num_int64(i) + ": " + String::num_int64(people[i]) + " people, " + String::num_int64(triangles[i] / 1000) + "k triangles").utf8().get_data());
	for (Rig &r : rigs) memdelete(r.root);
}
