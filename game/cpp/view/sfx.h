#pragma once
#include "util.h"
#include <godot_cpp/classes/audio_stream_player.hpp>
#include <godot_cpp/classes/audio_stream_wav.hpp>

/// Every sound is synthesised at start-up; there are no audio files.
class Sfx {
public:
	enum Id { HIT_A, HIT_B, HIT_C, HIT_SOFT, SMASH, BOUNCE, NET, FENCE, SWISH, SQUEAK, STEP, CLAP, ROAR, OOH, TICK, MURMUR, COUNT };
	void build(Node *parent);
	void play(Id id, float volume = 1.f, float pitch = 1.f);
	void set_murmur(float level);

private:
	Ref<AudioStreamWAV> bank[COUNT];
	std::vector<AudioStreamPlayer *> voices;
	AudioStreamPlayer *ambience = nullptr;
	size_t next = 0;
};
