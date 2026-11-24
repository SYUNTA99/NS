#include "Game/Level/BodyShake.h"

#include "NSlib/CoreObject/ClassObjs/Model.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/CoreObject/System/CameraManager.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>

namespace GL
{
    namespace Level
    {
        namespace
        {
            // 点の無い曲線は元の形の 1。0 を返すと描く形が消える
            [[nodiscard]] float ShapeFactor(const NS::Curve& curve, float frame) noexcept
            {
                if (curve.count == 0)
                {
                    return 1.0f;
                }
                return curve.Evaluate(frame);
            }
        } // namespace

        float BodyShakeReach(int frame, int length, float amplitude) noexcept
        {
            if (length <= 0 || frame < 1 || frame >= length)
            {
                return 0.0f;
            }
            return amplitude * (1.0f - static_cast<float>(frame) / static_cast<float>(length));
        }

        NS::Vector3 BodyShakeRun::OffsetAt(int frame) const noexcept
        {
            const float reach = BodyShakeReach(frame, m_length, m_amplitude);
            if (m_length <= 0 || frame < 1 || frame >= m_length)
            {
                return NS::Vector3{};
            }
            // 振れ幅だけをばらつかせ、左右の入れ替わりは乱さない。乱すと止まって見えるフレームができる
            // 0〜1 の外は、包みを超えるか最初の向きが逆になるので収める
            const float amount = std::clamp(m_info.amplitudeSpread, 0.0f, 1.0f);
            const float spread = (1.0f - amount) + amount * static_cast<float>(NS::NoiseHash(frame, m_seed)) *
                                                       (1.0f / static_cast<float>(std::numeric_limits<NS::uint32>::max()));
            float sign = 1.0f;
            if (m_firstSign < 0.0f)
            {
                sign = -1.0f;
            }
            // 1 フレームごとの入れ替えは 1 秒に 30 往復で、ちらつきに見える。数フレーム同じ側に留めると揺れと読める
            const int flip = std::max(m_info.flipFrames, 1);
            if (((frame - 1) / flip) % 2 == 1)
            {
                sign = -sign;
            }
            // 直線で弱める。2 乗だと止めの半分で 4 分の 1 まで落ち、大きく振れるのが白と火花に隠れる最初だけになる
            return m_axis * (reach * spread * sign);
        }

        NS::Vector3 BodyShapeRun::ScaleAt(int frame) const noexcept
        {
            const float x = static_cast<float>(frame);
            const float alongFactor = ShapeFactor(m_info.along, x);
            const float sideFactor = ShapeFactor(m_info.side, x);
            const float dx2 = m_alongDirection.x * m_alongDirection.x;
            const float dz2 = m_alongDirection.z * m_alongDirection.z;
            return NS::Vector3{1.0f + (alongFactor - 1.0f) * dx2 + (sideFactor - 1.0f) * dz2,
                               ShapeFactor(m_info.height, x),
                               1.0f + (alongFactor - 1.0f) * dz2 + (sideFactor - 1.0f) * dx2};
        }

        std::array<NS::Vector4, 4> BodyTremor::DrawValues() const noexcept
        {
            return {NS::Vector4{contactOffset.x, contactOffset.y, contactOffset.z, amplitude},
                    NS::Vector4{right.x, right.y, right.z, elapsedFrames},
                    NS::Vector4{up.x, up.y, up.z, framesPerMeter},
                    NS::Vector4{ringFrames, 0.0f, 0.0f, 0.0f}};
        }

        BodyTremor BodyTremor::FromDrawValues(const std::array<NS::Vector4, 4>& values) noexcept
        {
            return BodyTremor{.contactOffset = NS::Vector3{values[0].x, values[0].y, values[0].z},
                              .amplitude = values[0].w,
                              .right = NS::Vector3{values[1].x, values[1].y, values[1].z},
                              .elapsedFrames = values[1].w,
                              .up = NS::Vector3{values[2].x, values[2].y, values[2].z},
                              .framesPerMeter = values[2].w,
                              .ringFrames = values[3].x};
        }

        bool BodyTremor::IsFinite() const noexcept
        {
            return NS::IsFinite(contactOffset) && NS::IsFinite(right) && NS::IsFinite(up) && std::isfinite(amplitude) &&
                   std::isfinite(elapsedFrames) && std::isfinite(framesPerMeter) && std::isfinite(ringFrames);
        }

        // 裏まで届くのに長さを使い切ると震えが残らないので、届くのは長さの半分まで
        BodyTremorRun::BodyTremorRun(const HitBodyTremorInfo& info,
                                     const NS::Vector3& contactOffset,
                                     int length,
                                     float bodyLength) noexcept
            : m_info(info), m_contactOffset(contactOffset), m_reachFrames(std::min(info.reachFrames, length / 2)),
              m_length(length), m_bodyLength(bodyLength)
        {
        }

        BodyTremor BodyTremorRun::MakeBodyTremor(int elapsedFrames,
                                                 const NS::Vector3& root,
                                                 const NS::CameraPose& pose) const noexcept
        {
            BodyTremor tremor{};
            const int ringFrames = m_length - std::max(m_reachFrames, 0);
            if (elapsedFrames < 0 || elapsedFrames >= m_length || ringFrames <= 0 ||
                !std::isfinite(m_info.amplitudePixels))
            {
                return tremor;
            }
            NS::Vector3 forward = pose.target - pose.position;
            if (!NS::HasPositiveMagnitude(forward))
            {
                return tremor;
            }
            forward.Normalize();
            // 画面の右と上。真上か真下を見ている時は世界の X を右にする
            NS::Vector3 right = NS::Cross(NS::Vector3{0.0f, 1.0f, 0.0f}, forward);
            if (NS::HasPositiveMagnitude(right))
            {
                right.Normalize();
            }
            else
            {
                right = NS::Vector3{1.0f, 0.0f, 0.0f};
            }
            NS::Vector3 up = NS::Cross(forward, right);
            up.Normalize();

            tremor.contactOffset = m_contactOffset;
            // 割合は体に対する比を保つ。ピクセルから直すと遠ざかるほど体に対して大きくなる
            if (std::isfinite(m_info.radiusRatio) && m_info.radiusRatio > 0.0f)
            {
                tremor.amplitude = m_info.radiusRatio * std::max(m_bodyLength, 0.0f) * 0.5f;
            }
            else
            {
                tremor.amplitude =
                    std::max(NS::ScreenPixelsToMeters(m_info.amplitudePixels, pose, root, m_info.referenceHeight), 0.0f);
            }
            tremor.right = right;
            tremor.up = up;
            tremor.elapsedFrames = static_cast<float>(elapsedFrames);
            if (m_bodyLength > 0.0f && m_reachFrames > 0)
            {
                tremor.framesPerMeter = static_cast<float>(m_reachFrames) / m_bodyLength;
            }
            tremor.ringFrames = static_cast<float>(ringFrames);
            return tremor;
        }

        bool BodyShakeRun::Advance(const ModelMotionTarget& owner)
        {
            if (owner.model == nullptr)
            {
                return false;
            }
            ++m_frame;
            // 有限でないずれは描く形を消すので書かず、前のずれのまま描く
            (void)owner.model->SetDrawOffset(OffsetAt(m_frame));
            // 長さのフレームで 0 になる。長さの次のフレームで 0 を書いてから終わる
            return m_frame <= m_length;
        }

        void BodyShakeRun::Stop(const ModelMotionTarget& owner) noexcept
        {
            if (owner.model != nullptr)
            {
                (void)owner.model->SetDrawOffset(NS::Vector3{0.0f, 0.0f, 0.0f});
            }
        }

        const void* BodyShakeRun::StaticKind() noexcept
        {
            static const char kind = 0;
            return &kind;
        }

        bool BodyShapeRun::Advance(const ModelMotionTarget& owner)
        {
            if (owner.model == nullptr)
            {
                return false;
            }
            ++m_frame;
            if (m_frame >= m_length)
            {
                return false;
            }
            // 有限の正でない倍率は描く形を消すので書かず、前の倍率のまま描く
            (void)owner.model->SetDrawShapeScale(ScaleAt(m_frame));
            return true;
        }

        void BodyShapeRun::Stop(const ModelMotionTarget& owner) noexcept
        {
            if (owner.model != nullptr)
            {
                (void)owner.model->SetDrawShapeScale(NS::Vector3{1.0f, 1.0f, 1.0f});
            }
        }

        const void* BodyShapeRun::StaticKind() noexcept
        {
            static const char kind = 0;
            return &kind;
        }

        bool BodyTremorRun::Advance(const ModelMotionTarget& owner)
        {
            if (owner.model == nullptr)
            {
                return false;
            }
            ++m_elapsed;
            BodyTremor tremor{};
            // 振れ幅はカメラとの距離で決まる
            NS_ASSERT(Game, owner.actor->OwningScene() != nullptr, "BodyTremorRun::Advance: シーンに居ない");
            const std::optional<NS::CameraPose> pose = owner.actor->OwningScene()->GetCameraManager()->ViewPose();
            if (pose.has_value())
            {
                tremor = MakeBodyTremor(m_elapsed, owner.actor->TransformObj().Position(), *pose);
            }
            // 有限でない震えは描く形を消すので書かず、前の震えのまま描く
            if (tremor.IsFinite())
            {
                owner.model->SetDrawValues(tremor.DrawValues());
            }
            return m_elapsed < m_length;
        }

        void BodyTremorRun::Scale(float scale) noexcept
        {
            m_info.amplitudePixels *= scale;
            m_info.radiusRatio *= scale;
        }

        void BodyTremorRun::Stop(const ModelMotionTarget& owner) noexcept
        {
            if (owner.model != nullptr)
            {
                owner.model->SetDrawValues({});
            }
        }

        const void* BodyTremorRun::StaticKind() noexcept
        {
            static const char kind = 0;
            return &kind;
        }
    } // namespace Level
} // namespace GL
