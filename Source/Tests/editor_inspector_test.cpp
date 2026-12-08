#include "Editor/InspectorPanel.h"
#include "Editor/InspectorReflection.h"
#include "Editor/EditorController.h"
#include "Editor/PanelIds.h"
#include "Editor/PlacementCatalog.h"
#include "Game/Camera/ThirdPersonFollow.h"
#include "NSlib/App/Application.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/Gfx/Render/RenderContext.h"
#include "NSlib/CoreObject/SubObjs/SphereCollider.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Object.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/CoreObject/Reflection/ActorBuilder.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/SceneActor.h"
#include "NSlib/Phys/PhysicsSystem.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "Tests/TestCheckLayer.h"
#include "TestActorFile.h"
#include "Tests/TestHeadlessImGui.h"
#include "Tests/TestHiddenApp.h"

#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>

#include <cmath>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

using NS::Ed::EditorCtrl;

// コンボで参照先を選ぶと、値が変わる前に編集の始まりを、変わった後に確定を返す
TEST(EditorInspector, ComboSelectionStartsBeforeTheChangeAndCommitsAfter)
{
    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{800.0f, 600.0f}, HeadlessImGuiInput::Instant);
    ImGuiIO& io = ImGui::GetIO();

    ThirdPersonFollow follow;
    const std::vector<NS::Ed::ActorRefOption> options{{7u, "相手"}};
    ImVec2 tableMin{};
    float tableWidth = 0.0f;
    const auto frame = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
        ImGui::SetNextWindowSize(ImVec2{600.0f, 400.0f});
        ImGui::Begin("参照の欄");
        tableMin = ImGui::GetCursorScreenPos();
        tableWidth = ImGui::GetContentRegionAvail().x;
        const NS::Ed::SubObjEditResult result = NS::Ed::DrawReflectedSubObj(&follow, options);
        ImGui::End();
        ImGui::EndFrame();
        return result;
    };
    const auto click = [&](ImVec2 at) {
        io.AddMousePosEvent(at.x, at.y);
        io.AddMouseButtonEvent(0, true);
        std::vector<NS::Ed::SubObjEditResult> results{frame()};
        io.AddMouseButtonEvent(0, false);
        results.push_back(frame());
        return results;
    };

    // 追従対象は 1 つ目のフィールドなので、コンボは表の 1 行目の値の列にある
    for (int i = 0; i < 3; ++i)
    {
        (void)frame();
    }
    const float rowHeight = ImGui::GetFrameHeight() + ImGui::GetStyle().CellPadding.y * 2.0f;
    (void)click(ImVec2{tableMin.x + tableWidth * 0.6f, tableMin.y + rowHeight * 0.5f});
    ASSERT_EQ(GImGui->OpenPopupStack.Size, 1);
    (void)frame();

    const ImGuiWindow* popup = GImGui->OpenPopupStack[0].Window;
    ASSERT_NE(popup, nullptr);
    const float line = ImGui::GetTextLineHeight();
    const ImVec2 option{popup->Pos.x + popup->Size.x * 0.5f,
                        popup->Pos.y + popup->WindowPadding.y + line + ImGui::GetStyle().ItemSpacing.y + line * 0.5f};
    const std::vector<NS::Ed::SubObjEditResult> results = click(option);
    ASSERT_EQ(follow.TargetRef().id, 7u);

    int activatedAt = -1;
    int changedAt = -1;
    int committedAt = -1;
    for (int i = 0; i < static_cast<int>(results.size()); ++i)
    {
        if (results[i].activated && activatedAt < 0)
        {
            activatedAt = i;
        }
        if (results[i].changed && changedAt < 0)
        {
            changedAt = i;
        }
        if (results[i].committed)
        {
            committedAt = i;
        }
    }
    EXPECT_GE(activatedAt, 0);
    EXPECT_LT(activatedAt, changedAt);
    EXPECT_GE(committedAt, changedAt);
    ImGui::DestroyContext(gui);
}

namespace
{
    class LabeledFieldObject final : public NS::Object
    {
    public:
        float speed = 2.0f;

        NS_REFLECT_BEGIN(LabeledFieldObject, NS::Object)
        NS_FIELD(speed, "speed", "走る速さ")
        NS_REFLECT_END()
    };
}

// 見せる名前を足したフィールドは、データの名前で保存されて読み戻され、インスペクタの見出しは見せる名前になる
TEST(EditorInspector, LabeledFieldSavesByNameAndShowsTheLabel)
{
    LabeledFieldObject object;
    const NS::ReflectionInfo& info = *object.GetReflection();
    EXPECT_EQ(NS::SerializeReflectedFields(&object, info), (nlohmann::json{{"speed", 2.0f}}));
    EXPECT_EQ(NS::ApplyReflectedFields(&object, info, nlohmann::json{{"speed", 5.0f}}), 0u);
    EXPECT_FLOAT_EQ(object.speed, 5.0f);

    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{800.0f, 600.0f});

    // 表の列の幅は数回描くと定まるので、最後のフレームの文字だけを記録する
    std::string drawnText;
    for (int frame = 0; frame < 3; ++frame)
    {
        ImGui::NewFrame();
        ImGui::Begin("見せる名前の欄");
        const bool capture = frame == 2;
        if (capture)
        {
            ImGui::LogToBuffer();
        }
        (void)NS::Ed::DrawReflectedSubObj(&object);
        if (capture)
        {
            drawnText = GImGui->LogBuffer.c_str();
            ImGui::LogFinish();
        }
        ImGui::End();
        ImGui::EndFrame();
    }
    ImGui::DestroyContext(gui);

    EXPECT_NE(drawnText.find("走る速さ"), std::string::npos) << drawnText;
    EXPECT_EQ(drawnText.find("speed"), std::string::npos) << drawnText;
}

namespace
{
    class VectorFieldObject final : public NS::Object
    {
    public:
        NS::Vector3 direction{1.0f, 2.0f, 3.0f};

        NS_REFLECT_BEGIN(VectorFieldObject, NS::Object)
        NS_FIELD(direction, "direction")
        NS_REFLECT_END()
    };
}

TEST(EditorInspector, VectorAxesStayReadableWhenThePanelNarrows)
{
    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{1000.0f, 800.0f});
    VectorFieldObject object;
    const nlohmann::json before = NS::SerializeSubObjFields(&object);
    const float widths[] = {760.0f, 360.0f, 170.0f};
    float heights[3]{};
    for (int size = 0; size < 3; ++size)
    {
        SCOPED_TRACE(widths[size]);
        for (int frame = 0; frame < 3; ++frame)
        {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
            ImGui::SetNextWindowSize(ImVec2{widths[size], 400.0f});
            ImGui::Begin("Vector fields", nullptr, ImGuiWindowFlags_NoSavedSettings);
            const float top = ImGui::GetCursorScreenPos().y;
            ImGui::LogToBuffer();
            const NS::Ed::SubObjEditResult edit = NS::Ed::DrawReflectedSubObj(&object);
            const std::string text = GImGui->LogBuffer.c_str();
            ImGui::LogFinish();
            EXPECT_FALSE(edit.changed);
            heights[size] = ImGui::GetCursorScreenPos().y - top;
            if (frame == 2)
            {
                EXPECT_NE(text.find("X"), std::string::npos) << text;
                EXPECT_NE(text.find("Y"), std::string::npos) << text;
                EXPECT_NE(text.find("Z"), std::string::npos) << text;
                const ImGuiTable* table = ImGui::TableFindByID(ImGui::GetID("##fields"));
                ASSERT_NE(table, nullptr);
                int expectedColumns = 1;
                if (size == 0)
                {
                    expectedColumns = 2;
                }
                EXPECT_EQ(table->ColumnsCount, expectedColumns);
                EXPECT_LE(ImGui::GetCurrentWindow()->DC.CursorMaxPos.x,
                          ImGui::GetCurrentWindow()->WorkRect.Max.x + 1.0f);
            }
            ImGui::End();
            ImGui::EndFrame();
        }
    }
    EXPECT_GT(heights[1], heights[0]);
    EXPECT_GT(heights[2], heights[1]);
    EXPECT_EQ(NS::SerializeSubObjFields(&object), before);
    ImGui::DestroyContext(gui);
}

namespace
{
    class TwoAxisFieldObject final : public NS::Object
    {
    public:
        NS::Vector2 offset{0.25f, 0.75f};

        NS_REFLECT_BEGIN(TwoAxisFieldObject, NS::Object)
        NS_FIELD(offset, "offset")
        NS_REFLECT_END()
    };
}

TEST(EditorInspector, Vector2SavesBothComponentsAndRejectsBrokenValues)
{
    TwoAxisFieldObject object;
    const TwoAxisFieldObject defaults;
    const NS::FieldDesc* field = NS::FindField(object.GetReflection(), "offset");
    ASSERT_NE(field, nullptr);
    const nlohmann::json saved = NS::SerializeSubObjFields(&object);
    EXPECT_EQ(saved, (nlohmann::json{{"offset", {0.25f, 0.75f}}}));
    object.offset = NS::Vector2{4.0f, 5.0f};
    EXPECT_EQ(NS::ApplyJsonFields(&object, saved), 0u);
    EXPECT_EQ(object.offset, defaults.offset);
    const nlohmann::json broken[] = {
        nullptr, 3, {1.0f}, {1.0f, 2.0f, 3.0f}, {1.0f, "bad"}, {1.0f, std::numeric_limits<double>::max()}};
    for (const nlohmann::json& value : broken)
    {
        (void)NS::ApplyJsonFields(&object, nlohmann::json{{"offset", value}});
        EXPECT_EQ(object.offset, defaults.offset);
    }
}

TEST(EditorInspector, FarPlaneFieldRejectsValuesThatBreakTheProjection)
{
    ThirdPersonFollow follow;
    const float kept = follow.FarPlane();
    const float broken[] = {0.0f,
                            -1.0f,
                            follow.NearPlane(),
                            std::numeric_limits<float>::infinity(),
                            std::numeric_limits<float>::quiet_NaN()};
    for (const float value : broken)
    {
        (void)NS::ApplyJsonFields(&follow, nlohmann::json{{"ファークリップ", value}});
        EXPECT_EQ(follow.FarPlane(), kept);
    }
    (void)NS::ApplyJsonFields(&follow, nlohmann::json{{"ファークリップ", 250.0f}});
    EXPECT_EQ(follow.FarPlane(), 250.0f);
}

TEST(EditorInspector, Vector2ValueAxesEditIndependentlyAcrossPanelResizes)
{
    ImGuiContext* gui = CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}, HeadlessImGuiInput::Instant);
    ImGuiIO& io = ImGui::GetIO();
    TwoAxisFieldObject object;
    float panelWidth = 760.0f;
    const auto frame = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
        ImGui::SetNextWindowSize(ImVec2{panelWidth, 400.0f});
        ImGui::Begin("Vector2 values", nullptr, ImGuiWindowFlags_NoSavedSettings);
        const NS::Ed::ValueEditResult result = NS::Ed::DrawReflectedValue(&object, *object.GetReflection());
        ImGui::End();
        ImGui::EndFrame();
        return result;
    };
    (void)frame();
    (void)frame();
    const char* axes[] = {"X", "Y"};
    const char* values[] = {"12.5", "-3.25"};
    for (int axis = 0; axis < 2; ++axis)
    {
        ImGuiWindow* window = ImGui::FindWindowByName("Vector2 values");
        ImGuiID inputId = ImHashStr("##value-fields", 0, window->ID);
        const int fieldIndex = 0;
        inputId = ImHashData(&fieldIndex, sizeof(fieldIndex), inputId);
        inputId = ImHashStr(axes[axis], 0, inputId);
        inputId = ImHashStr("##value", 0, inputId);
        ImGui::ActivateItemByID(inputId);
        GImGui->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
        EXPECT_TRUE(frame().activated);
        EXPECT_EQ(GImGui->ActiveId, inputId);
        panelWidth = 170.0f;
        EXPECT_FALSE(frame().committed);
        io.AddInputCharactersUTF8(values[axis]);
        const NS::Ed::ValueEditResult edit = frame();
        EXPECT_TRUE(edit.changed);
        ASSERT_NE(edit.changedField, nullptr);
        EXPECT_STREQ(edit.changedField->name, "offset");
        if (axis == 0)
        {
            EXPECT_FLOAT_EQ(object.offset.y, 0.75f);
        }
        else
        {
            EXPECT_FLOAT_EQ(object.offset.x, 12.5f);
        }
        io.AddKeyEvent(ImGuiKey_Enter, true);
        EXPECT_TRUE(frame().committed);
        io.AddKeyEvent(ImGuiKey_Enter, false);
        panelWidth = 760.0f;
        (void)frame();
    }
    EXPECT_EQ(object.offset, (NS::Vector2{12.5f, -3.25f}));
    ImGui::DestroyContext(gui);
}

namespace
{
    // インスペクタを、フィールドの行も上書きの選びも全部入る大きさで描く
    class InspectorFrames
    {
    public:
        explicit InspectorFrames(EditorCtrl& editor) : m_editor(editor)
        {
            m_gui = CreateHeadlessImGui(ImVec2{800.0f, 2000.0f}, HeadlessImGuiInput::Instant);
        }
        ~InspectorFrames() { ImGui::DestroyContext(m_gui); }
        InspectorFrames(const InspectorFrames&) = delete;
        InspectorFrames& operator=(const InspectorFrames&) = delete;

        void Frame()
        {
            ImGui::NewFrame();
            ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
            ImGui::SetNextWindowSize(ImVec2{600.0f, 1900.0f});
            m_inspector.Render(m_editor);
            ImGui::EndFrame();
        }

    private:
        EditorCtrl& m_editor;
        NS::Ed::InspectorPanel m_inspector;
        ImGuiContext* m_gui = nullptr;
    };

    nlohmann::json ShippedActorFile(const std::string& name)
    {
        using NS::OS::FileSystem;
        const std::optional<std::string> text = FileSystem::ReadAllText(
            FileSystem::Combine(FileSystem::Combine(FileSystem::ContentRoot(), "Assets/Actors"), name + ".actor"));
        EXPECT_TRUE(text.has_value());
        if (!text.has_value())
        {
            return nlohmann::json::object();
        }
        return nlohmann::json::parse(*text);
    }

    // directory に書かれた name.actor の束
    class InspectorFrame
    {
    public:
        explicit InspectorFrame(EditorCtrl& editor) : m_editor(editor)
        {
            m_gui = CreateHeadlessImGui(ImVec2{800.0f, 6000.0f}, HeadlessImGuiInput::Instant);
        }

        ~InspectorFrame() { ImGui::DestroyContext(m_gui); }

        InspectorFrame(const InspectorFrame&) = delete;
        InspectorFrame& operator=(const InspectorFrame&) = delete;

        std::string Draw()
        {
            ImGui::NewFrame();
            ImGui::LogToBuffer();
            ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
            ImGui::SetNextWindowSize(ImVec2{600.0f, 5900.0f});
            m_inspector.Render(m_editor);
            // 字の途中に 0 が入っても、そこで切らずに全部を読む
            std::string text{GImGui->LogBuffer.begin(), static_cast<std::size_t>(GImGui->LogBuffer.size())};
            ImGui::LogFinish();
            ImGui::EndFrame();
            return text;
        }

        ImGuiID FieldId(const std::function<ImGuiID(ImGuiID)>& path) const
        {
            ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::PANEL_INSPECTOR);
            EXPECT_NE(window, nullptr);
            if (window == nullptr)
            {
                return 0;
            }
            return path(ImHashStr("##hitReactions", 0, window->ID));
        }

        bool Type(ImGuiID id, const char* text)
        {
            ImGuiIO& io = ImGui::GetIO();
            ImGui::ActivateItemByID(id);
            GImGui->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
            (void)Draw();
            if (GImGui->ActiveId != id)
            {
                return false;
            }
            io.AddInputCharactersUTF8(text);
            (void)Draw();
            io.AddKeyEvent(ImGuiKey_Enter, true);
            (void)Draw();
            io.AddKeyEvent(ImGuiKey_Enter, false);
            (void)Draw();
            return true;
        }

    private:
        EditorCtrl& m_editor;
        NS::Ed::InspectorPanel m_inspector;
        ImGuiContext* m_gui = nullptr;
    };

    const NS::SubObjInfo* RowOf(const NS::SceneActor* actor, const NS::Object* part)
    {
        NS_ASSERT(actor != nullptr, "アクターが無い");
        const NS::SubObjInfo* found = nullptr;
        NS::ForEachReflectedSubObj(actor, [&](const NS::SubObjInfo& row, const NS::Object* live) {
            if (live == part)
            {
                found = &row;
            }
        });
        return found;
    }

    // インスペクタの、サブオブジェクト row のフィールド fieldName の行の ID
    ImGuiID FieldRowId(const NS::SubObjInfo& row, const NS::Object* part, std::string_view fieldName)
    {
        NS_ASSERT(part != nullptr, "部品が無い");
        const ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::PANEL_INSPECTOR);
        const NS::ReflectionInfo* info = part->GetReflection();
        if (window == nullptr || info == nullptr)
        {
            return 0;
        }
        int index = -1;
        for (std::size_t i = 0; i < info->fieldCount; ++i)
        {
            if (fieldName == info->fields[i].name)
            {
                index = static_cast<int>(i);
            }
        }
        ImGuiID id = ImHashStr(row.key, 0, window->ID);
        id = ImHashStr("##fields", 0, id);
        return ImHashData(&index, sizeof(index), id);
    }

    std::optional<float> DownHit(const NS::Scene& scene, const NS::Vector3& above)
    {
        float distance = 0.0f;
        if (!scene.Physics().Raycast(above, -NS::Vector3::UnitY, 20.0f, distance))
        {
            return std::nullopt;
        }
        return distance;
    }
    ImGuiID HashIndex(int index, ImGuiID seed)
    {
        return ImHashData(&index, sizeof(index), seed);
    }

    class SphereProbeActor final : public NS::SceneActor
    {
    public:
        NS_REFLECT_NONE(SphereProbeActor, NS::SceneActor)

    protected:
        void OnInit() override { CreateSubObj<NS::Collider, NS::SphereCollider>(m_collider); }
    };
}

NS_PLACEABLE(SphereProbeActor, "試しの球")

// インスペクタで当たりの形のフィールドを変えると、世界を止めたフレームの後の当たりがその形になる
TEST(EditorInspector, FieldChangeReachesTheCollision)
{
    const ScopedActorFileDirectory scope("InspectorFieldChange");
    ASSERT_TRUE(NS::ActorFileLibrary::Get().Set("SphereProbeActor", CodeValuesActorFile("SphereProbeActor")));
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    EditorCtrl editor(scene);
    editor.PlaceItem(*NS::Ed::FindPlacementItem("SphereProbeActor"));
    NS::SceneActor* prop = editor.SelectedActor();
    ASSERT_NE(prop, nullptr);
    ASSERT_EQ(prop->Transform().Scale(), NS::Vector3::One);
    const NS::SubObjInfo* row = RowOf(prop, prop->GetCollider());
    ASSERT_NE(row, nullptr);
    scene.OnUpdate();

    const NS::Vector3 above = prop->Transform().Position() + NS::Vector3{2.0f, 10.0f, 0.0f};
    const std::optional<float> before = DownHit(scene, above);
    EXPECT_TRUE(!before.has_value() || *before > 10.0f);

    InspectorFrames frames(editor);
    frames.Frame();
    frames.Frame();
    const ImGuiID input = ImHashStr("##value", 0, FieldRowId(*row, prop->GetCollider(), "半径"));
    ImGui::ActivateItemByID(input);
    GImGui->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    frames.Frame();
    ASSERT_EQ(GImGui->ActiveId, input);
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharactersUTF8("3");
    frames.Frame();
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frames.Frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frames.Frame();

    scene.OnUpdate();
    const std::optional<float> after = DownHit(scene, above);
    ASSERT_TRUE(after.has_value());
    EXPECT_NEAR(*after, 10.0f - std::sqrt(5.0f), 0.01f);
}

// インスペクタのサブオブジェクトの一覧の行で姿勢を変えると、その項目が上書きの一覧に載り、保存したシーンに書かれる
TEST(EditorInspector, PoseRowEditBecomesASceneOverride)
{
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    EditorCtrl editor(scene);
    editor.PlaceItem(*NS::Ed::FindPlacementItem("GoalActor"));
    NS::SceneActor* prop = editor.SelectedActor();
    ASSERT_NE(prop, nullptr);
    const NS::SubObjInfo* row = RowOf(prop, &prop->Transform());
    ASSERT_NE(row, nullptr);
    ASSERT_FALSE(prop->IsSceneOverride(row->key, NS::SCALE_FIELD_NAME));

    InspectorFrames frames(editor);
    frames.Frame();
    frames.Frame();
    const ImGuiID input =
        ImHashStr("##value", 0, ImHashStr("X", 0, FieldRowId(*row, &prop->Transform(), NS::SCALE_FIELD_NAME)));
    ImGui::ActivateItemByID(input);
    GImGui->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    frames.Frame();
    ASSERT_EQ(GImGui->ActiveId, input);
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharactersUTF8("2");
    frames.Frame();
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frames.Frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frames.Frame();

    EXPECT_FLOAT_EQ(prop->Transform().Scale().x, 2.0f);
    EXPECT_TRUE(prop->IsSceneOverride(row->key, NS::SCALE_FIELD_NAME));
    const nlohmann::json saved = NS::ActorToJson(prop);
    const nlohmann::json* transform = NS::SubObjFields(saved, row->key);
    ASSERT_NE(transform, nullptr);
    EXPECT_FLOAT_EQ(NS::FieldVector3(*transform, NS::SCALE_FIELD_NAME, NS::Vector3::Zero).x, 2.0f);
}

// インスペクタの上書きの項目から既定へ戻すと、描くメッシュも、世界を止めたフレームの後のメッシュの当たりも既定の形になる
TEST(EditorInspector, FieldRevertReachesTheMeshAndTheCollision)
{
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    EditorCtrl editor(scene);
    editor.PlaceItem(*NS::Ed::FindPlacementItem(NS::Ed::PARTS_CUBE_LABEL));
    NS::SceneActor* parts = editor.SelectedActor();
    ASSERT_NE(parts, nullptr);
    NS::Model* model = parts->GetModel();
    ASSERT_NE(model, nullptr);
    const NS::SubObjInfo* row = RowOf(parts, model);
    ASSERT_NE(row, nullptr);
    scene.OnUpdate();
    const NS::Mesh* cubeMesh = model->GetMesh();

    const NS::Vector3 above = parts->Transform().Position() + NS::Vector3{0.0f, 2.0f, -0.4f};
    const std::optional<float> cubeHit = DownHit(scene, above);
    ASSERT_TRUE(cubeHit.has_value());

    model->SetMeshRef("wedge45");
    parts->ReloadAssets();
    scene.OnUpdate();
    const std::optional<float> wedgeHit = DownHit(scene, above);
    ASSERT_TRUE(wedgeHit.has_value());
    ASSERT_GT(*wedgeHit, *cubeHit + 0.5f);

    InspectorFrames frames(editor);
    frames.Frame();
    frames.Frame();
    const ImGuiID rowId = FieldRowId(*row, model, "メッシュ");
    ImGui::ActivateItemByID(ImHashStr("上書き", 0, rowId));
    frames.Frame();
    char popupName[32];
    ImFormatString(popupName, sizeof(popupName), "##Popup_%08x", ImHashStr("##override", 0, rowId));
    const ImGuiWindow* popup = ImGui::FindWindowByName(popupName);
    ASSERT_NE(popup, nullptr);
    ImGui::ActivateItemByID(ImHashStr("既定に戻す", 0, popup->ID));
    frames.Frame();
    frames.Frame();

    EXPECT_EQ(model->GetMesh(), cubeMesh);
    scene.OnUpdate();
    const std::optional<float> after = DownHit(scene, above);
    ASSERT_TRUE(after.has_value());
    EXPECT_NEAR(*after, *cubeHit, 0.001f);
}

// シーンで上書きできないフィールドを直し終えて .actor へ書くと、同じ .actor のほかのアクターの、世界を止めたフレームの後の当たりも直した形になる
TEST(EditorInspector, ActorFileWriteReachesTheFollowersCollision)
{
    const ScopedActorFileDirectory scope("InspectorActorFileFollowers");
    ASSERT_TRUE(NS::ActorFileLibrary::Get().Set("SphereProbeActor", CodeValuesActorFile("SphereProbeActor")));
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    EditorCtrl editor(scene);
    const std::optional<NS::Ed::PlacementItem> item = NS::Ed::FindPlacementItem("SphereProbeActor");
    ASSERT_TRUE(item.has_value());
    editor.PlaceItem(*item);
    NS::SceneActor* source = editor.SelectedActor();
    ASSERT_NE(source, nullptr);
    editor.PlaceItem(*item);
    NS::SceneActor* follower = editor.SelectedActor();
    ASSERT_NE(follower, nullptr);
    ASSERT_NE(follower, source);
    ASSERT_EQ(follower->Transform().Scale(), NS::Vector3::One);
    follower->Transform().SetPosition(source->Transform().Position() + NS::Vector3{5.0f, 0.0f, 0.0f});
    scene.OnUpdate();

    const NS::Vector3 above = follower->Transform().Position() + NS::Vector3{2.0f, 10.0f, 0.0f};
    const std::optional<float> before = DownHit(scene, above);
    EXPECT_TRUE(!before.has_value() || *before > 10.0f);

    NS::SphereCollider* sphere = NS::Cast<NS::SphereCollider>(source->GetCollider());
    ASSERT_NE(sphere, nullptr);
    const NS::SubObjInfo* row = RowOf(source, sphere);
    ASSERT_NE(row, nullptr);
    editor.SelectActorById(source->Id());
    editor.BeginSubObjEdit();
    sphere->SetRadius(3.0f);
    editor.NoteFieldEdit(source, *row, "半径");
    editor.CommitSubObjEdit();

    scene.OnUpdate();
    const std::optional<float> after = DownHit(scene, above);
    ASSERT_TRUE(after.has_value());
    EXPECT_NEAR(*after, 10.0f - std::sqrt(5.0f), 0.01f);
}

// マテリアルを付けると、描くマテリアルが付けた物になる
TEST(EditorInspector, MaterialApplyReachesTheModelDraw)
{
    NS::Application app(HiddenAppDesc("マテリアルを付ける試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        scene.SetSimulationEnabled(false);
        EditorCtrl editor(scene);
        editor.PlaceItem(*NS::Ed::FindPlacementItem(NS::Ed::PARTS_CUBE_LABEL));
        NS::SceneActor* parts = editor.SelectedActor();
        ASSERT_NE(parts, nullptr);
        const std::string stone = "Assets/Materials/stone.mat";
        ASSERT_TRUE(editor.ApplyMaterialToSelected(
            NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), stone)));
        EXPECT_EQ(parts->GetModel()->MakeDrawItem(NS::Matrix::Identity).material,
                  app.Assets().LoadMaterial(stone)->D3D());
    }));
    EXPECT_EQ(app.Run(), 0);
}

// マテリアルスロットの行はメッシュのマテリアルの名前ごとに出る。
// インスペクターと同じ手順で行を書くと直後に描くマテリアルが替わり、上書きを既定に戻すと元に戻る
TEST(EditorInspector, MaterialSlotRowsFollowTheMeshAndReachTheDraw)
{
    NS::Application app(HiddenAppDesc("マテリアルスロットの試し", {160, 90}));
    ASSERT_TRUE(app.IsValid());
    app.AddLayer(std::make_unique<TestCheckLayer>([&app] {
        NS::Scene scene;
        scene.SetSimulationEnabled(false);
        EditorCtrl editor(scene);
        editor.PlaceItem(*NS::Ed::FindPlacementItem("PlayerActor"));
        NS::SceneActor* player = editor.SelectedActor();
        ASSERT_NE(player, nullptr);
        NS::Model* model = player->GetModel();
        ASSERT_NE(model, nullptr);
        const NS::SubObjInfo* row = RowOf(player, model);
        ASSERT_NE(row, nullptr);
        const std::vector<NS::MeshMaterial>& sources = model->MeshField()->Materials();
        ASSERT_FALSE(sources.empty());

        {
            InspectorFrame frame(editor);
            (void)frame.Draw();
            const std::string text = frame.Draw();
            const std::size_t slotsRow = text.find("マテリアルスロット");
            ASSERT_NE(slotsRow, std::string::npos);
            for (const NS::MeshMaterial& source : sources)
            {
                EXPECT_NE(text.find(source.name, slotsRow), std::string::npos) << source.name;
            }
        }

        // visor の範囲を描く Material
        const auto visorMaterial = [model] {
            std::vector<NS::Gfx::DrawItem> items;
            model->Collect(NS::Gfx::RenderContext{}, NS::Matrix::Identity, items);
            const std::vector<NS::MeshMaterial>& materials = model->MeshField()->Materials();
            for (const NS::SubMesh& range : model->MeshField()->SubMeshes())
            {
                if (materials[range.materialIndex].name != "visor")
                {
                    continue;
                }
                for (const NS::Gfx::DrawItem& item : items)
                {
                    if (item.indexStart == range.indexStart)
                    {
                        return item.material;
                    }
                }
            }
            return static_cast<NS::Gfx::D3DMaterial*>(nullptr);
        };
        NS::Gfx::D3DMaterial* before = visorMaterial();
        ASSERT_NE(before, nullptr);

        const NS::FieldDesc* field = NS::FindField(model->GetReflection(), "マテリアルスロット");
        ASSERT_NE(field, nullptr);
        NS::Material* slot = app.Assets().LoadMaterial("Assets/Materials/skinned_debug.mat");
        ASSERT_NE(slot->D3D(), before);
        const std::vector<NS::MaterialSlot> slots{NS::MaterialSlot{.name = "visor", .material = slot}};
        editor.BeginSubObjEdit();
        ASSERT_EQ(field->set(model, &slots), NS::FieldWriteResult::Written);
        editor.NoteFieldEdit(player, *row, "マテリアルスロット");
        editor.CommitSubObjEdit();
        editor.FinishFieldWrite(player, field->type);
        EXPECT_EQ(visorMaterial(), slot->D3D());
        ASSERT_TRUE(player->IsSceneOverride(row->key, "マテリアルスロット"));

        InspectorFrames frames(editor);
        frames.Frame();
        frames.Frame();
        const ImGuiID rowId = FieldRowId(*row, model, "マテリアルスロット");
        ImGui::ActivateItemByID(ImHashStr("上書き", 0, rowId));
        frames.Frame();
        char popupName[32];
        ImFormatString(popupName, sizeof(popupName), "##Popup_%08x", ImHashStr("##override", 0, rowId));
        const ImGuiWindow* popup = ImGui::FindWindowByName(popupName);
        ASSERT_NE(popup, nullptr);
        ImGui::ActivateItemByID(ImHashStr("既定に戻す", 0, popup->ID));
        frames.Frame();
        frames.Frame();
        EXPECT_TRUE(model->MaterialSlots().empty());
        EXPECT_EQ(visorMaterial(), before);
    }));
    EXPECT_EQ(app.Run(), 0);
}

// シーン設定で空を外すと環境の履歴が 1 つ積まれ、Undo 1 回で空が戻る
TEST(EditorInspector, SkyboxEditUndoesThroughTheEnvironmentHistory)
{
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    nlohmann::json doc = NS::MakeSceneJson();
    NS::WriteSceneEnvironment(doc, NS::SceneEnvironment{.skybox = "Assets/Skybox/kurt"});
    scene.ResetFromJson(doc);
    EditorCtrl editor(scene);
    const nlohmann::json before = scene.ToJson();

    InspectorFrames frames(editor);
    frames.Frame();
    frames.Frame();
    const ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::PANEL_INSPECTOR);
    ASSERT_NE(window, nullptr);
    ImGui::ActivateItemByID(ImHashStr("表示しない", 0, window->ID));
    frames.Frame();
    frames.Frame();

    EXPECT_TRUE(scene.SkyboxPath().empty());
    EXPECT_EQ(editor.Editor().Undo().UndoSize(), 1u);
    EXPECT_TRUE(editor.Editor().HasUnsavedChanges());
    ASSERT_TRUE(editor.Editor().PerformUndo());
    EXPECT_EQ(scene.ToJson(), before);
    EXPECT_EQ(NS::ReadSceneEnvironment(scene.ToJson()).skybox, "Assets/Skybox/kurt");
}

// シーン設定で打った曲の音量はフレームをまたいで残り、適用で環境の履歴が 1 つ積まれる
TEST(EditorInspector, MusicVolumeEditUndoesThroughTheEnvironmentHistory)
{
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    EditorCtrl editor(scene);
    const nlohmann::json before = scene.ToJson();
    const float volumeBefore = scene.Environment().musicVolume;
    ASSERT_NE(volumeBefore, 0.25f);

    InspectorFrames frames(editor);
    frames.Frame();
    frames.Frame();
    const ImGuiWindow* window = ImGui::FindWindowByName(NS::Ed::PANEL_INSPECTOR);
    ASSERT_NE(window, nullptr);
    const NS::ReflectionInfo* info = NS::SceneEnvironment::StaticReflection();
    int volumeIndex = -1;
    for (std::size_t i = 0; i < info->fieldCount; ++i)
    {
        if (std::string_view{info->fields[i].name} == "musicVolume")
        {
            volumeIndex = static_cast<int>(i);
        }
    }
    ASSERT_GE(volumeIndex, 0);
    const ImGuiID input =
        ImHashStr("##value", 0, HashIndex(volumeIndex, ImHashStr("##value-fields", 0, window->ID)));
    ImGui::ActivateItemByID(input);
    GImGui->NavNextActivateFlags = ImGuiActivateFlags_PreferInput;
    frames.Frame();
    ASSERT_EQ(GImGui->ActiveId, input);
    ImGuiIO& io = ImGui::GetIO();
    io.AddInputCharactersUTF8("0.25");
    frames.Frame();
    io.AddKeyEvent(ImGuiKey_Enter, true);
    frames.Frame();
    io.AddKeyEvent(ImGuiKey_Enter, false);
    frames.Frame();
    frames.Frame();
    EXPECT_EQ(scene.Environment().musicVolume, volumeBefore);

    ImGui::ActivateItemByID(ImHashStr("曲を適用", 0, window->ID));
    frames.Frame();
    frames.Frame();
    EXPECT_FLOAT_EQ(scene.Environment().musicVolume, 0.25f);
    EXPECT_EQ(editor.Editor().Undo().UndoSize(), 1u);

    ASSERT_TRUE(editor.Editor().PerformUndo());
    EXPECT_EQ(scene.ToJson(), before);
    frames.Frame();
    ImGui::ActivateItemByID(ImHashStr("曲を適用", 0, window->ID));
    frames.Frame();
    frames.Frame();
    EXPECT_EQ(editor.Editor().Undo().UndoSize(), 0u);
    EXPECT_EQ(scene.ToJson(), before);
}

TEST(EditorInspector, SetSceneMusicPushesOneEnvironmentCommand)
{
    NS::Scene scene;
    scene.SetSimulationEnabled(false);
    EditorCtrl editor(scene);
    const nlohmann::json before = scene.ToJson();

    const float distance = editor.SceneSoundFullVolumeDistance();

    ASSERT_TRUE(editor.SetSceneMusic("Assets/Sounds/bgm_course.wav", 0.4f, distance));
    EXPECT_EQ(editor.SceneMusic(), "Assets/Sounds/bgm_course.wav");
    EXPECT_FLOAT_EQ(editor.SceneMusicVolume(), 0.4f);
    EXPECT_TRUE(editor.SetSceneMusic("Assets/Sounds/bgm_course.wav", 0.4f, distance));
    EXPECT_FALSE(
        editor.SetSceneMusic("Assets/Sounds/bgm_course.wav", std::numeric_limits<float>::quiet_NaN(), distance));
    EXPECT_EQ(editor.Editor().Undo().UndoSize(), 1u);

    EXPECT_FALSE(editor.SetSceneMusic("Assets/Sounds/bgm_course.wav", 0.4f, 0.0f));
    EXPECT_FALSE(
        editor.SetSceneMusic("Assets/Sounds/bgm_course.wav", 0.4f, std::numeric_limits<float>::quiet_NaN()));
    ASSERT_TRUE(editor.SetSceneMusic("Assets/Sounds/bgm_course.wav", 0.4f, distance + 5.0f));
    EXPECT_FLOAT_EQ(editor.SceneSoundFullVolumeDistance(), distance + 5.0f);
    EXPECT_EQ(editor.Editor().Undo().UndoSize(), 2u);
    ASSERT_TRUE(editor.Editor().PerformUndo());
    EXPECT_FLOAT_EQ(editor.SceneSoundFullVolumeDistance(), distance);

    ASSERT_TRUE(editor.Editor().PerformUndo());
    EXPECT_EQ(scene.ToJson(), before);
}


// シーンで選んだアクターの .actor の演出がフィールドに出る
