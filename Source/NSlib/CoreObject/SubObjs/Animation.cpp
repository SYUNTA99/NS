#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Types.h"

#include "NSlib/Core/Animation/Retarget.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Gfx/D3DBuffer.h"

#include <algorithm>
#include <cmath>

namespace NS
{
    Animation::Animation() = default;

    Animation::~Animation() = default;

    void Animation::UseMesh(const Mesh* mesh)
    {
        m_mesh = mesh;
        const Anim::Skeleton* skeleton = nullptr;
        if (mesh != nullptr)
        {
            skeleton = mesh->Skeleton();
        }
        SetSkeleton(skeleton);
        FindClipBones();
    }

    void Animation::SetSkeleton(const Anim::Skeleton* skeleton) noexcept
    {
        m_skeleton = skeleton;
        // 作った姿勢と保存した姿勢は前の骨格の骨の並びなので、新しい骨格と混ぜない
        m_pose.clear();
        m_blendFrom.clear();
    }

    void Animation::Play() noexcept { m_playing = true; }

    void Animation::Play(const Anim::AnimClip* clip, float blendSeconds)
    {
        if (clip == m_clip)
        {
            return;
        }
        // 補間の途中なら m_pose は混ぜた後の姿勢なので、保存し直すだけで姿勢が飛ばない
        const bool canBlend = m_clip != nullptr && m_clip->IsValid() && m_skeleton != nullptr &&
                              m_pose.size() == m_skeleton->BoneCount() && std::isfinite(blendSeconds) &&
                              blendSeconds > 0.0f;
        if (canBlend)
        {
            m_blendFrom = m_pose;
            m_blendSeconds = blendSeconds;
            m_blendElapsed = 0.0f;
        }
        else
        {
            m_blendFrom.clear();
        }
        m_clip = clip;
        m_time = 0.0f;
        m_loopCount = 0;
        m_playing = true;
        FindClipBones();
    }

    void Animation::Pause() noexcept { m_playing = false; }

    void Animation::Stop() noexcept
    {
        m_playing = false;
        m_time = 0.0f;
        // 補間が進まなくなるので、混ぜた姿勢のまま止めずに最初の姿勢を出す
        m_blendFrom.clear();
    }

    void Animation::SetSpeed(float speed) noexcept
    {
        // 非有限値で再生時刻が壊れると速度を戻しても復帰できないため、設定を拒否する
        if (!std::isfinite(speed))
        {
            return;
        }
        if (speed > 0.0f)
        {
            m_speed = speed;
        }
        else
        {
            m_speed = 0.0f;
        }
    }

    void Animation::SetActionSpeed(float multiplier) noexcept
    {
        m_actionSpeed = std::isfinite(multiplier) ? std::max(multiplier, 0.0f) : 1.0f;
    }

    void Animation::SetLooping(bool looping) noexcept { m_looping = looping; }

    float Animation::Time() const noexcept { return m_time; }

    float Animation::Duration() const noexcept
    {
        if (m_clip != nullptr)
        {
            return m_clip->duration;
        }
        return 0.0f;
    }

    bool Animation::IsPlaying() const noexcept { return m_playing; }

    void Animation::FindClipBones()
    {
        m_clipBones.clear();
        if (m_clip != nullptr && m_skeleton != nullptr)
        {
            m_clipBones = Anim::FindTrackBones(*m_clip, *m_skeleton);
        }
    }

    void Animation::BindToModel(Model* renderer)
    {
        NS_ASSERT(Scene, renderer != nullptr, "Animation::BindToModel: パレットを差す Model が空");
        Gfx::D3DBufferDesc cbDesc = Gfx::MakeConstantBufferDesc(sizeof(Gfx::BonePaletteCB));
        m_bonePaletteCB = Gfx::D3DBuffer::Create(cbDesc);
        for (std::size_t i = 0; i < k_MaxBones; ++i)
        {
            m_palette.bones[i] = Matrix::Identity.ToFloat4x4();
        }

        if (m_bonePaletteCB->IsValid())
        {
            renderer->SetPerObjectVsConstant(
                m_bonePaletteCB.get(), &m_palette, sizeof(Gfx::BonePaletteCB), Gfx::k_BonePaletteSlot);
        }
        EvaluatePose(m_time);
        ApplyPose(renderer);
    }

    void Animation::Update(Model* renderer, float dt)
    {
        NS_ASSERT(Scene, renderer != nullptr, "Animation::Update: 姿勢を書く Model が空");
        const float duration = Duration();
        if (m_playing && duration > 0.0f)
        {
            m_time += dt * m_speed * m_actionSpeed;
            if (m_looping)
            {
                // 再生速度は負にならないので、時刻は負にならない
                m_loopCount += static_cast<uint32>(m_time / duration);
                m_time = std::fmod(m_time, duration);
                if (m_time < 0.0f)
                {
                    m_time += duration;
                }
            }
            else if (m_time >= duration)
            {
                m_time = duration;
                m_playing = false;
            }
        }
        // 補間は一時停止で止まるが、再生速度は掛けない
        const bool clipEnded = !m_looping && duration > 0.0f && m_time >= duration;
        if (!m_blendFrom.empty() && (m_playing || clipEnded))
        {
            m_blendElapsed += dt;
            if (m_blendElapsed >= m_blendSeconds)
            {
                m_blendFrom.clear();
            }
        }
        EvaluatePose(m_time);
        ApplyPose(renderer);
    }

    void Animation::EvaluatePose(float time)
    {
        if (m_skeleton == nullptr)
        {
            m_pose.clear();
            return;
        }
        if (m_clip != nullptr && m_clip->IsValid())
        {
            Anim::SampleClipPose(*m_clip, m_clipBones, *m_skeleton, time, m_poseScratch);
        }
        else
        {
            const std::vector<Anim::Bone>& bones = m_skeleton->Bones();
            m_poseScratch.resize(bones.size());
            for (std::size_t i = 0; i < bones.size(); ++i)
            {
                m_poseScratch[i] = bones[i].bindLocal;
            }
        }

        if (m_blendFrom.empty())
        {
            m_pose.swap(m_poseScratch);
            return;
        }
        Anim::BlendPose(m_blendFrom, m_poseScratch, m_blendElapsed / m_blendSeconds, m_pose);
    }

    void Animation::ApplyPose(Model* renderer)
    {
        // 描く形の無いメッシュは、描かないので姿勢も適用しない
        if (m_mesh == nullptr || m_mesh->LocalBounds() == nullptr)
        {
            return;
        }
        if (m_skeleton == nullptr)
        {
            return;
        }
        m_skeleton->ComputePalette(m_pose, m_paletteScratch);

        const std::size_t count = std::min(m_paletteScratch.size(), k_MaxBones);
        for (std::size_t i = 0; i < count; ++i)
        {
            m_palette.bones[i] = m_paletteScratch[i].ToFloat4x4();
        }
        std::fill(m_palette.bones + count, m_palette.bones + k_MaxBones, Matrix::Identity.ToFloat4x4());

        // 現在ポーズの締まった境界を描画側へ差し、カリングをポーズ追従させる
        const auto& boneSpheres = m_mesh->BoneSpheres();
        const AABB& fallback = *m_mesh->LocalBounds();
        if (boneSpheres.empty())
        {
            renderer->SetLocalBoundsOverride(fallback);
            return;
        }
        const std::size_t boundsCount = std::min(boneSpheres.size(), k_MaxBones);
        m_paletteScratch.resize(boundsCount, Matrix::Identity);
        renderer->SetLocalBoundsOverride(MergeSkinnedBounds(boneSpheres, m_paletteScratch.data(), boundsCount, fallback));
    }
}
