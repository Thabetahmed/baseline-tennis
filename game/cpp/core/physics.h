#pragma once
#include "vec.h"

/// Real court dimensions in metres. x = across, y = up, z = along; the net is at z = 0.
namespace court {
constexpr double HALF_L = 11.885, HALF_W = 4.115, HALF_W_DOUBLES = 5.485, SERVICE = 6.40;
constexpr double POST_X = 5.03, FENCE_X = 9.6, FENCE_Z = 18.6;
constexpr double BALL_R = 0.0335;

enum { HARD, CLAY, GRASS, SURFACE_COUNT };
struct Surface {
	const char *name;
	double e;     // vertical bounce
	double mu;    // ball / court friction
	double grip;  // how sharply players can stop and turn
};
extern const Surface SURFACES[SURFACE_COUNT];

double net_height(double x);
/// Signed distance to the nearest line: positive = in, negative = out.
double singles_margin(const Vec3 &p);
double service_margin(const Vec3 &p, double box_x, double far_side);
} // namespace court

/// Tennis ball: gravity, quadratic drag, Magnus lift, and a slide/grip bounce.
struct Ball {
	static constexpr double R = court::BALL_R, G = 9.81;
	static constexpr double K = 0.03697;   // 0.5 * air density * area / mass
	static constexpr double CD = 0.55;
	static constexpr double SHELL = 0.55;  // moment of inertia factor of a hollow ball
	static constexpr double RPM = 0.10471976;

	Vec3 pos, vel, spin; // m, m/s, rad/s

	Vec3 accel(const Vec3 &v) const;
	void step(double dt);
	void bounce(const court::Surface &s);
	double rpm() const { return spin.len() / RPM; }
};

struct Launch {
	Vec3 vel, spin;
	double clear = 0;
	bool ok = false;
};

/// Finds launch velocities that make a real, dragging, spinning ball land on a target.
namespace solver {
Vec3 dir3(double az, double el);
Vec3 spin_for(const Vec3 &dir, double top, double side);
Vec3 fly(const Vec3 &p0, const Vec3 &v0, const Vec3 &spin, double *clear);
Launch by_speed(const Vec3 &p0, const Vec3 &target, double speed, double top, double side);
Launch by_angle(const Vec3 &p0, const Vec3 &target, double el, double top, double side);
/// Hit as hard as asked, easing off only as much as needed to clear the net by min_clear.
Launch drive(const Vec3 &p0, const Vec3 &target, double speed, double top, double side, double min_clear);
} // namespace solver
