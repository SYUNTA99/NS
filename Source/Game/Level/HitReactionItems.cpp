#include "Game/Level/HitReactionItems.h"

#include "Game/Level/BodyShake.h"
#include "Game/Level/CameraHitModifiers.h"
#include "Game/Level/GameScene.h"
#include "Game/Level/HitScreenDirector.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/IGet/IGetCamera.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <optional>

namespace GL
{
    namespace Level
    {
        namespace
        {
            // カメラのずれを始める。位置と注視点を同じだけずらし、向きは変えない。フレーム数 0 以下ならずらさない
            // 設定が壊れていれば知らせる。カメラの無い場面 (試しの台) は黙って何もしない
            // onScreen が真なら、画面へ写した向きへずらす。写した長さが minScreenShare 以下なら動かさない
            void StartCameraNudge(const NS::SceneActor* owner,
                                  const NS::Vector3& direction,
                                  const NS::Curve& distance,
                                  int frames,
                                  bool onScreen,
                                  float minScreenShare)
            {
                NS_ASSERT(Game, owner != nullptr, "StartCameraNudge: owner が null");
                if (frames <= 0 || owner->GetCameraManager() == nullptr)
                {
                    return;
                }
                if (!NS::AddCameraModifier(
                        owner, CameraNudgeModifier::Create(direction, distance, frames, onScreen, minScreenShare)))
                {
                    NS_LOG_WARN(Game,
                                "ずれの設定が壊れていて、ずらさなかった: 向き ({}, {}, {}) フレーム数 {}",
                                direction.x,
                                direction.y,
                                direction.z,
                                frames);
                }
            }

            // 持ち主から束を始めた位置 (衝突点) へ向かう、長さ 1 の向き。位置が持ち主と重なる時は 0 を返す
            NS::Vector3 TowardContact(const NS::HitReactionStart& start)
            {
                NS::Vector3 towardContact = start.position - start.owner.actor->TransformObj().Position();
                const float distance = towardContact.Length();
                if (!NS::HasPositiveMagnitude(distance))
                {
                    return NS::Vector3{};
                }
                return towardContact / distance;
            }
        } // namespace

        void HitShapeInfo::Start(const NS::HitReactionStart& start) const
        {
            if (start.owner.model == nullptr || start.length <= 0)
            {
                return;
            }
            // 相手への向きが決まらない時は、束を始めた位置へ向かう向きで潰す。地形に当てた時は相手のセンサーが無い。
            // それも決まらない時 (床と天井) は水平の倍率を掛けず、高さだけを変える
            NS::Vector3 alongDirection{};
            if (start.hasToward)
            {
                alongDirection = start.towardOther;
            }
            else
            {
                // 決まらなければ alongDirection は書かれず、ゼロのまま残る
                (void)NS::TryNormalizeHorizontal(start.position - start.owner.actor->TransformObj().Position(),
                                                 alongDirection);
            }
            start.reaction->AddRun(std::make_unique<BodyShapeRun>(*this, alongDirection, start.length));
        }

        void HitBodyShakeInfo::Start(const NS::HitReactionStart& start) const
        {
            const NS::SceneActor* actor = start.owner.actor;
            if (start.owner.model == nullptr || start.length <= 0 || !std::isfinite(amplitudePixels))
            {
                return;
            }
            const std::optional<NS::CameraPose> pose = NS::GetCameraViewPose(actor);
            if (!pose.has_value())
            {
                return;
            }
            // 画面の横を床に沿わせた向きで揺らし、最初は相手と逆の側へ振る。正面の相手は右から
            float firstSign = 1.0f;
            if (NS::HasPositiveMagnitude(NS::Dot(start.toOther, start.cameraRight)))
            {
                firstSign = -1.0f;
            }
            const float amplitudeMeters =
                NS::ScreenPixelsToMeters(amplitudePixels, *pose, actor->TransformObj().Position());
            start.reaction->AddRun(std::make_unique<BodyShakeRun>(
                *this, start.cameraRight, amplitudeMeters, start.length, start.seed, firstSign));
        }

        void HitBodyTremorInfo::Start(const NS::HitReactionStart& start) const
        {
            if (start.owner.model == nullptr || start.length <= 0)
            {
                return;
            }
            start.reaction->AddRun(
                std::make_unique<BodyTremorRun>(*this,
                                                start.position - start.owner.actor->TransformObj().Position(),
                                                start.length,
                                                start.bodyLength));
        }

        void HitCameraSinkInfo::Start(const NS::HitReactionStart& start) const
        {
            const NS::SceneActor* owner = start.owner.actor;
            if (start.length <= 0 || owner->GetCameraManager() == nullptr)
            {
                return;
            }
            // 束を始めた位置 (衝突点) へ向かう向きへ沈める。位置が持ち主と重なる時は向きが空で、下へ沈める
            // 跳ね返りは同じ持ち主の「沈みを戻す」で始まる。来なければ底のまま長さで終わる
            if (!NS::AddCameraModifier(owner, CameraSinkModifier::Create(*this, TowardContact(start), start.length)))
            {
                NS_LOG_WARN(Game,
                            "沈む揺れの設定が壊れていて、揺らさなかった: 深さ {} 震え {} 行き過ぎ {} フレーム数 {}",
                            bottomPixels,
                            tremblePixels,
                            overshootRatio,
                            start.length);
            }
        }

        void HitCameraSinkReleaseInfo::Start(const NS::HitReactionStart& start) const
        {
            ReleaseCameraSink(start.owner.actor);
        }

        void HitCameraStrainInfo::Start(const NS::HitReactionStart& start) const
        {
            const NS::SceneActor* owner = start.owner.actor;
            if (start.length <= 0 || owner->GetCameraManager() == nullptr)
            {
                return;
            }
            // 束を始めた位置 (衝突点) の向きへ押し込む。位置が持ち主と重なる時は向きが空で、画角だけを変える
            if (!NS::AddCameraModifier(owner, CameraStrainModifier::Create(*this, TowardContact(start), start.length)))
            {
                NS_LOG_WARN(Game,
                            "衝突の歪みの設定が壊れていて、始めなかった: 距離 {} 倍率 {} 発生の量 {} 深まるフレーム数 {}",
                            pushMeters,
                            peakZoom,
                            onsetStrain,
                            deepenFrames);
            }
        }

        void HitCameraStrainPeakInfo::Start(const NS::HitReactionStart& start) const
        {
            RushCameraStrainToPeak(start.owner.actor, start.length);
        }

        void HitCameraStrainReleaseInfo::Start(const NS::HitReactionStart& start) const
        {
            ReleaseCameraStrain(start.owner.actor, *this, start.length);
        }

        void HitZoomRollInfo::Start(const NS::HitReactionStart& start) const
        {
            const NS::SceneActor* owner = start.owner.actor;
            const int frames = std::max(start.length, 0);
            // 相手への向きが無い時は、画面の上端を右へ倒す
            NS::Vector3 rollDirection{1.0f, 0.0f, 0.0f};
            if (start.hasToward)
            {
                rollDirection = start.towardOther;
            }
            if (owner->GetCameraManager() == nullptr)
            {
                return;
            }
            if (!StartCameraZoomRoll(owner, *this, rollDirection, frames))
            {
                NS_LOG_WARN(Game,
                            "寄りと傾きの設定が壊れていて、寄せなかった: 倍率 {} 傾き {} 長さ {} 戻す {}",
                            zoom,
                            rollDegrees,
                            frames,
                            returnFrames);
            }
        }

        void HitCameraLurchInfo::Start(const NS::HitReactionStart& start) const
        {
            if (!start.hasToward)
            {
                return;
            }
            StartCameraNudge(start.owner.actor, start.towardOther, distance, start.length, false, 0.0f);
        }

        void HitCameraAwaySwayInfo::Start(const NS::HitReactionStart& start) const
        {
            if (!start.hasToward)
            {
                return;
            }
            StartCameraNudge(start.owner.actor, -start.towardOther, distance, start.length, true, minScreenShare);
        }

        void HitFlashInfo::Start(const NS::HitReactionStart& start) const
        {
            if (NS::Scene* scene = start.owner.actor->OwningScene())
            {
                scene->ScreenFlash().Start(start.owner.actor, start.length, alpha);
            }
        }

        void HitDistortionRingInfo::Start(const NS::HitReactionStart& start) const
        {
            HitScreenDirector* screen = HitScreenOf(start.owner.actor);
            if (screen == nullptr)
            {
                return;
            }
            screen->StartDistortionRing(start.owner.actor, *this, start.position, start.length);
        }

        void HitGroundWaveInfo::Start(const NS::HitReactionStart& start) const
        {
            HitScreenDirector* screen = HitScreenOf(start.owner.actor);
            if (screen == nullptr)
            {
                return;
            }
            screen->StartGroundWave(start.owner.actor, *this, start.position, start.length);
        }

        void HitOthersStopInfo::Start(const NS::HitReactionStart& start) const
        {
            if (NS::Scene* scene = start.owner.actor->OwningScene())
            {
                scene->RequestStopScene(start.owner.actor, start.length);
            }
        }

        NS_HIT_REACTION_ITEM(HitShapeInfo)
        NS_HIT_REACTION_ITEM(HitBodyShakeInfo)
        NS_HIT_REACTION_ITEM(HitBodyTremorInfo)
        NS_HIT_REACTION_ITEM(HitCameraSinkInfo)
        NS_HIT_REACTION_ITEM(HitCameraSinkReleaseInfo)
        NS_HIT_REACTION_ITEM(HitCameraStrainInfo)
        NS_HIT_REACTION_ITEM(HitCameraStrainPeakInfo)
        NS_HIT_REACTION_ITEM(HitCameraStrainReleaseInfo)
        NS_HIT_REACTION_ITEM(HitZoomRollInfo)
        NS_HIT_REACTION_ITEM(HitCameraLurchInfo)
        NS_HIT_REACTION_ITEM(HitCameraAwaySwayInfo)
        NS_HIT_REACTION_ITEM(HitFlashInfo)
        NS_HIT_REACTION_ITEM(HitDistortionRingInfo)
        NS_HIT_REACTION_ITEM(HitGroundWaveInfo)
        NS_HIT_REACTION_ITEM(HitOthersStopInfo)
    } // namespace Level
} // namespace GL
