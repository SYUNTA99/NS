#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "TestSpawn.h"

class TestViewCamera final : public NS::VirtualCamera
{
public:
    void SetPose(const NS::Vector3& position, const NS::Vector3& target) noexcept
    {
        m_position = position;
        m_target = target;
    }

    [[nodiscard]] NS::CameraPose EvaluatePose(float alpha) const noexcept override
    {
        (void)alpha;
        return MakePose(m_position, m_target, NS::Vector3{0.0f, 1.0f, 0.0f});
    }

    NS_REFLECT_NONE(TestViewCamera, NS::VirtualCamera)

private:
    NS::Vector3 m_position{0.0f, 0.0f, -5.0f};
    NS::Vector3 m_target{0.0f, 0.0f, 0.0f};
};

class TestViewCameraHostActor final : public NS::SceneActor
{
public:
    NS_REFLECT_BEGIN(TestViewCameraHostActor, NS::SceneActor)
    NS_SUBOBJ(m_vcam, "Vcam")
    NS_REFLECT_END()

    [[nodiscard]] TestViewCamera& Vcam() noexcept { return *m_vcam; }
    void OnEndPlay() override
    {
        NS::SceneActor::OnEndPlay();
        OwningScene()->GetCameraManager()->RemoveVirtualCamera(m_vcam.get());
    }

protected:
    void OnInit() override
    {
        CreateSubObj(m_vcam);
        if (NS::Scene* scene = OwningScene())
        {
            scene->GetCameraManager()->AddVirtualCamera(m_vcam.get());
        }
    }

private:
    std::unique_ptr<TestViewCamera> m_vcam;
};

//! position から target を見るテスト用の仮想カメラをシーンへ湧かす
inline TestViewCamera* PlaceViewCamera(NS::Scene& scene, const NS::Vector3& position, const NS::Vector3& target)
{
    TestViewCameraHostActor* host = SpawnFromActorFile<TestViewCameraHostActor>(scene, "TestViewCameraHostActor");
    if (host == nullptr)
    {
        return nullptr;
    }
    host->Vcam().SetPose(position, target);
    return &host->Vcam();
}
