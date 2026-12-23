#pragma once
#include <algorithm>
#include <cmath>

constexpr double PI_ = 3.14159265358979323846;
inline double rad(double d) { return d * PI_ / 180.0; }
inline double deg(double r) { return r * 180.0 / PI_; }
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline double lerpd(double a, double b, double t) { return a + (b - a) * t; }
inline double sgn(double v) { return v > 0 ? 1.0 : (v < 0 ? -1.0 : 0.0); }
inline double wrap_pi(double a) {
	while (a > PI_) a -= 2 * PI_;
	while (a < -PI_) a += 2 * PI_;
	return a;
}

struct Vec3 {
	double x = 0, y = 0, z = 0;
	Vec3() = default;
	Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
	Vec3 operator+(const Vec3 &o) const { return { x + o.x, y + o.y, z + o.z }; }
	Vec3 operator-(const Vec3 &o) const { return { x - o.x, y - o.y, z - o.z }; }
	Vec3 operator-() const { return { -x, -y, -z }; }
	Vec3 operator*(double s) const { return { x * s, y * s, z * s }; }
	Vec3 operator/(double s) const { return { x / s, y / s, z / s }; }
	Vec3 &operator+=(const Vec3 &o) { x += o.x; y += o.y; z += o.z; return *this; }
	Vec3 &operator*=(double s) { x *= s; y *= s; z *= s; return *this; }
	double dot(const Vec3 &o) const { return x * o.x + y * o.y + z * o.z; }
	Vec3 cross(const Vec3 &o) const { return { y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x }; }
	double len2() const { return dot(*this); }
	double len() const { return std::sqrt(len2()); }
	Vec3 norm() const { double l = len(); return l > 1e-12 ? *this / l : Vec3(); }
	Vec3 limit(double m) const { double l = len(); return l > m ? *this * (m / l) : *this; }
	Vec3 lerp(const Vec3 &o, double t) const { return *this + (o - *this) * t; }
	Vec3 rot_y(double a) const { double c = std::cos(a), s = std::sin(a); return { x * c + z * s, y, -x * s + z * c }; }
};
struct Vec2 {
	double x = 0, y = 0;
};
