#pragma once
#include <algorithm>
#include <array>
#include <cmath>

// Shared pure-C++ 3D vector, quaternion, TRS, and column-major Unity 4x4 matrix math.
// Zero Unity/Windows dependencies; deterministic and allocation-free.
namespace EiemMath3D {

using Vec3 = std::array<float, 3>;
using Quat = std::array<float, 4>;  // x, y, z, w
using Trs = std::array<float, 10>;  // px, py, pz, rx, ry, rz, rw, sx, sy, sz

inline constexpr float kPi = 3.14159265358979323846f;

inline Vec3 Add(const Vec3& a, const Vec3& b) noexcept {
  return {a[0] + b[0], a[1] + b[1], a[2] + b[2]};
}
inline Vec3 Sub(const Vec3& a, const Vec3& b) noexcept {
  return {a[0] - b[0], a[1] - b[1], a[2] - b[2]};
}
inline Vec3 Scale(const Vec3& v, float s) noexcept {
  return {v[0] * s, v[1] * s, v[2] * s};
}
inline float Dot(const Vec3& a, const Vec3& b) noexcept {
  return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}
inline Vec3 Cross(const Vec3& a, const Vec3& b) noexcept {
  return {a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]};
}
inline float LengthSq(const Vec3& v) noexcept { return Dot(v, v); }
inline float Length(const Vec3& v) noexcept { return std::sqrt(LengthSq(v)); }
inline Vec3 NormalizeVec(const Vec3& v, const Vec3& fallback = {0.f, 1.f, 0.f}) noexcept {
  const float len = Length(v);
  if (!(len > 1e-7f) || !std::isfinite(len)) return fallback;
  return {v[0] / len, v[1] / len, v[2] / len};
}
inline Vec3 Orthogonal(const Vec3& n) noexcept {
  const Vec3 ref = std::fabs(n[1]) < 0.9f ? Vec3{0.f, 1.f, 0.f} : Vec3{1.f, 0.f, 0.f};
  return NormalizeVec(Cross(n, ref), {1.f, 0.f, 0.f});
}

inline Quat QuatNormalize(const Quat& q) noexcept {
  const double n = std::sqrt(double(q[0]) * q[0] + double(q[1]) * q[1] +
                             double(q[2]) * q[2] + double(q[3]) * q[3]);
  if (!(n > 1e-9) || !std::isfinite(n)) return {0.f, 0.f, 0.f, 1.f};
  return {float(q[0] / n), float(q[1] / n), float(q[2] / n), float(q[3] / n)};
}
inline Quat QuatConj(const Quat& q) noexcept { return {-q[0], -q[1], -q[2], q[3]}; }
inline Quat QuatMul(const Quat& a, const Quat& b) noexcept {
  return QuatNormalize({
      a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1],
      a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0],
      a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3],
      a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2],
  });
}
inline Vec3 QuatRotate(const Quat& q, const Vec3& v) noexcept {
  const Vec3 u{q[0], q[1], q[2]};
  const float s = q[3];
  const Vec3 t = Scale(Cross(u, v), 2.f);
  return Add(Add(v, Scale(t, s)), Cross(u, t));
}
inline Quat QuatAxisAngle(const Vec3& axis, float radians) noexcept {
  const Vec3 a = NormalizeVec(axis, {0.f, 1.f, 0.f});
  const float half = radians * 0.5f;
  const float s = std::sin(half);
  return QuatNormalize({a[0] * s, a[1] * s, a[2] * s, std::cos(half)});
}
inline Quat YawQuat(float degrees) noexcept {
  return QuatAxisAngle({0.f, 1.f, 0.f}, degrees * (kPi / 180.f));
}
inline Quat QuatFromTo(const Vec3& fromRaw, const Vec3& toRaw) noexcept {
  const Vec3 from = NormalizeVec(fromRaw, {0.f, 1.f, 0.f});
  const Vec3 to = NormalizeVec(toRaw, {0.f, 1.f, 0.f});
  const float d = std::clamp(Dot(from, to), -1.f, 1.f);
  if (d > 0.999999f) return {0.f, 0.f, 0.f, 1.f};
  if (d < -0.999999f) return QuatAxisAngle(Orthogonal(from), kPi);
  const Vec3 c = Cross(from, to);
  return QuatNormalize({c[0], c[1], c[2], 1.f + d});
}
inline Quat QuatSlerp(Quat a, Quat b, float t) noexcept {
  t = std::clamp(t, 0.f, 1.f);
  a = QuatNormalize(a);
  b = QuatNormalize(b);
  double dot = double(a[0]) * b[0] + double(a[1]) * b[1] +
               double(a[2]) * b[2] + double(a[3]) * b[3];
  if (dot < 0.0) {
    dot = -dot;
    b = {-b[0], -b[1], -b[2], -b[3]};
  }
  if (dot > 0.9995) {
    return QuatNormalize({
        a[0] + (b[0] - a[0]) * t,
        a[1] + (b[1] - a[1]) * t,
        a[2] + (b[2] - a[2]) * t,
        a[3] + (b[3] - a[3]) * t,
    });
  }
  const double theta = std::acos(std::clamp(dot, -1.0, 1.0));
  const double sinTheta = std::sin(theta);
  const float w0 = float(std::sin((1.0 - t) * theta) / sinTheta);
  const float w1 = float(std::sin(t * theta) / sinTheta);
  return QuatNormalize({
      a[0] * w0 + b[0] * w1,
      a[1] * w0 + b[1] * w1,
      a[2] * w0 + b[2] * w1,
      a[3] * w0 + b[3] * w1,
  });
}

// Column-major 4x4 matrix matching Unity Matrix4x4 layout: m[col * 4 + row].
struct Mat4 {
  float m[16]{};
  float At(int row, int col) const noexcept { return m[col * 4 + row]; }
  float& At(int row, int col) noexcept { return m[col * 4 + row]; }
};

inline Mat4 IdentityMat4() noexcept {
  Mat4 out;
  out.At(0, 0) = 1.f;
  out.At(1, 1) = 1.f;
  out.At(2, 2) = 1.f;
  out.At(3, 3) = 1.f;
  return out;
}

inline Mat4 MulMat4(const Mat4& a, const Mat4& b) noexcept {
  Mat4 out;
  for (int c = 0; c < 4; ++c) {
    for (int r = 0; r < 4; ++r) {
      double s = 0.0;
      for (int k = 0; k < 4; ++k) s += double(a.At(r, k)) * double(b.At(k, c));
      out.At(r, c) = float(s);
    }
  }
  return out;
}

inline bool InvertAffineMat4(const Mat4& a, Mat4& out) noexcept {
  // General 4x4 Gauss-Jordan inverse (robust for any valid bindpose matrix).
  double aug[4][8]{};
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) aug[r][c] = double(a.At(r, c));
    aug[r][4 + r] = 1.0;
  }
  for (int col = 0; col < 4; ++col) {
    int pivot = col;
    double best = std::abs(aug[col][col]);
    for (int r = col + 1; r < 4; ++r) {
      if (std::abs(aug[r][col]) > best) {
        best = std::abs(aug[r][col]);
        pivot = r;
      }
    }
    if (best < 1e-10 || !std::isfinite(best)) return false;
    if (pivot != col) {
      for (int c = 0; c < 8; ++c) std::swap(aug[col][c], aug[pivot][c]);
    }
    const double invDiag = 1.0 / aug[col][col];
    for (int c = 0; c < 8; ++c) aug[col][c] *= invDiag;
    for (int r = 0; r < 4; ++r) {
      if (r == col) continue;
      const double f = aug[r][col];
      if (f == 0.0) continue;
      for (int c = 0; c < 8; ++c) aug[r][c] -= f * aug[col][c];
    }
  }
  for (int r = 0; r < 4; ++r) {
    for (int c = 0; c < 4; ++c) {
      if (!std::isfinite(aug[r][4 + c])) return false;
      out.At(r, c) = float(aug[r][4 + c]);
    }
  }
  return true;
}

inline bool DecomposeMat4ToTrs(const Mat4& mat, Vec3& pos, Quat& rot, Vec3& scale) noexcept {
  const double px = mat.At(0, 3), py = mat.At(1, 3), pz = mat.At(2, 3);
  double c0[3] = {mat.At(0, 0), mat.At(1, 0), mat.At(2, 0)};
  double c1[3] = {mat.At(0, 1), mat.At(1, 1), mat.At(2, 1)};
  double c2[3] = {mat.At(0, 2), mat.At(1, 2), mat.At(2, 2)};
  double sx = std::sqrt(c0[0] * c0[0] + c0[1] * c0[1] + c0[2] * c0[2]);
  double sy = std::sqrt(c1[0] * c1[0] + c1[1] * c1[1] + c1[2] * c1[2]);
  double sz = std::sqrt(c2[0] * c2[0] + c2[1] * c2[1] + c2[2] * c2[2]);
  if (!(sx > 1e-6) || !(sy > 1e-6) || !(sz > 1e-6) ||
      !std::isfinite(sx) || !std::isfinite(sy) || !std::isfinite(sz)) return false;
  for (int i = 0; i < 3; ++i) { c0[i] /= sx; c1[i] /= sy; c2[i] /= sz; }
  // Gram-Schmidt orthonormalization so non-uniform ancestor scale / shear
  // never feeds a skewed matrix into quaternion extraction.
  const double dot01 = c0[0] * c1[0] + c0[1] * c1[1] + c0[2] * c1[2];
  for (int i = 0; i < 3; ++i) c1[i] -= dot01 * c0[i];
  const double len1 = std::sqrt(c1[0] * c1[0] + c1[1] * c1[1] + c1[2] * c1[2]);
  if (len1 < 1e-6) return false;
  for (int i = 0; i < 3; ++i) c1[i] /= len1;
  double cross[3] = {
      c0[1] * c1[2] - c0[2] * c1[1],
      c0[2] * c1[0] - c0[0] * c1[2],
      c0[0] * c1[1] - c0[1] * c1[0],
  };
  const double det = cross[0] * c2[0] + cross[1] * c2[1] + cross[2] * c2[2];
  if (std::abs(det) < 1e-6) return false;
  if (det < 0.0) {
    sx = -sx;
    for (int i = 0; i < 3; ++i) { c0[i] = -c0[i]; cross[i] = -cross[i]; }
  }
  for (int i = 0; i < 3; ++i) c2[i] = cross[i];
  const double r00 = c0[0], r01 = c1[0], r02 = c2[0];
  const double r10 = c0[1], r11 = c1[1], r12 = c2[1];
  const double r20 = c0[2], r21 = c1[2], r22 = c2[2];
  double qx = 0.0, qy = 0.0, qz = 0.0, qw = 1.0;
  const double trace = r00 + r11 + r22;
  if (trace > 0.0) {
    const double s = std::sqrt((std::max)(0.0, trace + 1.0)) * 2.0;
    if (s < 1e-9) return false;
    qw = 0.25 * s;
    qx = (r21 - r12) / s;
    qy = (r02 - r20) / s;
    qz = (r10 - r01) / s;
  } else if (r00 > r11 && r00 > r22) {
    const double s = std::sqrt((std::max)(0.0, 1.0 + r00 - r11 - r22)) * 2.0;
    if (s < 1e-9) return false;
    qw = (r21 - r12) / s;
    qx = 0.25 * s;
    qy = (r01 + r10) / s;
    qz = (r02 + r20) / s;
  } else if (r11 > r22) {
    const double s = std::sqrt((std::max)(0.0, 1.0 + r11 - r00 - r22)) * 2.0;
    if (s < 1e-9) return false;
    qw = (r02 - r20) / s;
    qx = (r01 + r10) / s;
    qy = 0.25 * s;
    qz = (r12 + r21) / s;
  } else {
    const double s = std::sqrt((std::max)(0.0, 1.0 + r22 - r00 - r11)) * 2.0;
    if (s < 1e-9) return false;
    qw = (r10 - r01) / s;
    qx = (r02 + r20) / s;
    qy = (r12 + r21) / s;
    qz = 0.25 * s;
  }
  const double qLen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
  if (!(qLen > 1e-9) || !std::isfinite(qLen) ||
      !std::isfinite(px) || !std::isfinite(py) || !std::isfinite(pz)) return false;
  pos = {float(px), float(py), float(pz)};
  rot = {float(qx / qLen), float(qy / qLen), float(qz / qLen), float(qw / qLen)};
  scale = {float(sx), float(sy), float(sz)};
  return true;
}

inline Mat4 TrsToMat4(const Trs& s) noexcept {
  double qx = s[3], qy = s[4], qz = s[5], qw = s[6];
  const double qLen = std::sqrt(qx * qx + qy * qy + qz * qz + qw * qw);
  float x = 0.f, y = 0.f, z = 0.f, w = 1.f;
  if (qLen > 1e-9 && std::isfinite(qLen)) {
    x = float(qx / qLen);
    y = float(qy / qLen);
    z = float(qz / qLen);
    w = float(qw / qLen);
  }
  const float xx = x * x, yy = y * y, zz = z * z;
  const float xy = x * y, xz = x * z, yz = y * z;
  const float wx = w * x, wy = w * y, wz = w * z;
  const float sx = s[7], sy = s[8], sz = s[9];
  Mat4 m;
  m.At(0, 0) = (1.f - 2.f * (yy + zz)) * sx;
  m.At(1, 0) = (2.f * (xy + wz)) * sx;
  m.At(2, 0) = (2.f * (xz - wy)) * sx;
  m.At(3, 0) = 0.f;
  m.At(0, 1) = (2.f * (xy - wz)) * sy;
  m.At(1, 1) = (1.f - 2.f * (xx + zz)) * sy;
  m.At(2, 1) = (2.f * (yz + wx)) * sy;
  m.At(3, 1) = 0.f;
  m.At(0, 2) = (2.f * (xz + wy)) * sz;
  m.At(1, 2) = (2.f * (yz - wx)) * sz;
  m.At(2, 2) = (1.f - 2.f * (xx + yy)) * sz;
  m.At(3, 2) = 0.f;
  m.At(0, 3) = s[0];
  m.At(1, 3) = s[1];
  m.At(2, 3) = s[2];
  m.At(3, 3) = 1.f;
  return m;
}

inline Vec3 Mat4Pos(const Mat4& m) noexcept {
  return {m.At(0, 3), m.At(1, 3), m.At(2, 3)};
}

inline Quat Mat4Rot(const Mat4& m) noexcept {
  Vec3 p{}, sc{};
  Quat q{0.f, 0.f, 0.f, 1.f};
  if (DecomposeMat4ToTrs(m, p, q, sc)) return q;
  return {0.f, 0.f, 0.f, 1.f};
}

}  // namespace EiemMath3D
