#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/Effect.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"

#include <initializer_list>
#include <memory>
#include <optional>
#include <vector>

namespace NS
{
    struct ActionItemStart;
    class ActionItemRun;
    class CameraManager;
    class EffectObj;
    namespace Phys
    {
        class PhysicsSystem;
    }
}

struct TerrainImpactItem
{
    std::string_view typeName = "TerrainImpact";
    std::string_view label = "衝突エフェクト";
    NS_REFLECT_VALUE(TerrainImpactItem)
    NS_SHARED("中心を出す", center);
    bool center = false;
    NS_SHARED("強さ", power, NS::FieldRange::NonNegative());
    float power = 1.0f;
    NS_SHARED("輪をカメラへ起こす割合", m_ringFaceCamera);
    float m_ringFaceCamera = 1.0f;
    NS_SHARED("核の留まりの上限フレーム", m_coreHoldMax);
    int m_coreHoldMax = 10;
    NS_SHARED("外れの核の留まりフレーム", m_wideCoreHoldLast);
    int m_wideCoreHoldLast = 1;
    NS_SHARED("中心の火花の開始フレーム", m_centerSparkStart);
    int m_centerSparkStart = 3;
    NS_SHARED("擦る火花の飛ぶ向きの重み", m_scrapeLaunchWeight);
    float m_scrapeLaunchWeight = 1.0f;
    NS_SHARED("擦る火花の上向きの重み", m_scrapeLiftWeight);
    float m_scrapeLiftWeight = 1.0f;
    NS_SHARED("輪の開始フレーム", m_ringStart);
    int m_ringStart = 3;
    NS_SHARED("輪の終了フレーム", m_ringEnd);
    int m_ringEnd = 10;
    NS_SHARED("光条の尾のフレーム", m_streakTailFrames);
    int m_streakTailFrames = 3;
    NS_SHARED("光条の薄れるフレーム", m_streakFadeFrames);
    int m_streakFadeFrames = 3;
    NS_SHARED("弾かれ線の遅れフレーム", m_recoilDelay);
    int m_recoilDelay = 4;
    NS_SHARED("輪の飛ぶ向きの重み", m_ringLaunchWeight);
    float m_ringLaunchWeight = 0.6f;
    NS_SHARED("床を探す深さ", m_floorProbeDrop);
    float m_floorProbeDrop = 3.0f;
    NS_SHARED("照りを浮かせる高さ", m_floorLift);
    float m_floorLift = 0.03f;
    NS_SHARED("核の資産", m_coreAsset);
    NS::Effect* m_coreAsset = nullptr;
    NS_SHARED("光条の資産", m_streakAsset);
    NS::Effect* m_streakAsset = nullptr;
    NS_SHARED("輪の資産", m_ringAsset);
    NS::Effect* m_ringAsset = nullptr;
    NS_SHARED("火花の資産", m_sparksAsset);
    NS::Effect* m_sparksAsset = nullptr;
    NS_SHARED("火の粉の資産", m_embersAsset);
    NS::Effect* m_embersAsset = nullptr;
    NS_SHARED("照りの資産", m_glowAsset);
    NS::Effect* m_glowAsset = nullptr;
    NS_SHARED("弾かれ線の資産", m_recoilAsset);
    NS::Effect* m_recoilAsset = nullptr;
    NS_SHARED("当たりの粉の資産", m_dustAsset);
    NS::Effect* m_dustAsset = nullptr;


    void Start(const NS::ActionItemStart& start) const;

};

struct ReboundFlightItem
{
    std::string_view typeName = "ReboundFlight";
    std::string_view label = "反動の尾";
    NS_REFLECT_VALUE(ReboundFlightItem)
    NS_SHARED("反動の尾の薄れるフレーム", m_reboundTrailFadeFrames);
    int m_reboundTrailFadeFrames = 8;
    NS_SHARED("反動の尾の最小横成分", m_reboundStreakMinAcross);
    float m_reboundStreakMinAcross = 0.8f / 1.3f;
    NS_SHARED("連続の成功 1 回目の飛び出しの大きさの倍率", m_flightScaleFirst, NS::FieldRange::NonNegative());
    float m_flightScaleFirst = 1.0f;
    NS_SHARED("連続の成功 2 回目の飛び出しの大きさの倍率", m_flightScaleSecond, NS::FieldRange::NonNegative());
    float m_flightScaleSecond = 1.0f;
    NS_SHARED("連続の成功 3 回目からの飛び出しの大きさの倍率", m_flightScaleThird, NS::FieldRange::NonNegative());
    float m_flightScaleThird = 1.0f;
    NS_SHARED("反動の尾の資産", m_reboundTrailAsset);
    NS::Effect* m_reboundTrailAsset = nullptr;

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;
    [[nodiscard]] float FlightScale(int chain) const noexcept;

};

struct DashTrailItem
{
    std::string_view typeName = "DashTrail";
    std::string_view label = "ダッシュの尾";
    NS_REFLECT_VALUE(DashTrailItem)
    NS_SHARED("ダッシュの尾の薄れるフレーム", m_dashTrailFadeFrames);
    int m_dashTrailFadeFrames = 6;
    NS_SHARED("ダッシュの尾の資産", m_dashTrailAsset);
    NS::Effect* m_dashTrailAsset = nullptr;

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

};

struct LandingDustItem
{
    std::string_view typeName = "LandingDust";
    std::string_view label = "着地の粉";
    NS_REFLECT_VALUE(LandingDustItem)
    NS_SHARED("着地の粉を浮かせる高さ", m_dustRingLift);
    float m_dustRingLift = 0.3f;
    NS_SHARED("着地の粉の資産", m_landDustAsset);
    NS::Effect* m_landDustAsset = nullptr;

    [[nodiscard]] std::unique_ptr<NS::ActionItemRun> Start(const NS::ActionItemStart& start) const;

};

struct DustLanding
{
    NS::Vector3 position{};
    float speed = 0.0f;
};

struct PlayerMotion;

struct TerrainHit
{
    NS::Vector3 contact;
    NS::Vector3 normal;
    NS::Vector3 incoming; // 当たる直前に進もうとした向き
    NS::Vector3 rebound;
    bool center = false;
    float power = 0.0f;
};

struct ImpactSelf
{
    NS::Vector3 position;
    NS::Vector3 foot;
    float radius = 0.0f;
    bool grounded = false;
    int stopFrames = 0;
};

//! 自機のエアダッシュ・地形の反動・着地のエフェクトを出すサブオブジェクト
class ReboundParticles : public NS::NonCopyable
{
public:
    //! 所有者のアクターの、エフェクトのサブオブジェクトと、シーンの CameraManager と、地形の PhysicsSystem を受けて覚える
    ReboundParticles(NS::EffectObj* effect,
                  NS::CameraManager* camera,
                  const NS::Phys::PhysicsSystem* collision) noexcept;

    void Reset();

    void RequestHit(const TerrainHit& hit, const TerrainImpactItem& item) noexcept;
    void RequestFlight(int chain, const ReboundFlightItem& item) noexcept;
    void RequestDash(const DashTrailItem& item) noexcept;

    [[nodiscard]] std::optional<DustLanding> Update(const PlayerMotion& motion, const ImpactSelf& self);

    //! 尾の +Y を速度方向へ向け、視線に近い時は輪郭の外へ見えるよう傾ける
    [[nodiscard]] NS::Vector3 ReboundTrailHeading(
        const NS::Vector3& velocity,
        const NS::Vector3& ballCenter,
        const std::optional<NS::Vector3>& cameraPosition) const noexcept;

private:
    TerrainImpactItem m_impact;
    ReboundFlightItem m_flight;
    DashTrailItem m_dash;

    struct HitPlan
    {
        bool active = false;
        TerrainHit hit;
        int startFrame = 0;
        int releaseFrame = -1;
        int holdLastFrame = 1;
        int sparkStartFrame = 0;
        bool hasFloor = false;
        NS::Vector3 floor;
        NS::Vector3 sparkDir;
        NS::Vector3 ringNormal;
        NS::Vector3 flightDir;
        NS::uint32 core = 0;
        NS::uint32 streak = 0;
        NS::uint32 ring = 0;
        NS::uint32 glow = 0;
        NS::uint32 sparks = 0;      // ヒットストップ中に演出を始め直した時に、前段階の火花を消すために保存する
        bool streakFading = false;
        bool sparksPlayed = false;
        bool embersPlayed = false;
        bool recoilPlayed = false;
        bool dustPlayed = false;
    };

    struct TimedStop
    {
        NS::uint32 id = 0;
        int frame = 0;
    };

    // 位置と向きに 1 つ出し、動的入力を 0 番から順に書く
    NS::uint32 Play(const NS::Effect* asset,
                    const NS::Vector3& position,
                    const NS::Quaternion& rotation,
                    std::initializer_list<float> inputs) const;
    // 親を止め、frames フレーム後に子も含めて消す
    void FadeOut(NS::uint32 id, int frames);
    void StopDueEffects();
    [[nodiscard]] bool FindFloor(const ImpactSelf& self, NS::Vector3& outFloor) const;

    void BeginHit(const ImpactSelf& self);
    void AimHit(const ImpactSelf& self, HitPlan& plan) const;
    void AdvanceHit(const ImpactSelf& self);
    void AdvanceHitCore(int frame);
    void AdvanceHitStreak(int frame);
    void AdvanceHitRing(int frame);
    void AdvanceHitRelease(const ImpactSelf& self);
    void FinishHeldEffects();
    void BeginFlight(const ImpactSelf& self, const PlayerMotion& motion);
    void AdvanceFlight(const ImpactSelf& self, const PlayerMotion& motion);
    void AdvanceDash(const ImpactSelf& self, const PlayerMotion& motion);
    [[nodiscard]] std::optional<DustLanding> AdvanceLanding(const ImpactSelf& self, const PlayerMotion& motion);
    [[nodiscard]] std::optional<NS::Vector3> CameraPosition() const;

    // 所有者のアクターのエフェクトのサブオブジェクトと、シーンの CameraManager と、地形の PhysicsSystem
    NS::EffectObj* m_effect = nullptr;
    NS::CameraManager* m_camera = nullptr;
    const NS::Phys::PhysicsSystem* m_collision = nullptr;
    HitPlan m_plan;
    int m_frame = 0;
    // RequestHit・RequestFlight の頼み
    bool m_hitRequested = false;
    bool m_flightRequested = false;
    float m_flightScale = 1.0f; // 最後に頼まれた飛び出しの、弾かれ線と反動の尾の大きさの倍率
    TerrainHit m_requestedHit;
    std::vector<TimedStop> m_timedStops;
    std::vector<NS::uint32> m_dusts;
    NS::uint32 m_reboundTrail = 0;
    int m_reboundTrailStartFrame = 0;
    NS::uint32 m_dashTrail = 0;
    bool m_dashRequested = false;
    NS::Vector3 m_dashDirection;
    bool m_landingArmed = false;
    bool m_awaitingLanding = false;
    float m_lastVerticalVelocity = 0.0f;
};
