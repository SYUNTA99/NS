#include "Game/Level/CameraHitModifiers.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/IGet/IGetCamera.h"
#include "NSlib/CoreObject/System/CameraManager.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace GL
{
    namespace Level
    {
        namespace
        {
            // 1 から 0 へ戻る減衰振動の、始めから elapsed フレーム後の値。半周期で -overshootRatio まで出る
            // overshootRatio は 0 より大きく 1 未満、periodFrames は 1 以上で呼ぶ
            float DampedReturnAt(float overshootRatio, int periodFrames, float elapsed) noexcept
            {
                const float pi = std::numbers::pi_v<float>;
                // 行き過ぎの割合から減衰比を出す
                const float logRatio = std::log(overshootRatio);
                const float damping = -logRatio / std::sqrt(pi * pi + logRatio * logRatio);
                const float dampedOmega = 2.0f * pi / static_cast<float>(periodFrames);
                const float omega = dampedOmega / std::sqrt(1.0f - damping * damping);
                return std::exp(-damping * omega * elapsed) *
                       (std::cos(dampedOmega * elapsed) +
                        damping / std::sqrt(1.0f - damping * damping) * std::sin(dampedOmega * elapsed));
            }
        } // namespace

        float CameraSinkPixelsAt(const HitCameraSinkInfo& info, int frames, int bounceStartFrame, int frame) noexcept
        {
            if (frame < 0 || frame >= frames)
            {
                return 0.0f;
            }
            const float pi = std::numbers::pi_v<float>;
            const float bottom = -info.bottomPixels;
            if (frame >= bounceStartFrame)
            {
                // 底から 0 へ戻る減衰振動にする。半周期で、行き過ぎの割合 × 底だけ逆へ出る
                return bottom * DampedReturnAt(info.overshootRatio,
                                               info.bouncePeriodFrames,
                                               static_cast<float>(frame - bounceStartFrame));
            }
            if (frame < info.sinkFrames)
            {
                return bottom *
                       std::sin(pi * 0.5f * static_cast<float>(frame + 1) / static_cast<float>(info.sinkFrames));
            }
            const int trembleFrame = frame - info.sinkFrames;
            if (trembleFrame < info.trembleFrames)
            {
                const float t = static_cast<float>(trembleFrame);
                const float fade = 1.0f - t / static_cast<float>(info.trembleFrames);
                return bottom + info.tremblePixels * fade *
                                    std::cos(2.0f * pi * t / static_cast<float>(info.tremblePeriodFrames));
            }
            return bottom;
        }

        std::unique_ptr<CameraSinkModifier> CameraSinkModifier::Create(const HitCameraSinkInfo& info,
                                                                       const NS::Vector3& towardContact,
                                                                       int frames)
        {
            // 壊れた値が姿へ流れると画面が消える。入口で捨てる
            if (!NS::IsNonNegativeFinite(info.bottomPixels) || !NS::IsNonNegativeFinite(info.tremblePixels) ||
                !std::isfinite(info.overshootRatio) || frames <= 0 || info.sinkFrames < 1 ||
                info.trembleFrames < 0 || info.tremblePeriodFrames < 1 || info.bouncePeriodFrames < 1 ||
                !NS::IsPositive(info.overshootRatio) || !NS::IsGreaterThan(1.0f, info.overshootRatio) ||
                !std::isfinite(info.referenceHeightPixels) || !NS::IsPositive(info.referenceHeightPixels) ||
                !NS::IsFinite(towardContact) || !NS::IsNonNegativeFinite(info.minScreenShare))
            {
                return nullptr;
            }
            std::unique_ptr<CameraSinkModifier> sink{new CameraSinkModifier()};
            sink->m_info = info;
            sink->m_towardContact = towardContact;
            sink->m_frames = frames;
            // 跳ね返りは Release で始まる。来なければ底のまま長さで終わる
            sink->m_bounceStartFrame = frames;
            return sink;
        }

        const void* CameraSinkModifier::StaticKind() noexcept
        {
            static const char kind = 0;
            return &kind;
        }

        float CameraSinkModifier::Pixels() const noexcept
        {
            return CameraSinkPixelsAt(m_info, m_frames, m_bounceStartFrame, Frame());
        }

        void CameraSinkModifier::Advance() noexcept
        {
            if (!m_releasePending)
            {
                return;
            }
            m_releasePending = false;
            m_bounceStartFrame = std::min(m_bounceStartFrame, Frame());
        }

        void CameraSinkModifier::Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept
        {
            // 沈む側を正にした、画面の座標 (幅も高さも 2) でのずれ
            const float sink = -Pixels() * 2.0f / m_info.referenceHeightPixels;
            // 奥へ向かう分を捨て、衝突点への向きを画面の右と上の成分にする
            const float right = NS::Dot(m_towardContact, axes.right);
            const float up = NS::Dot(m_towardContact, axes.up);
            const float onScreen = std::sqrt(right * right + up * up);
            if (!NS::IsGreaterThan(onScreen, m_info.minScreenShare))
            {
                // 向きが無い時と、ほぼ画面の奥を指す時は、画面の向きが決まらないので下へ沈める
                pose.screenOffset.y -= sink;
                return;
            }
            // 横も縦と同じ量を画面の座標でずらす。姿は画面の縦横比を持たないので、横長の画面では横のピクセル数が大きい
            pose.screenOffset.x += sink * right / onScreen;
            pose.screenOffset.y += sink * up / onScreen;
        }

        bool CameraSinkModifier::IsFinished() const noexcept { return Frame() >= m_frames; }

        std::unique_ptr<CameraStrainModifier> CameraStrainModifier::Create(const HitCameraStrainInfo& info,
                                                                           const NS::Vector3& towardContact,
                                                                           int frames)
        {
            // 壊れた値が姿へ流れると画面が消える。入口で捨てる
            if (!NS::IsFinite(towardContact) || !std::isfinite(info.pushMeters) || !std::isfinite(info.peakZoom) ||
                !NS::IsPositive(info.peakZoom) || !NS::IsNonNegativeFinite(info.onsetStrain) ||
                info.onsetStrain > 1.0f || info.delayFrames < 0 || info.deepenFrames < 1 || info.holdFrames < 0 ||
                info.restoreFrames < 0 || frames <= 0)
            {
                return nullptr;
            }
            if (!NS::IsNonNegativeFinite(info.springDamping) || info.springDamping > 1.0f ||
                !std::isfinite(info.sinkMeters) || !std::isfinite(info.tiltDegrees) ||
                !std::isfinite(info.tremorDegrees) || info.springPeriodFrames < 0)
            {
                return nullptr;
            }
            // 1 フレームずつ進めるばねの式は、1 フレームに進む角度が 1 ラジアン以上だと収まらない
            if (info.springPeriodFrames > 0 &&
                2.0f * std::numbers::pi_v<float> / static_cast<float>(info.springPeriodFrames) >= 1.0f)
            {
                return nullptr;
            }
            std::unique_ptr<CameraStrainModifier> strain{new CameraStrainModifier()};
            strain->m_info = info;
            strain->m_towardContact = towardContact;
            strain->m_frames = frames;
            return strain;
        }

        const void* CameraStrainModifier::StaticKind() noexcept
        {
            static const char kind = 0;
            return &kind;
        }

        void CameraStrainModifier::RushToPeak(int frames) noexcept
        {
            m_rushFrames = std::max(frames, 1);
            m_rushPending = true;
        }

        void CameraStrainModifier::Release(const HitCameraStrainReleaseInfo& info, int frames) noexcept
        {
            m_release = info;
            m_releaseFrames = std::max(frames, 1);
            m_releasePending = true;
        }

        float CameraStrainModifier::BodyOffset() const noexcept
        {
            if (m_info.springPeriodFrames <= 0)
            {
                return Strain();
            }
            return m_bodyOffset;
        }

        void CameraStrainModifier::Advance() noexcept
        {
            SwitchSegment();
            if (m_info.springPeriodFrames <= 0)
            {
                return;
            }
            // 歪みの量を荷重にして、ばねと減衰で体のずれを 1 フレーム進める。速さを先に進めてから位置へ足す
            const float omega = 2.0f * std::numbers::pi_v<float> / static_cast<float>(m_info.springPeriodFrames);
            m_bodyVelocity += omega * omega * (Strain() - m_bodyOffset) -
                              2.0f * m_info.springDamping * omega * m_bodyVelocity;
            m_bodyOffset += m_bodyVelocity;
        }

        void CameraStrainModifier::SwitchSegment() noexcept
        {
            // 戻し始めた後の「最大まで進める」は受けない
            if (m_segment == Segment::Release)
            {
                m_rushPending = false;
            }
            if (!m_rushPending && !m_releasePending)
            {
                return;
            }
            // 新しい区間は、前のフレームに描いた量から続ける。区間を替える前に読む
            const int drawnFrame = Frame() - 1;
            const float drawn = StrainAt(drawnFrame);
            if (m_releasePending)
            {
                m_segment = Segment::Release;
            }
            else
            {
                m_segment = Segment::Rush;
            }
            m_rushPending = false;
            m_releasePending = false;
            m_segmentStartFrame = drawnFrame;
            m_segmentFrom = drawn;
        }

        float CameraStrainModifier::ReleasedStrainAt(int elapsed) const noexcept
        {
            if (elapsed >= m_releaseFrames)
            {
                return 0.0f;
            }
            if (NS::IsPositive(m_release.overshootRatio) && NS::IsGreaterThan(1.0f, m_release.overshootRatio) &&
                m_release.periodFrames >= 1)
            {
                return m_segmentFrom *
                       DampedReturnAt(m_release.overshootRatio, m_release.periodFrames, static_cast<float>(elapsed));
            }
            const float t = static_cast<float>(elapsed) / static_cast<float>(m_releaseFrames);
            return m_segmentFrom * (1.0f - NS::SmoothStep(t));
        }

        float CameraStrainModifier::StrainAt(int frame) const noexcept
        {
            if (m_segment == Segment::Release)
            {
                return ReleasedStrainAt(frame - m_segmentStartFrame);
            }
            if (frame >= m_frames)
            {
                return 0.0f;
            }
            if (m_segment == Segment::Rush)
            {
                // 押した後は、2 乗の曲線で加速しながら 1 へ進める
                const float t = std::clamp(static_cast<float>(frame - m_segmentStartFrame) /
                                               static_cast<float>(m_rushFrames),
                                           0.0f,
                                           1.0f);
                return m_segmentFrom + (1.0f - m_segmentFrom) * t * t;
            }
            // 力が届くまでは動かさない
            const int arrived = frame - m_info.delayFrames;
            if (arrived < 0)
            {
                return 0.0f;
            }
            if (m_info.restoreFrames > 0 && arrived > m_info.deepenFrames + m_info.holdFrames)
            {
                // 最大で保った後は、戻す頼みが無くても自分で 0 へ戻る
                const float restored = static_cast<float>(arrived - m_info.deepenFrames - m_info.holdFrames) /
                                       static_cast<float>(m_info.restoreFrames);
                return 1.0f - NS::SmoothStep(std::clamp(restored, 0.0f, 1.0f));
            }
            // 力を受けた物の動き。届いた直後が一番速く、減速しながら 1 へ届く
            const float remaining =
                1.0f - std::clamp(static_cast<float>(arrived) / static_cast<float>(m_info.deepenFrames), 0.0f, 1.0f);
            return m_info.onsetStrain + (1.0f - m_info.onsetStrain) * (1.0f - remaining * remaining);
        }

        void CameraStrainModifier::Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept
        {
            const float strain = Strain();
            const float body = BodyOffset();
            // 押し込みと沈みは、位置と注視点を同じだけ動かす
            const NS::Vector3 shift =
                m_towardContact * (m_info.pushMeters * body) - axes.up * (m_info.sinkMeters * body);
            pose.position += shift;
            pose.target += shift;
            // のけぞりと荷重の震えは、注視点を上の軸へ動かして視線を回す。震えは荷重が掛かっている間だけ出る
            float pitchDegrees = m_info.tiltDegrees * body;
            if (m_info.tremorPeriodFrames >= 1)
            {
                pitchDegrees += m_info.tremorDegrees * std::clamp(strain, 0.0f, 1.0f) *
                                std::sin(2.0f * std::numbers::pi_v<float> * static_cast<float>(Frame()) /
                                         static_cast<float>(m_info.tremorPeriodFrames));
            }
            pose.target +=
                axes.up * ((pose.target - pose.position).Length() * std::tan(NS::DegreesToRadians(pitchDegrees)));
            // 行き過ぎる戻しの間は量が負になり、倍率は 1 を peakZoom と逆の側へ越える
            const float zoom = 1.0f + (m_info.peakZoom - 1.0f) * strain;
            if (NS::IsPositive(zoom))
            {
                pose.fovY = NS::Radians{2.0f * std::atan(std::tan(pose.fovY.value * 0.5f) / zoom)};
            }
        }

        bool CameraStrainModifier::IsStrainOver() const noexcept
        {
            if (m_segment == Segment::Release)
            {
                return Frame() - m_segmentStartFrame >= m_releaseFrames;
            }
            return Frame() >= m_frames;
        }

        bool CameraStrainModifier::IsFinished() const noexcept
        {
            if (!IsStrainOver())
            {
                return false;
            }
            if (m_info.springPeriodFrames <= 0)
            {
                return true;
            }
            // 荷重が抜けた後も、体が収まるまでは描き続ける
            return NS::IsNearlyZero(m_bodyOffset) && NS::IsNearlyZero(m_bodyVelocity);
        }

        std::unique_ptr<CameraZoomRollModifier> CameraZoomRollModifier::Create(const HitZoomRollInfo& info,
                                                                               int frames,
                                                                               float rollSign)
        {
            const bool finite = std::isfinite(info.zoom) && std::isfinite(info.rollDegrees);
            // 1 未満の倍率は画角を広げて画面を引く。0 以下は Modify が 0 で割る
            if (!finite || !NS::IsPositive(info.zoom) || frames < 0 || info.delayFrames < 0)
            {
                return nullptr;
            }

            float rollDirection = 1.0f;
            if (rollSign < 0.0f)
            {
                rollDirection = -1.0f;
            }
            std::unique_ptr<CameraZoomRollModifier> zoomRoll{new CameraZoomRollModifier()};
            zoomRoll->m_full = CameraZoomRoll{
                .zoom = info.zoom,
                .rollDegrees = info.rollDegrees * rollDirection,
            };
            // 長さのうち、末尾の戻すフレーム数を除いた分を保つ
            zoomRoll->m_returnFrames = std::clamp(info.returnFrames, 0, frames);
            zoomRoll->m_holdFrames = frames - zoomRoll->m_returnFrames;
            zoomRoll->m_delayFrames = info.delayFrames;
            return zoomRoll;
        }

        const void* CameraZoomRollModifier::StaticKind() noexcept
        {
            static const char kind = 0;
            return &kind;
        }

        CameraZoomRoll CameraZoomRollModifier::Current() const noexcept
        {
            const int frame = ZoomFrame();
            if (frame < 0 || frame >= m_holdFrames + m_returnFrames)
            {
                return CameraZoomRoll{};
            }
            if (frame < m_holdFrames)
            {
                return m_full;
            }

            // 重みを 1 - weight と weight に分けて掛けるので、戻しの最後のフレームで倍率 1・傾き 0 ちょうどになる
            const float t = static_cast<float>(frame - m_holdFrames + 1) / static_cast<float>(m_returnFrames);
            const float weight = NS::SmoothStep(t);
            return CameraZoomRoll{
                .zoom = m_full.zoom * (1.0f - weight) + weight,
                .rollDegrees = m_full.rollDegrees * (1.0f - weight),
            };
        }

        void CameraZoomRollModifier::Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept
        {
            const CameraZoomRoll zoomRoll = Current();
            if (zoomRoll.zoom != 1.0f)
            {
                pose.fovY = NS::Radians{2.0f * std::atan(std::tan(pose.fovY.value * 0.5f) / zoomRoll.zoom)};
            }
            if (zoomRoll.rollDegrees != 0.0f)
            {
                const float roll = NS::DegreesToRadians(zoomRoll.rollDegrees);
                pose.up = axes.up * std::cos(roll) + axes.right * std::sin(roll);
            }
        }

        bool CameraZoomRollModifier::IsFinished() const noexcept
        {
            return ZoomFrame() >= m_holdFrames + m_returnFrames;
        }

        std::unique_ptr<CameraNudgeModifier> CameraNudgeModifier::Create(const NS::Vector3& direction,
                                                                         const NS::Curve& distance,
                                                                         int frames,
                                                                         bool onScreen,
                                                                         float minScreenShare)
        {
            // 壊れた値が姿へ流れると画面が消える。入口で捨てる
            if (!NS::IsFinite(direction) || !NS::IsNearlyEqual(direction.Length(), 1.0f) || frames <= 0 ||
                distance.count > NS::Curve::k_MaxKeys || !std::isfinite(minScreenShare))
            {
                return nullptr;
            }
            // 下限が 0 以下だと、向きが画面の奥を真っすぐ指した時に Modify が 0 で割る
            if (onScreen && !NS::IsPositive(minScreenShare))
            {
                return nullptr;
            }
            for (NS::uint32 i = 0; i < distance.count; ++i)
            {
                const NS::Curve::Key& key = distance.keys[i];
                if (!std::isfinite(key.x) || !std::isfinite(key.y) || !std::isfinite(key.inTangent) ||
                    !std::isfinite(key.outTangent))
                {
                    return nullptr;
                }
            }
            std::unique_ptr<CameraNudgeModifier> nudge{new CameraNudgeModifier()};
            nudge->m_direction = direction;
            nudge->m_distance = distance;
            nudge->m_frames = frames;
            nudge->m_onScreen = onScreen;
            nudge->m_minScreenShare = minScreenShare;
            return nudge;
        }

        const void* CameraNudgeModifier::KindFor(bool onScreen) noexcept
        {
            static const char world = 0;
            static const char screen = 0;
            if (onScreen)
            {
                return &screen;
            }
            return &world;
        }

        float CameraNudgeModifier::Distance() const noexcept
        {
            if (Frame() >= m_frames)
            {
                return 0.0f;
            }
            return m_distance.Evaluate(static_cast<float>(Frame()));
        }

        void CameraNudgeModifier::Modify(NS::CameraPose& pose, const NS::CameraAxes& axes) const noexcept
        {
            NS::Vector3 direction = m_direction;
            if (m_onScreen)
            {
                // 奥へ向かう分を捨て、画面の右と上の成分だけを長さ 1 にする
                const float right = NS::Dot(direction, axes.right);
                const float up = NS::Dot(direction, axes.up);
                const float onScreen = std::sqrt(right * right + up * up);
                if (!NS::IsGreaterThan(onScreen, m_minScreenShare))
                {
                    return;
                }
                direction = axes.right * (right / onScreen) + axes.up * (up / onScreen);
            }
            const NS::Vector3 shift = direction * Distance();
            pose.position += shift;
            pose.target += shift;
        }

        bool CameraNudgeModifier::IsFinished() const noexcept { return Frame() >= m_frames; }

        bool StartCameraZoomRoll(const NS::IGetCamera* user,
                                 const HitZoomRollInfo& info,
                                 const NS::Vector3& rollDirection,
                                 int frames)
        {
            NS_ASSERT(Game, user != nullptr, "StartCameraZoomRoll: user が null");
            const NS::CameraManager* cameras = user->GetCameraManager();
            // 向きが壊れていると、倒す側が決まらない
            if (cameras == nullptr || !NS::IsFinite(rollDirection))
            {
                return false;
            }
            return NS::AddCameraModifier(user,
                                         CameraZoomRollModifier::Create(info, frames, cameras->SideSignOf(rollDirection)));
        }

        CameraZoomRoll CurrentCameraZoomRoll(const NS::CameraManager& cameras) noexcept
        {
            if (const CameraZoomRollModifier* zoomRoll = cameras.FindModifier<CameraZoomRollModifier>())
            {
                return zoomRoll->Current();
            }
            return CameraZoomRoll{};
        }

        void ReleaseCameraSink(const NS::IGetCamera* user) noexcept
        {
            NS_ASSERT(Game, user != nullptr, "ReleaseCameraSink: user が null");
            NS::CameraManager* cameras = user->GetCameraManager();
            if (cameras == nullptr)
            {
                return;
            }
            if (CameraSinkModifier* sink = cameras->FindModifierOf<CameraSinkModifier>(user))
            {
                sink->Release();
            }
        }

        void RushCameraStrainToPeak(const NS::IGetCamera* user, int frames) noexcept
        {
            NS_ASSERT(Game, user != nullptr, "RushCameraStrainToPeak: user が null");
            NS::CameraManager* cameras = user->GetCameraManager();
            if (cameras == nullptr)
            {
                return;
            }
            if (CameraStrainModifier* strain = cameras->FindModifierOf<CameraStrainModifier>(user))
            {
                strain->RushToPeak(frames);
            }
        }

        void ReleaseCameraStrain(const NS::IGetCamera* user, const HitCameraStrainReleaseInfo& info, int frames) noexcept
        {
            NS_ASSERT(Game, user != nullptr, "ReleaseCameraStrain: user が null");
            NS::CameraManager* cameras = user->GetCameraManager();
            if (cameras == nullptr)
            {
                return;
            }
            if (CameraStrainModifier* strain = cameras->FindModifierOf<CameraStrainModifier>(user))
            {
                strain->Release(info, frames);
            }
        }
    } // namespace Level
} // namespace GL
