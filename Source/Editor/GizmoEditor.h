#pragma once

#include "Editor/GridMath.h"
#include "NSlib/Core/AABB.h"
#include "NSlib/Core/Math.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/Keyboard.h"

#include <span>

namespace NS
{
    namespace OS
    {
        class Input;
        class InputPresses;
    }
}
namespace NS
{
    class Transform;
    class ActorList;
    namespace Phys
    {
        struct MeshShape;
    }
}

namespace NS
{
    namespace Ed
    {
        enum class GizmoTool : uint8
        {
            Select,
            Move,
            Rotate,
            Scale
        };

        enum class GizmoSpace : uint8
        {
            Local,
            World
        };

        enum class GizmoAxis : uint8
        {
            None,
            X,
            Y,
            Z,
            Uniform
        };

        struct TransformState
        {
            Vector3 position{0.0f, 0.0f, 0.0f};
            Quaternion rotation{};
            Vector3 scale{1.0f, 1.0f, 1.0f};
        };

        //! オブジェクトの選択と、変形ギズモのドラッグによる Transform 書き換え
        class GizmoEditor : public NonCopyable
        {
        public:
            void SetInput(OS::Input* input) noexcept { m_input = input; }

            void SetActive(bool active) noexcept
            {
                m_active = active;
                if (!active)
                {
                    m_dragging = false;
                    m_dragAxis = GizmoAxis::None;
                }
            }
            [[nodiscard]] bool IsActive() const noexcept { return m_active; }

            void ToggleSpace() noexcept
            {
                if (m_space == GizmoSpace::Local)
                {
                    m_space = GizmoSpace::World;
                }
                else
                {
                    m_space = GizmoSpace::Local;
                }
            }

            void Tick(const Matrix& viewProjection,
                      const ViewRect& view,
                      bool viewHovered,
                      bool editShortcutsBlocked,
                      const OS::InputPresses& presses,
                      const ActorList& actors) noexcept;

            void Render(const Matrix& viewProjection, const ViewRect& view) noexcept;

            [[nodiscard]] GizmoTool Tool() const noexcept { return m_tool; }
            [[nodiscard]] Transform* Selected() const noexcept { return m_selected; }

            void ClearSelection() noexcept { SetSelected(nullptr); }

            void SetSelected(Transform* target) noexcept
            {
                m_selected = target;
                m_dragging = false;
                m_dragAxis = GizmoAxis::None;
            }

            [[nodiscard]] bool IsDragging() const noexcept { return m_dragging; }

            //! 候補の箱で絞り、三角形が渡された物は実際の面に当たる距離で選ぶ
            [[nodiscard]] static int PickNearestOBB(const Ray& ray,
                                                    std::span<const Matrix> worldMatrices,
                                                    std::span<const AABB> localBounds,
                                                    std::span<const uint8> pickMask = {},
                                                    std::span<const Phys::MeshShape* const> localMeshes = {}) noexcept;

            //! 指定されたギズモ軸に沿った移動後の新しいワールド座標を計算する
            [[nodiscard]] static Vector3 ComputeAxisMove(const Vector3& startPos,
                                                             GizmoAxis axis,
                                                             const Quaternion& rotation,
                                                             const Ray& rayStart,
                                                             const Ray& rayNow,
                                                             bool snap) noexcept;

            //! 画面のドラッグ量を、指定軸まわりの回転角へ変換する
            [[nodiscard]] static float WorldDragToAngle(const Vector3& origin,
                                                        GizmoAxis axis,
                                                        const Quaternion& rotation,
                                                        const Matrix& viewProjection,
                                                        Size2D viewport,
                                                        Vector2 screenStart,
                                                        Vector2 screenEnd) noexcept;

            [[nodiscard]] static Quaternion ComputeAxisRotate(const Quaternion& startRot,
                                                                  GizmoAxis axis,
                                                                  float angleRad,
                                                                  bool snap,
                                                                  GizmoSpace space = GizmoSpace::Local) noexcept;

            [[nodiscard]] static float ScreenDragToScaleAmount(Vector2 axisDir2d, Vector2 dragPixels) noexcept;

            //! 指定された軸とスケール変化量に基づく、新しいスケールベクトルを計算する
            [[nodiscard]] static Vector3 ComputeScale(const Vector3& startScale,
                                                          GizmoAxis axis,
                                                          float amount,
                                                          bool snap) noexcept;

            [[nodiscard]] static GizmoTool ToolForKey(GizmoTool current, OS::Key key) noexcept;

            //! マウス座標から、クリックされたギズモのハンドルを判定して返す
            [[nodiscard]] static GizmoAxis ToolHandlePick(const Vector3& gizmoOrigin,
                                                          const Quaternion& rotation,
                                                          GizmoTool tool,
                                                          Vector2 mouse2d,
                                                          const Matrix& viewProjection,
                                                          Size2D viewport) noexcept;

        private:
            OS::Input* m_input = nullptr;

            bool m_active = false;
            GizmoTool m_tool = GizmoTool::Move;
            GizmoSpace m_space = GizmoSpace::Local;
            Transform* m_selected = nullptr;

            bool m_dragging = false;
            GizmoAxis m_dragAxis = GizmoAxis::None;
            Vector2 m_dragStartScreen{};
            TransformState m_dragBefore{};
        };
    }
}
