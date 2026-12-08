#pragma once

#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Animation/Skeleton.h"
#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/D3D11/D3DSkeletalMesh.h"

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace NS
{
    //! 固定更新後にボーンの姿勢を計算するサブオブジェクト
    class Animation : public Object
    {
    public:
        Animation();
        ~Animation();

        void UseMesh(const Mesh* mesh);
        void SetSkeleton(const Anim::Skeleton* skeleton) noexcept;
        [[nodiscard]] const Anim::Skeleton* Skeleton() const noexcept { return m_skeleton; }

        void Play() noexcept;
        void Play(const Anim::AnimClip* clip, float blendSeconds = 0.0f);
        void Pause() noexcept;
        void Stop() noexcept;
        //! 非有限値は無視して直前の値を残す
        void SetSpeed(float speed) noexcept;
        [[nodiscard]] float Speed() const noexcept { return m_speed; }
        void SetActionSpeed(float multiplier) noexcept;
        void SetLooping(bool looping) noexcept;

        [[nodiscard]] const Anim::AnimClip* CurrentClip() const noexcept { return m_clip; }
        [[nodiscard]] float Time() const noexcept;
        [[nodiscard]] uint32 LoopCount() const noexcept { return m_loopCount; }
        [[nodiscard]] float Duration() const noexcept;
        [[nodiscard]] bool IsPlaying() const noexcept;
        //! 最後の Update で作った各骨のローカルの姿勢
        [[nodiscard]] std::span<const Anim::BonePose> LocalPose() const noexcept { return m_pose; }

        void BindToModel(Model* renderer);
        void Update(Model* renderer, float dt);

        NS_REFLECT_CLASS(Animation, Object)

    private:
        void EvaluatePose(float time);
        void ApplyPose(Model* renderer);
        void FindClipBones();

        const Mesh* m_mesh = nullptr;
        const Anim::Skeleton* m_skeleton = nullptr;
        const Anim::AnimClip* m_clip = nullptr;
        std::vector<int> m_clipBones;
        float m_time = 0.0f;
        uint32 m_loopCount = 0;
        NS_SHARED("再生速度", m_speed);
        float m_speed = 1.0f;
        float m_actionSpeed = 1.0f;
        bool m_playing = true;
        NS_SHARED("ループ再生", m_looping);
        bool m_looping = true;
        std::vector<Anim::BonePose> m_pose;      // 最後に作った姿勢
        std::vector<Anim::BonePose> m_blendFrom;
        float m_blendSeconds = 0.0f;
        float m_blendElapsed = 0.0f;
        std::vector<Anim::BonePose> m_poseScratch;
        std::vector<Matrix> m_paletteScratch;

        std::unique_ptr<D3DBuffer> m_bonePaletteCB;
        BonePaletteCB m_palette;
    };

}
