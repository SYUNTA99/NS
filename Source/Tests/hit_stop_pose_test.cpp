#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/Core/Geometry/GltfParser.h"
#include "NSlib/Core/Windows/FileSystem.h"
#include "NSlib/CoreObject/Asset/AnimClip.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"

#include <gtest/gtest.h>

#include <cstddef>
#include <memory>
#include <span>
#include <vector>

// ヒットストップの間の姿を見る。止めた歩は状態機械と体と一緒に、アニメーションの時刻も切り替えの補間も止まる

namespace
{
    // 模型とアニメーションだけを持ち、状態機械も体も持たないアクター
    class HitStopPoseActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(HitStopPoseActor, NS::EntityActor)

    protected:
        void OnInit() override
        {
            CreateSubObj(m_model);
            CreateSubObj(m_animation);
        }
    };

    // ゲームと同じく、固定フレームの Update の後に PrepareRender を呼ぶ
    void Step(HitStopPoseActor& actor)
    {
        actor.Update();
        actor.PrepareRender();
    }

    std::vector<NS::Anim::BonePose> CopyPose(const NS::Animation& animation)
    {
        const std::span<const NS::Anim::BonePose> pose = animation.LocalPose();
        return {pose.begin(), pose.end()};
    }
} // namespace

NS_CLASS(HitStopPoseActor)

// 切り替えの補間の途中で 1 歩止めると、その歩の時刻と姿は前の歩のまま。止めが明けた歩から進む
TEST(HitStopPose, HitStopHoldsTheClipTimeAndTheBlendUntilItEnds)
{
    NS::AssetManager assets{NS::OS::FileSystem::ContentRoot()};
    const NS::AnimClip* run = assets.LoadAnimClip("Assets/Models/Xbot.glb#run");
    const NS::AnimClip* sad = assets.LoadAnimClip("Assets/Models/Xbot.glb#sad_pose");
    ASSERT_NE(run, nullptr);
    ASSERT_NE(sad, nullptr);
    // GPU の無いテストではメッシュを読まず骨格が無いので、姿を作る骨格を渡す。アクターより先に作り、後で消す
    const NS::AnimSource source = NS::LoadGltfAnimationSource(NS::OS::FileSystem::Combine(
        NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Models"), "Xbot.glb"));
    ASSERT_TRUE(source.IsValid());

    const std::unique_ptr<HitStopPoseActor> actor = NS::CreateActor<HitStopPoseActor>();
    ASSERT_NE(actor, nullptr);
    NS::Animation* animation = actor->AnimationSubObj();
    ASSERT_NE(animation, nullptr);
    animation->SetSkeleton(&source.skeleton);
    animation->Play(run->Clip());
    Step(*actor);
    Step(*actor);
    ASSERT_EQ(animation->LocalPose().size(), source.skeleton.BoneCount());

    animation->Play(sad->Clip(), 0.12f);
    Step(*actor);
    const float heldTime = animation->Time();
    const std::vector<NS::Anim::BonePose> heldPose = CopyPose(*animation);

    // 止めの残りはこの歩の Update の終わりで 0 になるが、体を止めた歩なので姿も止める
    actor->RequestHitStop(1);
    Step(*actor);
    EXPECT_FLOAT_EQ(animation->Time(), heldTime);
    const std::vector<NS::Anim::BonePose> stoppedPose = CopyPose(*animation);
    ASSERT_EQ(stoppedPose.size(), heldPose.size());
    for (std::size_t bone = 0; bone < heldPose.size(); ++bone)
    {
        SCOPED_TRACE(bone);
        EXPECT_FLOAT_EQ(stoppedPose[bone].rotation.x, heldPose[bone].rotation.x);
        EXPECT_FLOAT_EQ(stoppedPose[bone].rotation.y, heldPose[bone].rotation.y);
        EXPECT_FLOAT_EQ(stoppedPose[bone].rotation.z, heldPose[bone].rotation.z);
        EXPECT_FLOAT_EQ(stoppedPose[bone].rotation.w, heldPose[bone].rotation.w);
    }

    Step(*actor);
    EXPECT_GT(animation->Time(), heldTime);
}
