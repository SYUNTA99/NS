#pragma once

#include "NSlib/Core/CoreModuleSettings.h"
#include "NSlib/Core/Types.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    // 頂点やシェーダー定数に格納する浮動小数点の成分。
    struct Float2
    {
        float x = 0.0f;
        float y = 0.0f;
    };

    struct Float3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
    };

    struct Float4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;
    };

    struct Float4x4
    {
        float m[4][4]{};
    };

    static_assert(sizeof(Float2) == 8);
    static_assert(sizeof(Float3) == 12);
    static_assert(sizeof(Float4) == 16);
    static_assert(sizeof(Float4x4) == 64);

    inline constexpr float k_Pi = 3.14159265358979323846f;

    //! 単位の取り違えを型で防ぐ場合は ToRadians を使う
    [[nodiscard]] constexpr float DegreesToRadians(float deg) noexcept
    {
        return deg * (k_Pi / 180.0f);
    }

    //! 単位の取り違えを型で防ぐ場合は ToDegrees を使う
    [[nodiscard]] constexpr float RadiansToDegrees(float rad) noexcept
    {
        return rad * (180.0f / k_Pi);
    }

    struct Radians
    {
        float value;
    };

    struct Degrees
    {
        float value;
    };

    [[nodiscard]] constexpr Radians ToRadians(Degrees d) noexcept
    {
        return Radians{d.value * (k_Pi / 180.0f)};
    }

    [[nodiscard]] constexpr Degrees ToDegrees(Radians r) noexcept
    {
        return Degrees{r.value * (180.0f / k_Pi)};
    }

    [[nodiscard]] constexpr bool operator==(Radians a, Radians b) noexcept
    {
        return a.value == b.value;
    }
    [[nodiscard]] constexpr bool operator==(Degrees a, Degrees b) noexcept
    {
        return a.value == b.value;
    }

    template <typename T> [[nodiscard]] constexpr T Clamp(T value, T lo, T hi) noexcept
    {
        if (value < lo)
        {
            return lo;
        }
        if (value > hi)
        {
            return hi;
        }
        return value;
    }

    //! t は [0, 1] の範囲外もクランプせず外挿する
    [[nodiscard]] constexpr float Lerp(float a, float b, float t) noexcept
    {
        return a + (b - a) * t;
    }

    //! 両端で傾き 0 のエルミート補間
    [[nodiscard]] constexpr float SmoothStep(float t) noexcept
    {
        return t * t * (3.0f - 2.0f * t);
    }

    [[nodiscard]] constexpr uint32 NoiseHash(int32 position, uint32 seed) noexcept
    {
        constexpr uint32 k_Mix1 = 0xB5297A4Du;
        constexpr uint32 k_Mix2 = 0x68E31DA4u;
        constexpr uint32 k_Mix3 = 0x1B56C4E9u;
        uint32 mixed = static_cast<uint32>(position);
        mixed *= k_Mix1;
        mixed += seed;
        mixed ^= mixed >> 8;
        mixed += k_Mix2;
        mixed ^= mixed << 8;
        mixed *= k_Mix3;
        mixed ^= mixed >> 8;
        return mixed;
    }

    //! [-1, 1] の連続した 1 次元バリューノイズ
    [[nodiscard]] NS_CORE_API float ValueNoise1D(float x, uint32 seed) noexcept;

    [[nodiscard]] NS_CORE_API bool IsFinite(float value) noexcept;

    [[nodiscard]] NS_CORE_API bool IsPositiveFinite(float value) noexcept;

    [[nodiscard]] NS_CORE_API bool IsNonNegativeFinite(float value) noexcept;

    inline constexpr float k_Epsilon = 1e-4f;

    //! 臨界減衰のバネが止まった所から差の半分まで詰める時のωτ
    inline constexpr float k_CriticalSpringHalfOmegaTau = 1.678f;

    [[nodiscard]] NS_CORE_API bool IsNearlyZero(float value, float tolerance = k_Epsilon) noexcept;

    [[nodiscard]] NS_CORE_API bool IsNearlyEqual(float a, float b, float tolerance = k_Epsilon) noexcept;

    [[nodiscard]] NS_CORE_API bool IsPositive(float value) noexcept;

    [[nodiscard]] NS_CORE_API bool IsNonNegative(float value) noexcept;

    [[nodiscard]] NS_CORE_API bool IsGreaterThan(float a, float b) noexcept;

    [[nodiscard]] NS_CORE_API bool IsInRange(float value, float minVal, float maxVal) noexcept;

    //! t は [0, 1] にクランプされる
    [[nodiscard]] NS_CORE_API float EaseOutCubic(float t) noexcept;

    [[nodiscard]] NS_CORE_API bool HasPositiveMagnitude(float value, float minThreshold = k_Epsilon) noexcept;

    struct NS_CORE_API Vector2
    {
        float x = 0.0f;
        float y = 0.0f;

        constexpr Vector2() noexcept = default;
        constexpr Vector2(float xValue, float yValue) noexcept : x(xValue), y(yValue) {}
        explicit constexpr Vector2(const Float2& value) noexcept : Vector2(value.x, value.y) {}

        [[nodiscard]] constexpr Float2 ToFloat2() const noexcept { return {x, y}; }
        [[nodiscard]] constexpr bool operator==(const Vector2&) const noexcept = default;
        [[nodiscard]] constexpr Vector2 operator-() const noexcept { return {-x, -y}; }
        [[nodiscard]] constexpr Vector2 operator+(const Vector2& other) const noexcept { return {x + other.x, y + other.y}; }
        [[nodiscard]] constexpr Vector2 operator-(const Vector2& other) const noexcept { return {x - other.x, y - other.y}; }
        [[nodiscard]] constexpr Vector2 operator*(float factor) const noexcept { return {x * factor, y * factor}; }
        [[nodiscard]] constexpr Vector2 operator/(float divisor) const noexcept { return *this * (1.0f / divisor); }
        constexpr Vector2& operator+=(const Vector2& other) noexcept { return *this = *this + other; }
        constexpr Vector2& operator-=(const Vector2& other) noexcept { return *this = *this - other; }
        constexpr Vector2& operator*=(float factor) noexcept { return *this = *this * factor; }
        [[nodiscard]] friend constexpr Vector2 operator*(float factor, const Vector2& vector) noexcept
        {
            return vector * factor;
        }

        [[nodiscard]] float Length() const noexcept;
        [[nodiscard]] constexpr float Dot(const Vector2& other) const noexcept { return x * other.x + y * other.y; }
        [[nodiscard]] constexpr float LengthSquared() const noexcept { return Dot(*this); }
        void Normalize() noexcept;
        [[nodiscard]] static Vector2 Lerp(const Vector2& from, const Vector2& to, float alpha) noexcept;
    };

    [[nodiscard]] NS_CORE_API float Dot(const Vector2& a, const Vector2& b) noexcept;

    [[nodiscard]] NS_CORE_API bool IsNearlyZero(const Vector2& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept;

    struct NS_CORE_API Matrix;
    struct NS_CORE_API Quaternion;

    struct NS_CORE_API Vector3
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;

        constexpr Vector3() noexcept = default;
        constexpr Vector3(float xValue, float yValue, float zValue) noexcept : x(xValue), y(yValue), z(zValue) {}
        explicit constexpr Vector3(const Float3& value) noexcept : Vector3(value.x, value.y, value.z) {}

        [[nodiscard]] constexpr Float3 ToFloat3() const noexcept { return {x, y, z}; }
        [[nodiscard]] constexpr bool operator==(const Vector3&) const noexcept = default;
        [[nodiscard]] constexpr Vector3 operator-() const noexcept { return {-x, -y, -z}; }
        [[nodiscard]] constexpr Vector3 operator+(const Vector3& other) const noexcept
        {
            return {x + other.x, y + other.y, z + other.z};
        }
        [[nodiscard]] constexpr Vector3 operator-(const Vector3& other) const noexcept
        {
            return {x - other.x, y - other.y, z - other.z};
        }
        [[nodiscard]] constexpr Vector3 operator*(float factor) const noexcept { return {x * factor, y * factor, z * factor}; }
        [[nodiscard]] constexpr Vector3 operator*(const Vector3& other) const noexcept
        {
            return {x * other.x, y * other.y, z * other.z};
        }
        [[nodiscard]] constexpr Vector3 operator/(float divisor) const noexcept { return *this * (1.0f / divisor); }
        constexpr Vector3& operator+=(const Vector3& other) noexcept { return *this = *this + other; }
        constexpr Vector3& operator-=(const Vector3& other) noexcept { return *this = *this - other; }
        constexpr Vector3& operator*=(float factor) noexcept { return *this = *this * factor; }
        constexpr Vector3& operator/=(float divisor) noexcept { return *this = *this / divisor; }
        [[nodiscard]] friend constexpr Vector3 operator*(float factor, const Vector3& vector) noexcept
        {
            return vector * factor;
        }

        [[nodiscard]] float Dot(const Vector3& other) const noexcept;
        [[nodiscard]] Vector3 Cross(const Vector3& other) const noexcept;
        [[nodiscard]] float Length() const noexcept;
        [[nodiscard]] float LengthSquared() const noexcept;
        void Normalize() noexcept;

        [[nodiscard]] static Vector3 Min(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static Vector3 Max(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static float Distance(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static float DistanceSquared(const Vector3& a, const Vector3& b) noexcept;
        [[nodiscard]] static Vector3 Lerp(const Vector3& from, const Vector3& to, float alpha) noexcept;
        [[nodiscard]] static Vector3 Transform(const Vector3& point, const Matrix& matrix) noexcept;
        [[nodiscard]] static Vector3 Transform(const Vector3& vector, const Quaternion& rotation) noexcept;
        [[nodiscard]] static Vector3 TransformNormal(const Vector3& direction, const Matrix& matrix) noexcept;

        static const Vector3 Zero;
        static const Vector3 One;
        static const Vector3 UnitX;
        static const Vector3 UnitY;
        static const Vector3 UnitZ;
        static const Vector3 Up;
        static const Vector3 Forward;
    };

    [[nodiscard]] NS_CORE_API float Dot(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] NS_CORE_API Vector3 Cross(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] NS_CORE_API bool IsFinite(const Vector3& v) noexcept;

    [[nodiscard]] NS_CORE_API float MaxAbsComponent(const Vector3& v) noexcept;

    [[nodiscard]] NS_CORE_API bool IsNearlyZero(const Vector3& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept;

    //! 2 つの単位ベクトルがほぼ同じ向きか判定する
    [[nodiscard]] NS_CORE_API bool IsNearlyParallel(const Vector3& a, const Vector3& b, float tolerance = k_Epsilon) noexcept;

    [[nodiscard]] NS_CORE_API float HorizontalLengthSquared(const Vector3& v) noexcept;

    [[nodiscard]] NS_CORE_API float HorizontalLength(const Vector3& v) noexcept;

    [[nodiscard]] NS_CORE_API float DotHorizontal(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] NS_CORE_API Vector3 HorizontalPart(const Vector3& v) noexcept;

    //! XZ 平面上で from を Y 軸まわりに回して to へ重ねる角度
    [[nodiscard]] NS_CORE_API float SignedHorizontalAngle(const Vector3& from, const Vector3& to) noexcept;

    //! 2 つの単位ベクトルのなす角
    [[nodiscard]] NS_CORE_API float AngleBetweenUnit(const Vector3& a, const Vector3& b) noexcept;

    [[nodiscard]] NS_CORE_API bool IsNearlyZeroHorizontal(const Vector3& v, float toleranceSq = k_Epsilon * k_Epsilon) noexcept;

    [[nodiscard]] NS_CORE_API Vector3 UniformScale(float value) noexcept;

    [[nodiscard]] NS_CORE_API bool HasPositiveMagnitude(const Vector3& v, float minThresholdSq = k_Epsilon * k_Epsilon) noexcept;

    [[nodiscard]] NS_CORE_API bool HasPositiveMagnitudeHorizontal(const Vector3& v,
                                                             float minThresholdSq = k_Epsilon * k_Epsilon) noexcept;

    //! 長さが k_Epsilon 以下または非有限の場合は fallback を返す
    [[nodiscard]] NS_CORE_API Vector3 NormalizedOr(const Vector3& v, const Vector3& fallback) noexcept;

    //! v から単位法線 unitNormal 方向の成分を取り除いたベクトルを返す
    [[nodiscard]] NS_CORE_API Vector3 RejectUnit(const Vector3& v, const Vector3& unitNormal) noexcept;

    [[nodiscard]] NS_CORE_API bool TryNormalizeHorizontal(const Vector3& v, Vector3& outDirection) noexcept;

    //! 線分 p1-q1 と線分 p2-q2 の最も近い点どうしの距離の 2 乗
    [[nodiscard]] NS_CORE_API float SegmentSegmentDistanceSq(const Vector3& p1,
                                                        const Vector3& q1,
                                                        const Vector3& p2,
                                                        const Vector3& q2) noexcept;

    struct NS_CORE_API Vector4
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 0.0f;

        constexpr Vector4() noexcept = default;
        constexpr Vector4(float xValue, float yValue, float zValue, float wValue) noexcept
            : x(xValue), y(yValue), z(zValue), w(wValue) {}
        explicit constexpr Vector4(const Float4& value) noexcept : Vector4(value.x, value.y, value.z, value.w) {}

        [[nodiscard]] constexpr Float4 ToFloat4() const noexcept { return {x, y, z, w}; }
        [[nodiscard]] constexpr bool operator==(const Vector4&) const noexcept = default;
        [[nodiscard]] static Vector4 Transform(const Vector4& vector, const Matrix& matrix) noexcept;
    };

    struct NS_CORE_API Quaternion
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        constexpr Quaternion() noexcept = default;
        constexpr Quaternion(float xValue, float yValue, float zValue, float wValue) noexcept
            : x(xValue), y(yValue), z(zValue), w(wValue) {}
        explicit constexpr Quaternion(const Float4& value) noexcept
            : Quaternion(value.x, value.y, value.z, value.w) {}

        [[nodiscard]] constexpr bool operator==(const Quaternion&) const noexcept = default;
        [[nodiscard]] Quaternion operator*(const Quaternion& other) const noexcept;
        Quaternion& operator*=(const Quaternion& other) noexcept { return *this = *this * other; }
        [[nodiscard]] float Dot(const Quaternion& other) const noexcept;
        void Inverse(Quaternion& result) const noexcept;
        void Normalize() noexcept;
        [[nodiscard]] Vector3 ToEuler() const noexcept;

        [[nodiscard]] static Quaternion CreateFromAxisAngle(const Vector3& axis, float angle) noexcept;
        [[nodiscard]] static Quaternion CreateFromYawPitchRoll(float yaw, float pitch, float roll) noexcept;
        [[nodiscard]] static Quaternion CreateFromYawPitchRoll(const Vector3& angles) noexcept;
        [[nodiscard]] static Quaternion FromToRotation(const Vector3& from, const Vector3& to) noexcept;
        [[nodiscard]] static Quaternion Slerp(const Quaternion& from, const Quaternion& to, float alpha) noexcept;

        static const Quaternion Identity;
    };

    //! 度の Euler 角を Quaternion へ変換する
    [[nodiscard]] NS_CORE_API Quaternion EulerDegreesToQuaternion(const Vector3& eulerDegrees) noexcept;

    //! Quaternion を度の Euler 角へ変換する
    [[nodiscard]] NS_CORE_API Vector3 QuaternionToEulerDegrees(const Quaternion& rotation) noexcept;

    [[nodiscard]] NS_CORE_API Quaternion TurnUpTo(const Vector3& direction) noexcept;

    [[nodiscard]] NS_CORE_API Quaternion TurnNormalTo(const Vector3& direction) noexcept;

    // 行ベクトル v * M。アクターの前方は +Z。
    struct NS_CORE_API Matrix
    {
        float _11 = 1.0f, _12 = 0.0f, _13 = 0.0f, _14 = 0.0f;
        float _21 = 0.0f, _22 = 1.0f, _23 = 0.0f, _24 = 0.0f;
        float _31 = 0.0f, _32 = 0.0f, _33 = 1.0f, _34 = 0.0f;
        float _41 = 0.0f, _42 = 0.0f, _43 = 0.0f, _44 = 1.0f;

        constexpr Matrix() noexcept = default;
        constexpr Matrix(float m11, float m12, float m13, float m14,
                         float m21, float m22, float m23, float m24,
                         float m31, float m32, float m33, float m34,
                         float m41, float m42, float m43, float m44) noexcept
            : _11(m11), _12(m12), _13(m13), _14(m14), _21(m21), _22(m22), _23(m23), _24(m24),
              _31(m31), _32(m32), _33(m33), _34(m34), _41(m41), _42(m42), _43(m43), _44(m44)
        {}
        constexpr Matrix(const Vector3& first, const Vector3& second, const Vector3& third) noexcept
            : Matrix(first.x, first.y, first.z, 0.0f,
                     second.x, second.y, second.z, 0.0f,
                     third.x, third.y, third.z, 0.0f,
                     0.0f, 0.0f, 0.0f, 1.0f)
        {}
        explicit constexpr Matrix(const Float4x4& value) noexcept
            : Matrix(value.m[0][0], value.m[0][1], value.m[0][2], value.m[0][3],
                     value.m[1][0], value.m[1][1], value.m[1][2], value.m[1][3],
                     value.m[2][0], value.m[2][1], value.m[2][2], value.m[2][3],
                     value.m[3][0], value.m[3][1], value.m[3][2], value.m[3][3])
        {}

        [[nodiscard]] constexpr Float4x4 ToFloat4x4() const noexcept
        {
            return {{{_11, _12, _13, _14},
                     {_21, _22, _23, _24},
                     {_31, _32, _33, _34},
                     {_41, _42, _43, _44}}};
        }
        [[nodiscard]] constexpr bool operator==(const Matrix&) const noexcept = default;
        [[nodiscard]] Matrix operator*(const Matrix& other) const noexcept;
        Matrix& operator*=(const Matrix& other) noexcept { return *this = *this * other; }
        [[nodiscard]] constexpr Vector3 Translation() const noexcept { return {_41, _42, _43}; }
        [[nodiscard]] Matrix Invert() const noexcept;
        [[nodiscard]] bool Decompose(Vector3& scale, Quaternion& rotation, Vector3& translation) const noexcept;

        [[nodiscard]] static Matrix CreateScale(float x, float y, float z) noexcept;
        [[nodiscard]] static Matrix CreateScale(const Vector3& scale) noexcept
        {
            return CreateScale(scale.x, scale.y, scale.z);
        }
        [[nodiscard]] static Matrix CreateScale(float scale) noexcept { return CreateScale(scale, scale, scale); }
        [[nodiscard]] static Matrix CreateTranslation(float x, float y, float z) noexcept;
        [[nodiscard]] static Matrix CreateTranslation(const Vector3& position) noexcept
        {
            return CreateTranslation(position.x, position.y, position.z);
        }
        [[nodiscard]] static Matrix CreateRotationX(float angle) noexcept;
        [[nodiscard]] static Matrix CreateRotationY(float angle) noexcept;
        [[nodiscard]] static Matrix CreateFromQuaternion(const Quaternion& rotation) noexcept;
        [[nodiscard]] static Matrix CreateLookAt(const Vector3& eye, const Vector3& target, const Vector3& up) noexcept;
        [[nodiscard]] static Matrix CreatePerspectiveFieldOfView(float fovY, float aspect, float nearPlane,
                                                                  float farPlane) noexcept;

        static const Matrix Identity;
    };

    struct AffineDecomposition
    {
        Vector3 scale{1.0f, 1.0f, 1.0f};
        Quaternion rotation = Quaternion::Identity;
        Vector3 translation{0.0f, 0.0f, 0.0f};
    };

    [[nodiscard]] NS_CORE_API AffineDecomposition DecomposeAffine(const Matrix& matrix) noexcept;

    struct Color
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;

        constexpr Color() noexcept = default;
        constexpr Color(float red, float green, float blue, float alpha = 1.0f) noexcept
            : x(red), y(green), z(blue), w(alpha) {}
        explicit constexpr Color(const Vector3& rgb) noexcept : Color(rgb.x, rgb.y, rgb.z) {}
        explicit constexpr Color(const Vector4& rgba) noexcept : Color(rgba.x, rgba.y, rgba.z, rgba.w) {}

        [[nodiscard]] constexpr float R() const noexcept { return x; }
        [[nodiscard]] constexpr float G() const noexcept { return y; }
        [[nodiscard]] constexpr float B() const noexcept { return z; }
        [[nodiscard]] constexpr float A() const noexcept { return w; }
        [[nodiscard]] constexpr Vector3 ToVector3() const noexcept { return {x, y, z}; }
        [[nodiscard]] constexpr Vector4 ToVector4() const noexcept { return {x, y, z, w}; }
        [[nodiscard]] constexpr bool operator==(const Color&) const noexcept = default;
    };

    struct NS_CORE_API Ray
    {
        Vector3 position{};
        Vector3 direction = Vector3::Forward;

        [[nodiscard]] bool Intersects(const Vector3& a, const Vector3& b, const Vector3& c, float& distance) const noexcept;
    };

    struct Plane
    {
        float x = 0.0f;
        float y = 1.0f;
        float z = 0.0f;
        float w = 0.0f;
    };

    struct Size2D
    {
        int width;
        int height;
    };

    [[nodiscard]] constexpr bool operator==(Size2D a, Size2D b) noexcept
    {
        return a.width == b.width && a.height == b.height;
    }

    [[nodiscard]] constexpr float AspectRatio(Size2D s) noexcept
    {
        return static_cast<float>(s.width) / static_cast<float>(s.height);
    }
}
