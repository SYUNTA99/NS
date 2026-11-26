#pragma once

#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/CoreObject/Object.h"

#include "NSlib/Core/Types.h"
#include <functional>
#include <optional>
#include <string>
#include <utility>

namespace NS
{
    namespace Phys
    {
        struct Capsule;
    }
} // namespace NS

namespace NS
{
    //! センサーの形
    enum class HitSensorShape : int
    {
        Sphere = 0,  // 球
        Capsule = 1, // 根の上の向きに伸びるカプセル
        Box = 2,     // 根の向きの箱
    };

    //! 世界座標のセンサーの形。球とカプセルは線分と半径、箱は向きのある箱で持つ
    //! 重なりは物理エンジンを使わずにこの形同士で直に解く。順番に依らず、毎回同じ答になる
    struct SensorVolume
    {
        bool isBox = false;
        Vector3 a{0.0f, 0.0f, 0.0f}; // 線分の片端。球は a と b が同じ
        Vector3 b{0.0f, 0.0f, 0.0f}; // 線分のもう片端
        float radius = 0.0f;             // 線分からの半径。箱は 0
        OBB box{};                   // 箱の形。isBox の時だけ使う

        [[nodiscard]] static SensorVolume Sphere(const Vector3& center, float radius) noexcept;
        [[nodiscard]] static SensorVolume Capsule(const Phys::Capsule& capsule) noexcept;
        [[nodiscard]] static SensorVolume Box(const OBB& box) noexcept;

        //! 形を包む軸並行の箱
        [[nodiscard]] AABB Bounds() const noexcept;
        //! 形の中心
        [[nodiscard]] Vector3 Center() const noexcept;
    };

    //! 2 つの形が重なるか。触れているだけも重なりに数える
    [[nodiscard]] bool VolumesOverlap(const SensorVolume& lhs, const SensorVolume& rhs) noexcept;

    //! シーンへ登録するセンサーの基底。形状は派生、種類への応答は持ち主が決める
    class HitSensor : public Object
    {
    public:
        //! 持ち主・名前・種類を受けて作る。アクターのセンサーを作るのは HitSensorsObj の AddShape・AddFollow だけ
        HitSensor(SceneActor* owner, std::string name, uint8 kind) noexcept
            : m_name(std::move(name)), m_kind(kind), m_owner(owner)
        {}

        //! このセンサーを持つアクター。重なりを知らせる宛先
        [[nodiscard]] SceneActor* Host() const noexcept { return m_owner; }

        //! 持ち主の中でこのセンサーを指す名前。.actor の hitSensors のキーと、動作の入り切りが同じ名前で指す
        [[nodiscard]] const std::string& Name() const noexcept { return m_name; }

        //! 種類の値。0 は未設定で、種類の意味はゲーム側が定義する。作る時に決まり、後から変わらない
        [[nodiscard]] uint8 Kind() const noexcept { return m_kind; }

        //! 持ち主が出ている間だけ、ゲームの状態かアクションで上書きした状態を使う
        [[nodiscard]] bool IsValid() const noexcept { return m_validBySystem && m_actionValid.value_or(m_valid); }
        //! 調べる対象へ戻す
        void Validate() noexcept { m_valid = true; }
        //! 調べる対象から外す。飛んでいる間だけ当たらない物などに使う
        void Invalidate() noexcept { m_valid = false; }
        void SetActionValidity(std::optional<bool> valid) noexcept { m_actionValid = valid; }

        //! 持ち主が出ているか。作った時は偽で、HitSensorsObj の EnableAll・DisableAll が出入りに合わせて切り替える
        [[nodiscard]] bool IsValidBySystem() const noexcept { return m_validBySystem; }
        void ValidateBySystem() noexcept { m_validBySystem = true; }
        void InvalidateBySystem() noexcept { m_validBySystem = false; }

        //! 世界座標の形。rootWorld は持ち主の根の世界行列。持ち主を手元に持たない呼び手は HitSensorDirector::VolumeOf を使う
        [[nodiscard]] virtual SensorVolume WorldVolume(const Matrix& rootWorld) const noexcept = 0;

        NS_REFLECT_NONE(HitSensor, Object)

    private:
        std::string m_name;    // 持ち主の中の名前
        uint8 m_kind = 0;      // 種類の値。0 は未設定で、どの受け手も応じない
        bool m_valid = true;       // ゲームが外していないか
        bool m_validBySystem = false; // 持ち主が出ているか
        std::optional<bool> m_actionValid;
        SceneActor* m_owner = nullptr; // 持ち主 (非所有)
    };

    //! 独立した形状を持つセンサー。寸法は持ち主の世界スケールに従う
    class ShapeHitSensor final : public HitSensor
    {
    public:
        ShapeHitSensor(SceneActor* owner, std::string name, uint8 kind, HitSensorShape shape) noexcept
            : HitSensor(owner, std::move(name), kind), m_shape(shape)
        {}

        //! 球にする。半径は根のスケール前
        void SetSphere(float radius) noexcept;
        //! 根の上の向きに伸びるカプセルにする。halfHeight は中心から端の半球の中心まで
        void SetCapsule(float radius, float halfHeight) noexcept;
        //! 根の向きの箱にする。halfExtents は中心から各面まで
        void SetBox(const Vector3& halfExtents) noexcept;
        //! 形だけを決める。大きさは .actor の欄の値のまま
        void SetShape(HitSensorShape shape) noexcept { m_shape = shape; }

        [[nodiscard]] HitSensorShape Shape() const noexcept { return m_shape; }
        [[nodiscard]] float Radius() const noexcept { return m_radius; }
        [[nodiscard]] float HalfHeight() const noexcept { return m_halfHeight; }
        [[nodiscard]] const Vector3& BoxHalfExtents() const noexcept { return m_boxHalfExtents; }

        //! 根からの中心のずれ (根のローカル)
        void SetCenterOffset(const Vector3& offset) noexcept { m_centerOffset = offset; }
        [[nodiscard]] const Vector3& CenterOffset() const noexcept { return m_centerOffset; }

        //! 世界座標の形。大きさに根の世界のスケールを掛ける
        [[nodiscard]] SensorVolume WorldVolume(const Matrix& rootWorld) const noexcept override;

        // 形の大きさは .actor の値で調整できる。種類と形はクラスが決めるので出さない
        NS_REFLECT_BEGIN(ShapeHitSensor, HitSensor)
        NS_FIELD(m_radius, "半径")
        NS_FIELD(m_halfHeight, "半分の高さ")
        NS_FIELD(m_boxHalfExtents, "箱の半径")
        NS_FIELD(m_centerOffset, "中心オフセット")
        NS_REFLECT_END()

    private:
        HitSensorShape m_shape = HitSensorShape::Sphere;
        float m_radius = 0.5f;                          // 球とカプセルの半径 (スケール前)
        float m_halfHeight = 0.5f;                      // カプセルの中心から端の半球の中心まで (スケール前)
        Vector3 m_boxHalfExtents{0.5f, 0.5f, 0.5f}; // 箱の中心から各面まで (スケール前)
        Vector3 m_centerOffset{0.0f, 0.0f, 0.0f};   // 根からの中心のずれ
    };

    //! 持ち主の衝突形状を毎回読むセンサー。形状の写しや編集用の寸法は持たない
    class FollowHitSensor final : public HitSensor
    {
    public:
        //! 形を答える関数を受けて作る
        //! @param[in] volume 持ち主の Transform の世界行列から世界座標の形を返す関数。事前条件: 空でない。
        //! 空なら WorldVolume は根に長さ 0 の球を返し、NS_LOG_ERROR で知らせる
        FollowHitSensor(SceneActor* owner,
                        std::string name,
                        uint8 kind,
                        std::function<SensorVolume(const Matrix& rootWorld)> volume) noexcept;

        //! 世界座標の形。受けた関数へ rootWorld を渡し、その答えをそのまま返す
        [[nodiscard]] SensorVolume WorldVolume(const Matrix& rootWorld) const noexcept override;

        NS_REFLECT_NONE(FollowHitSensor, HitSensor)

    private:
        std::function<SensorVolume(const Matrix& rootWorld)> m_volume; // 持ち主の当たりの形を世界座標で返す関数
    };
} // namespace NS
