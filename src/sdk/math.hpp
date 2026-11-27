#pragma once
#include <cmath>

namespace ac {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kRadToDeg = 180.0f / kPi;
constexpr float kDegToRad = kPi / 180.0f;

struct Vec3 {
    float x = 0.0f, y = 0.0f, z = 0.0f;
};

inline Vec3 operator-(const Vec3& a, const Vec3& b) {
    return Vec3{a.x - b.x, a.y - b.y, a.z - b.z};
}

inline float dot2d(const Vec3& v) { return v.x * v.x + v.y * v.y; }

inline float length2d(const Vec3& v) { return std::sqrt(dot2d(v)); }

inline float length3d(const Vec3& v) {
    return std::sqrt(dot2d(v) + v.z * v.z);
}

inline bool finite(const Vec3& v) {
    return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z);
}

// Shortest signed difference between two angles in degrees.
inline float angleDelta(float target, float current) {
    float d = target - current;
    while (d > 180.0f) d -= 360.0f;
    while (d < -180.0f) d += 360.0f;
    return d;
}

} // namespace ac
