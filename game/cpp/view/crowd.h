#pragma once
#include "rig.h"

/// Where one spectator sits.
struct Seat { Transform3D at; float dist; };

/// Builds the crowd: real bodies posed in their seats, with a standing cheer and a clap stored as shape changes.
class Crowd {
public:
	Ref<ShaderMaterial> material;
	void build(Node3D *parent, const std::vector<Seat> &seats);
};
