#pragma once
#include <cmath>
#include <cstdint>

static const float PI = 3.14159265358979f;

struct v2 { float x, y; };
struct v3 {
    float x, y, z;
    v3 operator+(const v3& b) const { return {x + b.x, y + b.y, z + b.z}; }
    v3 operator-(const v3& b) const { return {x - b.x, y - b.y, z - b.z}; }
    v3 operator*(float s) const { return {x * s, y * s, z * s}; }
    v3 operator*(const v3& b) const { return {x * b.x, y * b.y, z * b.z}; }
    v3 operator-() const { return {-x, -y, -z}; }
    v3& operator+=(const v3& b) { x += b.x; y += b.y; z += b.z; return *this; }
    v3& operator-=(const v3& b) { x -= b.x; y -= b.y; z -= b.z; return *this; }
    v3& operator*=(float s) { x *= s; y *= s; z *= s; return *this; }
};
struct v4 { float x, y, z, w; };
// A position in the world: doubles, so a point a million blocks out still moves in steps far finer than a block
// (a float there only resolves 1/16 of a block). Offsets, velocities and directions stay v3; anything sent to the
// GPU is made relative to the render origin first (see rel() in bryce.h).
struct dv3 {
    double x = 0, y = 0, z = 0;
    dv3() = default;
    constexpr dv3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
    constexpr dv3(const v3& v) : x(v.x), y(v.y), z(v.z) {}  // (an offset or a small position: exact)
    dv3 operator+(const dv3& b) const { return {x + b.x, y + b.y, z + b.z}; }
    dv3 operator-(const dv3& b) const { return {x - b.x, y - b.y, z - b.z}; }
    dv3 operator*(double s) const { return {x * s, y * s, z * s}; }
    dv3& operator+=(const dv3& b) { x += b.x; y += b.y; z += b.z; return *this; }
    dv3& operator-=(const dv3& b) { x -= b.x; y -= b.y; z -= b.z; return *this; }
    v3 f() const { return {(float)x, (float)y, (float)z}; }  // only for differences of nearby points
};
inline double len(const dv3& a) { return std::sqrt(a.x * a.x + a.y * a.y + a.z * a.z); }
inline double clampd(double v, double a, double b) { return v < a ? a : (v > b ? b : v); }

inline float dot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline v3 cross(v3 a, v3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline float len(v3 a) { return std::sqrt(dot(a, a)); }
inline v3 norm(v3 a) { float l = len(a); return l > 1e-8f ? a * (1.0f / l) : v3{0, 1, 0}; }
inline float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline v3 lerp3(v3 a, v3 b, float t) { return a + (b - a) * t; }
inline float smoothstepf(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
inline v4 V4(v3 a, float w) { return {a.x, a.y, a.z, w}; }

// Column-major 4x4 matrix: m[col*4+row].
struct m4 {
    float m[16];
    static m4 identity() { m4 r{}; r.m[0] = r.m[5] = r.m[10] = r.m[15] = 1; return r; }
};

inline m4 operator*(const m4& a, const m4& b) {
    m4 r;
    for (int c = 0; c < 4; c++)
        for (int rr = 0; rr < 4; rr++) {
            float s = 0;
            for (int k = 0; k < 4; k++) s += a.m[k * 4 + rr] * b.m[c * 4 + k];
            r.m[c * 4 + rr] = s;
        }
    return r;
}
inline v4 mulv(const m4& a, v4 v) {
    return {a.m[0] * v.x + a.m[4] * v.y + a.m[8] * v.z + a.m[12] * v.w,
            a.m[1] * v.x + a.m[5] * v.y + a.m[9] * v.z + a.m[13] * v.w,
            a.m[2] * v.x + a.m[6] * v.y + a.m[10] * v.z + a.m[14] * v.w,
            a.m[3] * v.x + a.m[7] * v.y + a.m[11] * v.z + a.m[15] * v.w};
}
inline m4 translate(v3 t) { m4 r = m4::identity(); r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z; return r; }
inline m4 scale(v3 s) { m4 r{}; r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z; r.m[15] = 1; return r; }
// Maps local -Z to (sin a, 0, -cos a): "yaw" heading.
inline m4 rotY(float a) {
    m4 r = m4::identity();
    float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[2] = s; r.m[8] = -s; r.m[10] = c;
    return r;
}
inline m4 rotX(float a) {
    m4 r = m4::identity();
    float c = std::cos(a), s = std::sin(a);
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
}
inline m4 rotZ(float a) {
    m4 r = m4::identity();
    float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
    return r;
}
inline m4 TRS(v3 p, float yaw, v3 s) { return translate(p) * rotY(yaw) * scale(s); }
// Matrix whose local Y axis runs from a to b, X/Z axes scaled to width w (for cylinders/cones along a segment).
inline m4 segment(v3 a, v3 b, float w) {
    v3 y = b - a;
    v3 yn = norm(y);
    v3 helper = std::fabs(yn.y) < 0.9f ? v3{0, 1, 0} : v3{1, 0, 0};
    v3 x = norm(cross(helper, yn)) * w;
    v3 z = norm(cross(yn, x)) * w;
    m4 r{};
    r.m[0] = x.x; r.m[1] = x.y; r.m[2] = x.z;
    r.m[4] = y.x; r.m[5] = y.y; r.m[6] = y.z;
    r.m[8] = z.x; r.m[9] = z.y; r.m[10] = z.z;
    r.m[12] = a.x; r.m[13] = a.y; r.m[14] = a.z; r.m[15] = 1;
    return r;
}
inline m4 basis(v3 x, v3 y, v3 z, v3 p) {
    m4 r{};
    r.m[0] = x.x; r.m[1] = x.y; r.m[2] = x.z;
    r.m[4] = y.x; r.m[5] = y.y; r.m[6] = y.z;
    r.m[8] = z.x; r.m[9] = z.y; r.m[10] = z.z;
    r.m[12] = p.x; r.m[13] = p.y; r.m[14] = p.z; r.m[15] = 1;
    return r;
}

// Vulkan perspective: right-handed view, depth 0..1, Y flipped so +Y is up on screen.
inline m4 perspective(float fovy, float aspect, float n, float f) {
    float t = 1.0f / std::tan(fovy * 0.5f);
    m4 r{};
    r.m[0] = t / aspect;
    r.m[5] = -t;
    r.m[10] = f / (n - f);
    r.m[11] = -1;
    r.m[14] = n * f / (n - f);
    return r;
}
inline m4 lookDir(v3 eye, v3 f, v3 up) {
    f = norm(f);
    v3 s = norm(cross(f, up));
    v3 u = cross(s, f);
    m4 r = m4::identity();
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, eye); r.m[13] = -dot(u, eye); r.m[14] = dot(f, eye);
    return r;
}
inline m4 inverse(const m4& M) {
    const float* m = M.m;
    float inv[16];
    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];
    float det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    m4 r;
    float id = std::fabs(det) > 1e-20f ? 1.0f / det : 0.0f;
    for (int i = 0; i < 16; i++) r.m[i] = inv[i] * id;
    return r;
}

// Frustum planes from a view-projection matrix (Vulkan depth 0..1). Plane: n.xyz, d in w.
struct Frustum {
    v4 p[6];
    void fromVP(const m4& M) {
        auto row = [&](int i) { return v4{M.m[0 + i], M.m[4 + i], M.m[8 + i], M.m[12 + i]}; };
        v4 r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
        p[0] = {r3.x + r0.x, r3.y + r0.y, r3.z + r0.z, r3.w + r0.w};
        p[1] = {r3.x - r0.x, r3.y - r0.y, r3.z - r0.z, r3.w - r0.w};
        p[2] = {r3.x + r1.x, r3.y + r1.y, r3.z + r1.z, r3.w + r1.w};
        p[3] = {r3.x - r1.x, r3.y - r1.y, r3.z - r1.z, r3.w - r1.w};
        p[4] = r2;
        p[5] = {r3.x - r2.x, r3.y - r2.y, r3.z - r2.z, r3.w - r2.w};
        for (auto& q : p) {
            float l = std::sqrt(q.x * q.x + q.y * q.y + q.z * q.z);
            q.x /= l; q.y /= l; q.z /= l; q.w /= l;
        }
    }
    bool sphere(v3 c, float r) const {
        for (auto& q : p)
            if (q.x * c.x + q.y * c.y + q.z * c.z + q.w < -r) return false;
        return true;
    }
};

// Small fast RNG.
struct Rng {
    uint32_t s;
    explicit Rng(uint32_t seed = 1) : s(seed ? seed : 1) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (next() & 0xffffff) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * f(); }
    int irange(int a, int b) { return a + (int)(next() % (uint32_t)(b - a + 1)); }
};
inline uint32_t hash3(int x, int y, uint32_t s) {
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
