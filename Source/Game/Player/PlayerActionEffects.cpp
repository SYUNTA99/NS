#include "Game/Player/PlayerActionEffects.h"

#include "Game/Player/PlayerStatus.h"
#include "Game/PlayerActor.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/ClassObjs/EffectObj.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include <algorithm>
#include <cmath>
#include <iterator>

namespace GL
{
    namespace Player
    {
        void TerrainImpactItem::Start(const NS::ActionItemStart& start) const
        {
            PlayerActor* player = NS::Cast<PlayerActor>(start.actor);
            if (player == nullptr || player->m_reboundParticles == nullptr)
            {
                return;
            }
            const TerrainReboundRecord& hit = player->AirDash().LastRebound();
            NS_ASSERT(Game, player->OwningScene() != nullptr, "TerrainImpactItem::Start: シーンに居ない");
            const NS::Vector3 normal =
                start.params.normal.value_or(-player->OwningScene()->GetCameraManager()->ForwardHorizontal());
            player->m_reboundParticles->RequestHit(TerrainHit{
                .contact = start.params.origin.value_or(player->TransformObj().Position()),
                .normal = normal,
                .incoming = start.params.normal ? hit.incoming : -normal,
                .rebound = start.params.normal ? hit.shifted : normal,
                .center = center,
                .power = power * start.params.scale,
            }, *this);
        }

        NS_ACTION_ITEM(TerrainImpactItem)
        NS_ACTION_ITEM(ReboundFlightItem)
        NS_ACTION_ITEM(DashTrailItem)
        NS_ACTION_ITEM(LandingDustItem)

        namespace
        {
            using NS::Quaternion;
            using NS::TurnNormalTo;
            using NS::TurnUpTo;
            using NS::Vector3;

            class ParticleItemRun final : public NS::ActionItemRun
            {
            public:
                ParticleItemRun(NS::SceneActor& actor, NS::uint32 effect) : m_actor(actor), m_effect(effect) {}
                void Sample(int) override {}
                void Stop() noexcept override { m_actor.GetEffect()->Stop(m_effect); }

            private:
                NS::SceneActor& m_actor;
                NS::uint32 m_effect;
            };

            // 素材の前 (+Z) を水平の向きへ回す。向きが決まらない時は回さない
            [[nodiscard]] Quaternion YawTo(const Vector3& horizontal) noexcept
            {
                if (!NS::HasPositiveMagnitudeHorizontal(horizontal))
                {
                    return Quaternion::Identity;
                }
                return Quaternion::CreateFromAxisAngle(Vector3{0.0f, 1.0f, 0.0f},
                                                       std::atan2(horizontal.x, horizontal.z));
            }

            [[nodiscard]] std::unique_ptr<NS::ActionItemRun> PlayParticle(
                NS::SceneActor* actor, const NS::Effect* asset, const Vector3& position, const Quaternion& rotation,
                float scale, std::optional<float> dynamicInput)
            {
                NS::EffectObj* effect = actor->GetEffect();
                if (effect == nullptr)
                {
                    return nullptr;
                }
                const NS::uint32 id = effect->Play(asset, position);
                if (id == 0)
                {
                    return nullptr;
                }
                effect->SetTransform(id, position, rotation, NS::UniformScale(scale));
                if (dynamicInput)
                {
                    effect->SetDynamicInput(id, 0, *dynamicInput);
                }
                return std::make_unique<ParticleItemRun>(*actor, id);
            }
        } // namespace

        std::unique_ptr<NS::ActionItemRun> ReboundFlightItem::Start(const NS::ActionItemStart& start) const
        {
            PlayerActor* player = NS::Cast<PlayerActor>(start.actor);
            if (player != nullptr && player->IsDashRebounding())
            {
                player->m_reboundParticles->RequestFlight(player->AirDash().ReboundChain(), *this);
                return nullptr;
            }
            NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "ReboundFlightItem::Start: シーンに居ない");
            const Vector3 direction =
                start.params.direction.value_or(start.actor->OwningScene()->GetCameraManager()->ForwardHorizontal());
            return PlayParticle(start.actor, m_reboundTrailAsset,
                                start.params.origin.value_or(start.actor->TransformObj().Position()),
                                TurnUpTo(direction), start.params.scale, std::nullopt);
        }

        std::unique_ptr<NS::ActionItemRun> DashTrailItem::Start(const NS::ActionItemStart& start) const
        {
            PlayerActor* player = NS::Cast<PlayerActor>(start.actor);
            if (player != nullptr && player->IsAirDashing())
            {
                player->m_reboundParticles->RequestDash(*this);
                return nullptr;
            }
            NS_ASSERT(Game, start.actor->OwningScene() != nullptr, "DashTrailItem::Start: シーンに居ない");
            const Vector3 direction =
                start.params.direction.value_or(start.actor->OwningScene()->GetCameraManager()->ForwardHorizontal());
            return PlayParticle(start.actor, m_dashTrailAsset,
                                start.params.origin.value_or(start.actor->TransformObj().Position()),
                                YawTo(direction), start.params.scale, start.params.scale);
        }

        std::unique_ptr<NS::ActionItemRun> LandingDustItem::Start(const NS::ActionItemStart& start) const
        {
            Vector3 position = start.params.origin.value_or(start.actor->TransformObj().Position());
            position.y += m_dustRingLift;
            return PlayParticle(start.actor, m_landDustAsset, position, Quaternion::Identity, 1.0f, start.params.scale);
        }

        float ReboundFlightItem::FlightScale(int chain) const noexcept
        {
            if (chain <= 0)
            {
                return 1.0f;
            }
            return PickByChainStage(chain, m_flightScaleFirst, m_flightScaleSecond, m_flightScaleThird);
        }

        void ReboundParticles::RequestFlight(int chain, const ReboundFlightItem& item) noexcept
        {
            m_flightRequested = true;
            m_flight = item;
            m_flightScale = item.FlightScale(chain);
        }

        ReboundParticles::ReboundParticles(NS::EffectObj* effect,
                                     NS::CameraManager* camera,
                                     const NS::Phys::PhysicsSystem* collision) noexcept
            : m_effect(effect), m_camera(camera), m_collision(collision)
        {
            NS_ASSERT(Game, effect != nullptr, "ReboundParticles: エフェクトを出す部品が空");
        }

        void ReboundParticles::Reset()
        {
            // 番号は EffectObj::Stop が一覧から外すので、先に控える
            std::vector<NS::uint32> playing;
            for (const NS::PlayingEffect& record : m_effect->Records())
            {
                playing.push_back(record.id);
            }
            for (const NS::uint32 id : playing)
            {
                m_effect->Stop(id);
            }
            m_plan = HitPlan{};
            m_hitRequested = false;
            m_flightRequested = false;
            m_flightScale = 1.0f;
            m_timedStops.clear();
            m_dusts.clear();
            m_reboundTrail = 0;
            m_dashTrail = 0;
            m_dashRequested = false;
            m_dashDirection = Vector3{};
            m_landingArmed = false;
            m_awaitingLanding = false;
            m_lastVerticalVelocity = 0.0f;
        }

        void ReboundParticles::RequestHit(const TerrainHit& hit, const TerrainImpactItem& item) noexcept
        {
            m_impact = item;
            m_requestedHit = hit;
            m_hitRequested = true;
        }

        void ReboundParticles::RequestDash(const DashTrailItem& item) noexcept
        {
            m_dash = item;
            m_dashRequested = true;
        }

        std::optional<DustLanding> ReboundParticles::Update(const PlayerMotion& motion, const ImpactSelf& self)
        {
            StopDueEffects();
            AdvanceDash(self, motion);
            if (m_hitRequested)
            {
                m_hitRequested = false;
                BeginHit(self);
            }
            if (m_flightRequested)
            {
                m_flightRequested = false;
                if (m_plan.active)
                {
                    m_plan.releaseFrame = m_frame;
                    BeginFlight(self, motion);
                }
            }
            AdvanceHit(self);
            AdvanceFlight(self, motion);
            ++m_frame;
            return AdvanceLanding(self, motion);
        }

        NS::uint32 ReboundParticles::Play(const NS::Effect* asset,
                                       const Vector3& position,
                                       const Quaternion& rotation,
                                       std::initializer_list<float> inputs) const
        {
            const NS::uint32 id = m_effect->Play(asset, position);
            if (id == 0)
            {
                return 0;
            }
            m_effect->SetTransform(id, position, rotation, NS::UniformScale(1.0f));
            int index = 0;
            for (const float value : inputs)
            {
                m_effect->SetDynamicInput(id, index, value);
                index = index + 1;
            }
            return id;
        }

        void ReboundParticles::FadeOut(NS::uint32 id, int frames)
        {
            if (id == 0)
            {
                return;
            }
            // 親を止めた後の子は置き直しても動かない (Effekseer は親の最後の姿で子を描く)
            m_effect->StopRoot(id);
            m_timedStops.push_back(TimedStop{.id = id, .frame = m_frame + std::max(frames, 1)});
        }

        void ReboundParticles::StopDueEffects()
        {
            for (const TimedStop& stop : m_timedStops)
            {
                if (m_frame >= stop.frame)
                {
                    m_effect->Stop(stop.id);
                }
            }
            std::erase_if(m_timedStops, [this](const TimedStop& stop) { return m_frame >= stop.frame; });
        }

        bool ReboundParticles::FindFloor(const ImpactSelf& self, Vector3& outFloor) const
        {
            const Vector3 down{0.0f, -1.0f, 0.0f};
            float distance = 0.0f;
            NS_ASSERT(Game, m_collision != nullptr, "ReboundParticles::FindFloor: シーンに居ないアクターで床を調べている");
            if (!m_collision->Raycast(self.position, down, m_impact.m_floorProbeDrop, distance))
            {
                return false;
            }
            outFloor = self.position + down * distance;
            outFloor.y += m_impact.m_floorLift;
            return true;
        }

        Vector3 ReboundParticles::ReboundTrailHeading(const Vector3& velocity,
                                                   const Vector3& ballCenter,
                                                   const std::optional<Vector3>& cameraPosition) const noexcept
        {
            const Vector3 heading = NS::NormalizedOr(velocity, Vector3{0.0f, 1.0f, 0.0f});
            if (!cameraPosition.has_value())
            {
                return heading;
            }
            const Vector3 sight = NS::NormalizedOr(ballCenter - cameraPosition.value(), Vector3{});
            if (!NS::HasPositiveMagnitude(sight))
            {
                return heading;
            }
            // 筋は飛ぶ向きの逆へ伸びる。視線と直角な成分が画面の上に写る向き、視線に沿う成分は奥行き
            const Vector3 back = heading * -1.0f;
            const float along = NS::Dot(back, sight);
            const Vector3 across = back - sight * along;
            const float acrossLength = across.Length();
            // 真っ直ぐ視線に沿って飛ぶ時は画面の上の向きが決まらないので起こさない
            const float minAcross = std::clamp(m_flight.m_reboundStreakMinAcross, 0.0f, 1.0f);
            if (acrossLength >= minAcross || !NS::HasPositiveMagnitude(acrossLength))
            {
                return heading;
            }
            // 画面の上の向きと、奥か手前かは保つ
            float keptAlong = std::sqrt(1.0f - minAcross * minAcross);
            if (along < 0.0f)
            {
                keptAlong = -keptAlong;
            }
            const Vector3 leaned = sight * keptAlong + across * (minAcross / acrossLength);
            return leaned * -1.0f;
        }

        void ReboundParticles::AimHit(const ImpactSelf& self, HitPlan& plan) const
        {
            const TerrainHit& hit = plan.hit;
            const Vector3 normal = NS::NormalizedOr(hit.normal, Vector3{0.0f, 1.0f, 0.0f});
            plan.sparkDir = normal;
            plan.holdLastFrame = std::max(m_impact.m_wideCoreHoldLast, 0);
            plan.sparkStartFrame = 0;
            if (hit.center)
            {
                // 核の留まりは止めと結ぶ。止めの短い当たりは明けの前に落ち始め、明けの後に光が残らない
                plan.holdLastFrame = std::max(1, std::min(m_impact.m_coreHoldMax, self.stopFrames - 1));
                plan.sparkStartFrame = std::max(m_impact.m_centerSparkStart, 0);
            }
            else
            {
                // 外れの段は、面に沿って滑った向きへ擦れた火花を出す。真っ直ぐ当てた時は滑りが無いので法線と上だけ
                const Vector3 slide = NS::NormalizedOr(NS::RejectUnit(hit.incoming, normal), Vector3{});
                plan.sparkDir = NS::NormalizedOr(
                    slide + normal * m_impact.m_scrapeLaunchWeight + Vector3{0.0f, m_impact.m_scrapeLiftWeight, 0.0f}, normal);
            }
            // 輪の法線は面の法線を残しつつカメラへ起こす。真横から見て縦の線に潰れない
            Vector3 toCamera{};
            const std::optional<Vector3> camera = CameraPosition();
            if (camera.has_value())
            {
                toCamera = NS::NormalizedOr(camera.value() - hit.contact, Vector3{});
            }
            plan.ringNormal = NS::NormalizedOr(normal * m_impact.m_ringLaunchWeight + toCamera * m_impact.m_ringFaceCamera, normal);
            plan.flightDir = NS::NormalizedOr(hit.rebound, normal);
            plan.hasFloor = FindFloor(self, plan.floor);
        }

        void ReboundParticles::BeginHit(const ImpactSelf& self)
        {
            // 前の当たりの層が残っていても、次の核は当たったフレームから出す。前の粉は親を止めて短くする
            FinishHeldEffects();
            // 反動の途中で次に当てたら、その反動はここで終わる。尾は輪ごと消す
            m_effect->Stop(m_reboundTrail);
            m_reboundTrail = 0;
            for (const NS::uint32 dust : m_dusts)
            {
                m_effect->StopRoot(dust);
            }
            m_dusts.clear();

            HitPlan plan;
            plan.active = true;
            plan.hit = m_requestedHit;
            plan.startFrame = m_frame;
            AimHit(self, plan);
            m_plan = plan;
            m_landingArmed = true;
            m_awaitingLanding = false;

            // 核の入力 0〜2 は段の色の節を選び、入力 3 は強さ。外れの段は入力 2
            const float power = plan.hit.power;
            if (plan.hit.center)
            {
                m_plan.core = Play(m_impact.m_coreAsset, plan.hit.contact, Quaternion::Identity, {1.0f, 0.0f, 0.0f, power});
            }
            else
            {
                m_plan.core = Play(m_impact.m_coreAsset, plan.hit.contact, Quaternion::Identity, {0.0f, 0.0f, 1.0f, power});
            }
            // 照りも当たったフレームから出す。板の法線 (+Z) を上へ向け、床に寝かせる
            if (plan.hit.center && plan.hasFloor)
            {
                m_plan.glow = Play(m_impact.m_glowAsset,
                                   plan.floor,
                                   TurnNormalTo(Vector3{0.0f, 1.0f, 0.0f}),
                                   {static_cast<float>(plan.holdLastFrame), power});
            }
        }

        void ReboundParticles::AdvanceHitCore(int frame)
        {
            if (m_plan.glow != 0 && frame >= m_plan.holdLastFrame)
            {
                m_effect->StopRoot(m_plan.glow);
                m_plan.glow = 0;
            }
            if (m_plan.core == 0)
            {
                return;
            }
            if (!m_plan.hit.center)
            {
                // 外れの核は留まりの次のフレームで消す
                if (frame > m_plan.holdLastFrame)
                {
                    m_effect->Stop(m_plan.core);
                    m_plan.core = 0;
                }
                return;
            }
            // 中心の核は留まりの最後のフレームに親を止め、素材の定義の落ちるフレーム数で薄れる
            if (frame >= m_plan.holdLastFrame)
            {
                m_effect->StopRoot(m_plan.core);
                m_plan.core = 0;
            }
        }

        void ReboundParticles::AdvanceHitStreak(int frame)
        {
            if (m_plan.hit.center && frame == 1)
            {
                m_plan.streak = Play(m_impact.m_streakAsset,
                                     m_plan.hit.contact,
                                     Quaternion::Identity,
                                     {static_cast<float>(m_plan.holdLastFrame), m_plan.hit.power});
            }
            if (m_plan.streak == 0)
            {
                return;
            }
            const int fadeStart = m_plan.holdLastFrame + std::max(m_impact.m_streakTailFrames, 0);
            if (frame >= fadeStart + std::max(m_impact.m_streakFadeFrames, 0))
            {
                m_effect->Stop(m_plan.streak);
                m_plan.streak = 0;
            }
            else if (frame >= fadeStart && !m_plan.streakFading)
            {
                m_plan.streakFading = true;
                m_effect->StopRoot(m_plan.streak);
            }
        }

        void ReboundParticles::AdvanceHitRing(int frame)
        {
            if (m_plan.hit.center && frame == std::max(m_impact.m_ringStart, 0))
            {
                m_plan.ring =
                    Play(m_impact.m_ringAsset, m_plan.hit.contact, TurnNormalTo(m_plan.ringNormal), {m_plan.hit.power});
            }
            if (m_plan.ring != 0 && frame >= m_impact.m_ringEnd)
            {
                m_effect->Stop(m_plan.ring);
                m_plan.ring = 0;
            }
        }

        void ReboundParticles::AdvanceHitRelease(const ImpactSelf& self)
        {
            // 自機の側は飛び出すフレームから。当たったフレームに面の側、飛び出すフレームに自機の側が出て、
            // 作用と反作用の順に読める
            if (m_plan.releaseFrame < 0)
            {
                return;
            }
            const float power = m_plan.hit.power;
            if (!m_plan.dustPlayed && m_frame == m_plan.releaseFrame)
            {
                m_plan.dustPlayed = true;
                if (m_plan.hasFloor)
                {
                    // 入力 2 と 3 は、粉を自機から離す水平の向き (当たった面の側)。入力 1 は相手の重さの平方根で、地形は 1
                    const Vector3 away =
                        NS::NormalizedOr(Vector3{-m_plan.hit.normal.x, 0.0f, -m_plan.hit.normal.z}, Vector3{});
                    m_dusts.push_back(
                        Play(m_impact.m_dustAsset, m_plan.floor, Quaternion::Identity, {power, 1.0f, away.x, away.z}));
                }
            }
            const bool recoilDue = !m_plan.recoilPlayed && m_frame >= m_plan.releaseFrame + m_impact.m_recoilDelay;
            if (!recoilDue)
            {
                return;
            }
            m_plan.recoilPlayed = true;
            // 外れの段には、弾き返された事を示す線を出さない
            if (m_plan.hit.center)
            {
                // 衝突点から出すと動く向きを読み違えやすいので、飛ぶ向きの逆の玉の表面から線を出す
                const Vector3 recoilOrigin = self.position - m_plan.flightDir * self.radius;
                const Quaternion rotation = TurnUpTo(m_plan.flightDir);
                const NS::uint32 recoil = Play(m_impact.m_recoilAsset, recoilOrigin, rotation, {power});
                if (recoil != 0)
                {
                    m_effect->SetTransform(recoil, recoilOrigin, rotation, NS::UniformScale(m_flightScale));
                }
            }
        }

        void ReboundParticles::AdvanceHit(const ImpactSelf& self)
        {
            if (!m_plan.active)
            {
                return;
            }
            const int frame = m_frame - m_plan.startFrame;
            const float power = m_plan.hit.power;
            if (!m_plan.sparksPlayed && frame >= m_plan.sparkStartFrame)
            {
                m_plan.sparksPlayed = true;
                // 入力 2 は、擦れた火花の形にするか
                float scrape = 1.0f;
                if (m_plan.hit.center)
                {
                    scrape = 0.0f;
                }
                m_plan.sparks =
                    Play(m_impact.m_sparksAsset, m_plan.hit.contact, TurnUpTo(m_plan.sparkDir), {power, power, scrape});
            }
            // 火の粉は核が落ちるフレームに、衝突点から新しく出す
            if (!m_plan.embersPlayed && m_plan.hit.center && frame >= m_plan.holdLastFrame + 1)
            {
                m_plan.embersPlayed = true;
                (void)Play(m_impact.m_embersAsset, m_plan.hit.contact, TurnUpTo(m_plan.sparkDir), {power, power});
            }
            AdvanceHitCore(frame);
            AdvanceHitStreak(frame);
            AdvanceHitRing(frame);
            AdvanceHitRelease(self);

            const bool held = m_plan.core != 0 || m_plan.streak != 0 || m_plan.ring != 0 || m_plan.glow != 0;
            const bool embersDone = m_plan.embersPlayed || !m_plan.hit.center;
            if (!held && embersDone && m_plan.recoilPlayed && m_plan.dustPlayed)
            {
                m_plan.active = false;
            }
        }

        void ReboundParticles::BeginFlight(const ImpactSelf& self, const PlayerMotion& motion)
        {
            m_plan.flightDir = NS::NormalizedOr(motion.velocity, m_plan.flightDir);
            m_effect->Stop(m_reboundTrail);
            m_reboundTrail = 0;
            // 外れの段は弾かれた手応えを出さない。尾の輪と筋は弾き返された絵に見える
            if (!motion.dashRebounding || !m_plan.hit.center)
            {
                return;
            }
            const Vector3 heading = ReboundTrailHeading(motion.velocity, self.position, CameraPosition());
            m_reboundTrail = Play(m_flight.m_reboundTrailAsset, self.position, TurnUpTo(heading), {});
            m_reboundTrailStartFrame = m_frame;
            if (m_reboundTrail != 0)
            {
                m_effect->SetTransform(m_reboundTrail,
                                       self.position,
                                       TurnUpTo(heading),
                                       NS::UniformScale(m_flightScale));
            }
        }

        void ReboundParticles::AdvanceFlight(const ImpactSelf& self, const PlayerMotion& motion)
        {
            if (m_reboundTrail == 0 || m_frame == m_reboundTrailStartFrame)
            {
                return;
            }
            if (!motion.dashRebounding || self.grounded)
            {
                FadeOut(m_reboundTrail, m_flight.m_reboundTrailFadeFrames);
                m_reboundTrail = 0;
                return;
            }
            const Vector3 heading = ReboundTrailHeading(motion.velocity, self.position, CameraPosition());
            m_effect->SetTransform(m_reboundTrail, self.position, TurnUpTo(heading), NS::UniformScale(m_flightScale));
        }

        void ReboundParticles::AdvanceDash(const ImpactSelf& self, const PlayerMotion& motion)
        {
            if (motion.airDashing && NS::HasPositiveMagnitudeHorizontal(motion.velocity))
            {
                m_dashDirection = Vector3{motion.velocity.x, 0.0f, motion.velocity.z};
            }
            if (m_dashRequested && motion.airDashing)
            {
                FadeOut(m_dashTrail, m_dash.m_dashTrailFadeFrames);
                // 入力 0 は尾の濃さ。溜めの無いエアダッシュは一番濃い 1
                m_dashTrail = Play(m_dash.m_dashTrailAsset, self.position, YawTo(m_dashDirection), {1.0f});
            }
            else if (m_dashTrail != 0 && !motion.airDashing)
            {
                // 面に当たったフレームと、当たらずに終わったフレームに薄れ始める
                FadeOut(m_dashTrail, m_dash.m_dashTrailFadeFrames);
                m_dashTrail = 0;
            }
            else if (m_dashTrail != 0)
            {
                m_effect->SetTransform(m_dashTrail, self.position, YawTo(m_dashDirection), NS::UniformScale(1.0f));
            }
            m_dashRequested = false;
        }

        std::optional<DustLanding> ReboundParticles::AdvanceLanding(const ImpactSelf& self, const PlayerMotion& motion)
        {
            std::optional<DustLanding> landing;
            if (!self.grounded)
            {
                if (m_landingArmed)
                {
                    m_landingArmed = false;
                    m_awaitingLanding = true;
                }
            }
            else if (m_awaitingLanding)
            {
                m_awaitingLanding = false;
                // このフレームの縦の速さは既に 0 なので、前のフレームの控えで測る
                const float fallSpeed = std::max(-m_lastVerticalVelocity, 0.0f);
                landing = DustLanding{self.foot, fallSpeed};
            }
            else if (m_landingArmed && self.stopFrames <= 0 && motion.velocity.y <= 0.0f)
            {
                // 当たった後に宙へ出ないまま止めが明けた。後の、当たりと関係の無い着地で粉を出さない
                m_landingArmed = false;
            }
            m_lastVerticalVelocity = motion.velocity.y;
            return landing;
        }

        std::optional<Vector3> ReboundParticles::CameraPosition() const
        {
            // 揺れを掛ける前の位置。輪と尾は世界に置く物なので、揺れの間に向きが震えない
            NS_ASSERT(Game, m_camera != nullptr, "ReboundParticles::CameraPosition: シーンに居ない自機で呼んだ");
            const std::optional<NS::CameraPose> pose = m_camera->ViewPose();
            if (!pose.has_value())
            {
                return std::nullopt;
            }
            return pose->position;
        }

        void ReboundParticles::FinishHeldEffects()
        {
            if (!m_plan.active)
            {
                return;
            }
            m_effect->StopRoot(m_plan.core);
            m_effect->StopRoot(m_plan.glow);
            m_effect->Stop(m_plan.streak);
            m_effect->Stop(m_plan.ring);
            // 止めの間の押しで束を始め直した時に、外れの段の擦れた火花が中心の段の火花と重ならない
            m_effect->Stop(m_plan.sparks);
            m_plan = HitPlan{};
        }
    } // namespace Player
} // namespace GL
