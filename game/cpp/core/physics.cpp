#include "physics.h"

namespace court {
const Surface SURFACES[SURFACE_COUNT] = {
	{ "Hard court", 0.765, 0.62, 1.00 },
	{ "Clay", 0.815, 0.80, 0.80 },
	{ "Grass", 0.705, 0.47, 0.88 },
};
double net_height(double x) { return lerpd(0.914, 1.07, clampd(std::fabs(x) / POST_X, 0, 1)); }
double singles_margin(const Vec3 &p) {
	return std::min(HALF_W + BALL_R - std::fabs(p.x), HALF_L + BALL_R - std::fabs(p.z));
}
double service_margin(const Vec3 &p, double box_x, double far_side) {
	double x = p.x * box_x, z = p.z * far_side;
	return std::min(std::min(x + BALL_R, HALF_W + BALL_R - x), SERVICE + BALL_R - z);
}
} // namespace court

Vec3 Ball::accel(const Vec3 &v) const {
	double s = v.len();
	Vec3 a = v * (-K * CD * s);
	a.y -= G;
	double w = spin.len();
	if (w > 1.0 && s > 0.1) a += spin.cross(v) * (K * s / (w * (2.0 + s / (R * w))));
	return a;
}

void Ball::step(double dt) {
	Vec3 vm = vel + accel(vel) * (dt * 0.5);
	pos += vm * dt;
	vel += accel(vm) * dt;
}

void Ball::bounce(const court::Surface &s) {
	double vn = -vel.y;
	double e = s.e * clampd(1.05 - 0.007 * vn, 0.8, 1.05);
	double jn = (1.0 + e) * vn;                        // normal impulse / mass
	Vec3 u = Vec3(vel.x, 0, vel.z) + spin.cross(Vec3(0, -R, 0)); // contact patch velocity
	u.y = 0;
	Vec3 jt = u * (-1.0 / (1.0 + 1.0 / SHELL));        // impulse needed to grip
	double limit = s.mu * jn;
	if (jt.len() > limit) jt = jt.norm() * limit;      // the ball skids instead
	vel += jt;
	vel.y = e * vn;
	spin += Vec3(0, -R, 0).cross(jt) / (SHELL * R * R);
	pos.y = R;
}

namespace solver {
constexpr double DT = 0.01;

Vec3 dir3(double az, double el) { return { std::sin(az) * std::cos(el), std::sin(el), std::cos(az) * std::cos(el) }; }
Vec3 spin_for(const Vec3 &dir, double top, double side) { return Vec3(0, 1, 0).cross(dir) * top + Vec3(0, side, 0); }

Vec3 fly(const Vec3 &p0, const Vec3 &v0, const Vec3 &spin, double *clear) {
	Ball b{ p0, v0, spin };
	*clear = 99;
	Vec3 prev = p0;
	for (int i = 0; i < 900; i++) {
		prev = b.pos;
		b.step(DT);
		if (prev.z * b.pos.z < 0) {
			Vec3 c = prev.lerp(b.pos, prev.z / (prev.z - b.pos.z));
			*clear = c.y - court::net_height(c.x);
		}
		if (b.pos.y <= Ball::R)
			return prev.lerp(b.pos, (prev.y - Ball::R) / std::max(prev.y - b.pos.y, 1e-9));
	}
	return b.pos;
}

// Bisection on one launch parameter, correcting the azimuth for sidespin drift as it goes.
template <typename F>
static Launch bisect(const Vec3 &p0, const Vec3 &target, double lo, double hi, double top, double side, F vel_at) {
	Launch out;
	double dx = target.x - p0.x, dz = target.z - p0.z, want = std::hypot(dx, dz);
	double az0 = std::atan2(dx, dz), az = az0;
	for (int i = 0; i < 22; i++) {
		double m = (lo + hi) * 0.5;
		out.vel = vel_at(az, m);
		out.spin = spin_for({ std::sin(az), 0, std::cos(az) }, top, side);
		Vec3 land = fly(p0, out.vel, out.spin, &out.clear);
		double lx = land.x - p0.x, lz = land.z - p0.z, err = std::hypot(lx, lz) - want;
		double daz = wrap_pi(az0 - std::atan2(lx, lz));
		if (std::fabs(err) < 0.03 && std::fabs(daz) < 0.002) {
			out.ok = true;
			break;
		}
		az += daz;
		(err < 0 ? lo : hi) = m;
	}
	return out;
}

Launch by_speed(const Vec3 &p0, const Vec3 &target, double speed, double top, double side) {
	return bisect(p0, target, rad(-16), rad(36), top, side, [&](double az, double el) { return dir3(az, el) * speed; });
}
Launch by_angle(const Vec3 &p0, const Vec3 &target, double el, double top, double side) {
	return bisect(p0, target, 3.0, 45.0, top, side, [&](double az, double v) { return dir3(az, el) * v; });
}
Launch drive(const Vec3 &p0, const Vec3 &target, double speed, double top, double side, double min_clear) {
	double s = speed;
	for (int i = 0; i < 16 && s > 9.0; i++) {
		Launch l = by_speed(p0, target, s, top, side);
		if (l.ok && l.clear >= min_clear) return l;
		s *= 0.95;
	}
	return by_angle(p0, target, rad(28), top, side);
}
} // namespace solver
