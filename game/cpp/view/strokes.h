#pragma once
#include "util.h"

/// A tennis stroke as a handful of key poses around the moment of contact (time 0).
/// Positions are metres from the player's spot on the ground: x towards the hitting side, y up, z towards the net.
struct StrokePose {
	Vector3 hand, dir, face, elbow; // racquet hand, where the racquet points, where the strings look, where the elbow points
	float pelvis, chest;            // how far hips and shoulders are turned to the hitting side (radians)
	float sink;                     // how deep the knees bend
	float bow, side;                // trunk leaning towards the net, and towards the hitting side
	float shift;                    // weight moved towards the net
	Vector3 off;                    // the other hand
	float hold;                     // 1: it holds the throat of the racquet, 2: it holds the grip
};
struct StrokeKey { float t; StrokePose p; };

enum class Swing { NONE, FOREHAND, BACKHAND, ONE_HANDED, FOREHAND_SLICE, BACKHAND_SLICE, FOREHAND_VOLLEY, BACKHAND_VOLLEY, SERVE, SMASH };
StrokePose stroke_at(Swing s, float t);
/// How long the stroke goes on after contact, and how early it starts.
float stroke_end(Swing s);
float stroke_begin(Swing s);
