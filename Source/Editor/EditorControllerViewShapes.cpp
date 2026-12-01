#include "Editor/EditorController.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"

#include "Editor/GridMath.h"
#include "Game/Camera/FollowCameraActor.h"
#include "NSlib/App/Application.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/OBB.h"
#include "NSlib/Core/Sphere.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/SubObjs/BoxCollider.h"
#include "NSlib/CoreObject/SubObjs/CapsuleCollider.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/MeshCollider.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/SubObjs/VirtualCamera.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/Gfx/Render/DebugDraw.h"

#include <algorithm>
#include <cmath>
#include <vector>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            constexpr float k_CameraGizmoFar = 8.0f;

            const CharaCtrl* CharaCtrlOf(const SceneActor& object) noexcept
            {
                const CharaCtrl* found = nullptr;
                ForEachReflectedSubObj(&object, [&](const SubObjInfo&, const Object* subObj) {
                    if (found == nullptr)
                    {
                        found = Cast<CharaCtrl>(subObj);
                    }
                });
                return found;
            }

            void DrawCollisionWireframe(Gfx::DebugShapes& shapes, SceneActor& object, const Color& color) noexcept
            {
                if (BoxCollider* box = Cast<BoxCollider>(object.ColliderSubObj()))
                {
                    shapes.OBB(box->WorldOBB(object.Transform().WorldMatrix()), color);
                }
                else if (SphereCollider* sphere = Cast<SphereCollider>(object.ColliderSubObj()))
                {
                    shapes.Sphere(sphere->WorldSphere(object.Transform().WorldMatrix()), color);
                }
                else if (CapsuleCollider* capsule = Cast<CapsuleCollider>(object.ColliderSubObj()))
                {
                    Phys::Capsule worldCapsule = capsule->WorldCapsule(object.Transform().WorldMatrix());
                    worldCapsule.axis.Normalize();
                    shapes.Capsule(
                        worldCapsule.center, worldCapsule.axis * worldCapsule.halfHeight, worldCapsule.radius, color);
                }
                else if (const CharaCtrl* charaCtrl = CharaCtrlOf(object))
                {
                    // 移動が掃引するのと同じ、ルートを中心にした縦のカプセル
                    const Phys::Capsule bodyCapsule = charaCtrl->CapsuleAt(object.Transform().Position());
                    shapes.Capsule(
                        bodyCapsule.center, bodyCapsule.axis * bodyCapsule.halfHeight, bodyCapsule.radius, color);
                }
                else if (Cast<MeshCollider>(object.ColliderSubObj()) != nullptr)
                {
                    const Model* renderer = object.ModelSubObj();
                    if (renderer == nullptr || renderer->GetMesh()->LocalBounds() == nullptr)
                    {
                        return;
                    }
                    const AABB& local = *renderer->GetMesh()->LocalBounds();
                    const Matrix world = object.Transform().WorldMatrix();
                    const AffineDecomposition parts = DecomposeAffine(world);
                    const Vector3 center = Vector3::Transform(Vector3{local.Center}, world);
                    const Vector3 half{local.Extents.x * std::abs(parts.scale.x),
                                       local.Extents.y * std::abs(parts.scale.y),
                                       local.Extents.z * std::abs(parts.scale.z)};
                    shapes.OBB(MakeOBB(center, parts.rotation, half), color);
                }
            }

            // a→b を 0.5m を目安に等分し 1 区間おきに線を引いて点線にする
            void DrawDashedLine(Gfx::DebugShapes& shapes,
                                const Vector3& a,
                                const Vector3& b,
                                const Color& color) noexcept
            {
                const float length = (b - a).Length();
                const int rawSegments = static_cast<int>(length / 0.5f);
                const int segments = std::max(rawSegments, 2);
                for (int i = 0; i < segments; i += 2)
                {
                    const float t0 = static_cast<float>(i) / static_cast<float>(segments);
                    const float t1 = static_cast<float>(i + 1) / static_cast<float>(segments);
                    shapes.Line(Vector3::Lerp(a, b, t0), Vector3::Lerp(a, b, t1), color);
                }
            }

            void DrawCameraFrustum(Gfx::DebugShapes& shapes,
                                   const CameraPose& pose,
                                   float aspect,
                                   const Color& color) noexcept
            {
                Vector3 forward = pose.target - pose.position;
                if (forward.LengthSquared() < 1e-6f)
                {
                    return;
                }
                forward.Normalize();
                Vector3 right = pose.up.Cross(forward);
                if (right.LengthSquared() < 1e-6f)
                {
                    return;
                }
                right.Normalize();
                const Vector3 up = forward.Cross(right);

                const float halfHeight = std::tan(pose.fovY.value * 0.5f) * k_CameraGizmoFar;
                const float halfWidth = halfHeight * aspect;
                const Vector3 farCenter = pose.position + forward * k_CameraGizmoFar;
                const Vector3 topLeft = farCenter + up * halfHeight - right * halfWidth;
                const Vector3 topRight = farCenter + up * halfHeight + right * halfWidth;
                const Vector3 bottomLeft = farCenter - up * halfHeight - right * halfWidth;
                const Vector3 bottomRight = farCenter - up * halfHeight + right * halfWidth;

                DrawDashedLine(shapes, pose.position, topLeft, color);
                DrawDashedLine(shapes, pose.position, topRight, color);
                DrawDashedLine(shapes, pose.position, bottomLeft, color);
                DrawDashedLine(shapes, pose.position, bottomRight, color);
                DrawDashedLine(shapes, topLeft, topRight, color);
                DrawDashedLine(shapes, topRight, bottomRight, color);
                DrawDashedLine(shapes, bottomRight, bottomLeft, color);
                DrawDashedLine(shapes, bottomLeft, topLeft, color);
            }

            [[nodiscard]] float CameraMarkerHalf(const Vector3& center, const Matrix& vp) noexcept
            {
                const float baseHalf = 0.3f;
                return baseHalf * ScreenConstantScale(center, vp);
            }
        }

        void EditorController::DrawSceneViewShapes(Gfx::DebugShapes& shapes, const Matrix& viewProjection) noexcept
        {
            if (m_mode != Mode::Edit)
            {
                RenderCollisionWireframes(shapes, true);
                return;
            }

            Size2D viewport{};
            if (const Application* app = Application::Get())
            {
                viewport = app->Window().Size();
            }
            RenderCameraGizmos(shapes, viewProjection, viewport);
            RenderCollisionWireframes(shapes, false);
            RenderSelectionOutlines(shapes);
        }

        void EditorController::RenderCameraGizmos(Gfx::DebugShapes& shapes,
                                                       const Matrix& viewProjection,
                                                       Size2D viewport) noexcept
        {
            // edit 中、各カメラの視錐台を点線の四角錐で、視点位置を小箱で可視化する
            const ActorList& objects = m_scene.Actors();
            float aspect = 16.0f / 9.0f;
            if (viewport.height > 0)
            {
                aspect = static_cast<float>(viewport.width) / static_cast<float>(viewport.height);
            }
            for (SceneActor* object : objects)
            {
                GL::Level::FollowCameraActor* camera = Cast<GL::Level::FollowCameraActor>(object);
                if (camera == nullptr)
                {
                    continue;
                }
                VirtualCamera* vcam = &camera->Vcam();
                const bool selected = (object->Id() == m_selectedActorId);
                Color camColor{1.0f, 0.85f, 0.10f, 1.0f};
                if (selected)
                {
                    camColor = Color{1.0f, 0.55f, 0.10f, 1.0f};
                }

                const CameraPose pose = vcam->EvaluatePose(1.0f);
                DrawCameraFrustum(shapes, pose, aspect, camColor);
                const float markerHalf = CameraMarkerHalf(pose.position, viewProjection);
                shapes.AABB(AABB{pose.position, Vector3{markerHalf, markerHalf, markerHalf}}, camColor);
            }
        }

        void EditorController::RenderSelectionOutlines(Gfx::DebugShapes& shapes) noexcept
        {
            // ギズモが出るのは主対象だけなので、一緒に選んでいる分は枠で見せる
            if (m_selectionIds.size() < 2)
            {
                return;
            }

            const Color color{1.0f, 0.65f, 0.15f, 1.0f};
            for (const uint32 id : m_selectionIds)
            {
                if (id == m_selectedActorId)
                {
                    continue;
                }
                SceneActor* object = m_scene.Actors().FindByActorId(id);
                if (object == nullptr)
                {
                    continue;
                }

                const Matrix world = object->Transform().WorldMatrix();
                const AffineDecomposition parts = DecomposeAffine(world);
                // 1m 立方の cube mesh の半サイズ 0.5 に拡縮を掛ける
                const Vector3 half{
                    std::abs(parts.scale.x) * 0.5f, std::abs(parts.scale.y) * 0.5f, std::abs(parts.scale.z) * 0.5f};
                shapes.OBB(MakeOBB(world.Translation(), parts.rotation, half), color);
            }
        }

        void EditorController::RenderCollisionWireframes(Gfx::DebugShapes& shapes, bool all) noexcept
        {
            const Color color{0.35f, 1.0f, 0.45f, 1.0f};

            if (all)
            {
                for (SceneActor* objPtr : m_scene.Actors())
                {
                    DrawCollisionWireframe(shapes, *objPtr, color);
                }
                return;
            }

            for (const uint32 id : m_selectionIds)
            {
                if (SceneActor* objPtr = m_scene.Actors().FindByActorId(id))
                {
                    DrawCollisionWireframe(shapes, *objPtr, color);
                }
            }
        }
    }
}
