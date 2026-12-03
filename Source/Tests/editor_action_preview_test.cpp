#include "Editor/ActionPreview.h"
#include "Editor/ActionPreviewRun.h"
#include "Editor/ActionTimelinePanel.h"
#include "Editor/EditorController.h"
#include "Editor/GameViewPanel.h"
#include "Editor/PanelIds.h"
#include "Editor/SceneViewPanel.h"
#include "Game/Scene/GameScene.h"
#include "NSlib/Core/Animation/AnimClip.h"
#include "NSlib/CoreObject/Action/ActorAction.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "TestActorFile.h"
#include "NSlib/Audio/AudioDevice.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "Tests/TestScreenAction.h"
#include "Tests/TestSceneSetup.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/Clock.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/Core/Windows/Window.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/SubObjs/Animation.h"
#include "NSlib/CoreObject/SubObjs/CharaCtrl.h"
#include "NSlib/CoreObject/SubObjs/EffectObj.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/SubObjs/Transform.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/Gfx/D3DDevice.h"
#include "NSlib/Gfx/D3DRenderTarget.h"
#include "NSlib/Gfx/D3DTexture.h"
#include "TestSpawn.h"
#include "Tests/TestAnimatedPlayerActor.h"
#include "Tests/TestHeadlessImGui.h"
#include "Tests/TestViewCamera.h"

#include <d3d11.h>
#include <gtest/gtest.h>
#include <imgui.h>
#include <imgui_internal.h>
#include <wrl/client.h>

#include <cstddef>
#include <filesystem>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <vector>

namespace
{
    class PreviewMovingBoxActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(PreviewMovingBoxActor, NS::EntityActor)

        static constexpr float k_Step = 0.1f;
        static inline std::vector<bool> s_hadAudio;

    protected:
        void OnInit() override
        {
            NS::Model* model = CreateSubObj(m_model);
            model->SetMeshRef("cube");
            model->SetMaterialRef("Assets/Materials/player.mat");
        }
        void OnEntityUpdate() override
        {
            if (!IsStopped())
            {
                StepStateMachine();
            }
            if (!IsStopped())
            {
                Transform().ShiftPosition(NS::Vector3{k_Step, 0.0f, 0.0f});
                s_hadAudio.push_back(OwningScene()->GetAudioDevice() != nullptr);
            }
        }
    };

    std::unique_ptr<NS::Scene> MakeEmptyScene()
    {
        return std::make_unique<NS::Scene>();
    }

    // 動く立方体 1 つとカメラを置いた、編集中のシーンの代わり
    void PlaceEditScene(NS::Scene& scene)
    {
        ASSERT_NE(SpawnFromActorFile<PreviewMovingBoxActor>(scene, "PreviewMovingBoxActor"), nullptr);
        PlaceViewCamera(scene, NS::Vector3{0.0f, 0.0f, -5.0f}, NS::Vector3{});
    }

    NS::Ed::ActionPreviewSource SourceOf(const NS::Scene& edit, int lastFrame)
    {
        NS::Ed::ActionPreviewSource source;
        source.makeScene = &MakeEmptyScene;
        source.sceneJson = edit.ToJson();
        source.range = NS::Ed::TimelineFrameRange{0, lastFrame};
        return source;
    }

    const NS::SceneActor* MovingBoxOf(NS::Scene& scene)
    {
        for (NS::SceneActor* actor : scene.Actors())
        {
            if (NS::Cast<PreviewMovingBoxActor>(actor) != nullptr)
            {
                return actor;
            }
        }
        return nullptr;
    }

    std::vector<NS::uint8> ReadPixels(NS::Gfx::D3DRenderTarget& target)
    {
        ID3D11Texture2D* texture = target.Color()->Native();
        D3D11_TEXTURE2D_DESC desc{};
        texture->GetDesc(&desc);
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        desc.MiscFlags = 0;
        Microsoft::WRL::ComPtr<ID3D11Texture2D> staging;
        if (FAILED(NS::Gfx::D3DDevice::Current()->Native()->CreateTexture2D(&desc, nullptr, staging.GetAddressOf())))
        {
            return {};
        }
        NS::Gfx::D3DDevice::Current()->NativeContext()->CopyResource(staging.Get(), texture);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(NS::Gfx::D3DDevice::Current()->NativeContext()->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
        {
            return {};
        }
        std::vector<NS::uint8> pixels;
        for (UINT y = 0; y < desc.Height; ++y)
        {
            const NS::uint8* row = static_cast<const NS::uint8*>(mapped.pData) + y * mapped.RowPitch;
            pixels.insert(pixels.end(), row, row + desc.Width * 4);
        }
        NS::Gfx::D3DDevice::Current()->NativeContext()->Unmap(staging.Get(), 0);
        return pixels;
    }
}

NS_CLASS(PreviewMovingBoxActor)

TEST(EditorActionPreview, PreviewSceneIsBuiltFromTheCopyOfTheEditScene)
{
    NS::Scene edit;
    PlaceEditScene(edit);
    NS::Ed::ActionPreviewRun run;
    run.Open(SourceOf(edit, 60));
    ASSERT_TRUE(run.IsOpen());
    NS::Scene* preview = run.Seek(0);
    ASSERT_NE(preview, nullptr);
    EXPECT_NE(preview, &edit);
    EXPECT_EQ(preview->Actors().ActorCount(), edit.Actors().ActorCount());
    const NS::SceneActor* box = MovingBoxOf(*preview);
    ASSERT_NE(box, nullptr);
    EXPECT_NEAR(box->Transform().Position().x, PreviewMovingBoxActor::k_Step, 1.0e-5f);
}

TEST(EditorActionPreview, AdvancingThePreviewLeavesTheEditSceneUnchanged)
{
    NS::Scene edit;
    PlaceEditScene(edit);
    const nlohmann::json before = edit.ToJson();
    NS::Ed::ActionPreviewRun run;
    run.Open(SourceOf(edit, 60));
    ASSERT_NE(run.Seek(30), nullptr);
    EXPECT_EQ(edit.ToJson(), before);
    run.Close();
    EXPECT_EQ(edit.ToJson(), before);
}

TEST(EditorActionPreview, ClosingDropsThePreviewScene)
{
    NS::Scene edit;
    PlaceEditScene(edit);
    NS::Ed::ActionPreviewRun run;
    run.Open(SourceOf(edit, 60));
    ASSERT_NE(run.Seek(3), nullptr);
    run.Close();
    EXPECT_FALSE(run.IsOpen());
    EXPECT_EQ(run.Preview().Scene(), nullptr);
    EXPECT_EQ(run.Seek(3), nullptr);
}

TEST(EditorActionPreview, JumpingSeveralFramesStepsWithoutTheAudioDevice)
{
    NS::Audio::AudioDevice audio(false);
    NS::Scene edit;
    PlaceEditScene(edit);
    NS::Ed::ActionPreviewSource source = SourceOf(edit, 60);
    source.audio = &audio;
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));

    PreviewMovingBoxActor::s_hadAudio.clear();
    NS::Scene* preview = run.Seek(0);
    ASSERT_NE(preview, nullptr);
    EXPECT_EQ(PreviewMovingBoxActor::s_hadAudio, (std::vector<bool>{true}));

    PreviewMovingBoxActor::s_hadAudio.clear();
    ASSERT_NE(run.Seek(1), nullptr);
    EXPECT_EQ(PreviewMovingBoxActor::s_hadAudio, (std::vector<bool>{true}));

    PreviewMovingBoxActor::s_hadAudio.clear();
    preview = run.Seek(5);
    ASSERT_NE(preview, nullptr);
    EXPECT_EQ(PreviewMovingBoxActor::s_hadAudio, (std::vector<bool>{false, false, false, false}));
    EXPECT_EQ(preview->GetAudioDevice(), &audio);

    PreviewMovingBoxActor::s_hadAudio.clear();
    ASSERT_NE(run.Seek(8, true), nullptr);
    EXPECT_EQ(PreviewMovingBoxActor::s_hadAudio, (std::vector<bool>{true, true, true}));

    PreviewMovingBoxActor::s_hadAudio.clear();
    preview = run.Seek(2);
    ASSERT_NE(preview, nullptr);
    EXPECT_EQ(PreviewMovingBoxActor::s_hadAudio, (std::vector<bool>{false, false, false}));
    EXPECT_EQ(preview->GetAudioDevice(), &audio);
    run.Close();
}

TEST(EditorActionPreview, PlaybackAdvancesByFixedFramesOnlyWhilePlaying)
{
    const float fixed = NS::OS::FrameTimer::FixedDelta();
    const NS::Ed::TimelineFrameRange range{0, 5};
    NS::Ed::TimelinePlayback playback;
    EXPECT_FALSE(playback.Advance(fixed * 3.0f, range));
    EXPECT_EQ(playback.frame, 0);

    playback.playing = true;
    EXPECT_TRUE(playback.Advance(fixed * 2.5f, range));
    EXPECT_EQ(playback.frame, 2);
    EXPECT_TRUE(playback.Advance(fixed * 0.75f, range));
    EXPECT_EQ(playback.frame, 3);
    EXPECT_FALSE(playback.Advance(fixed * 0.1f, range));
    EXPECT_EQ(playback.frame, 3);

    EXPECT_TRUE(playback.Advance(fixed * 10.0f, range));
    EXPECT_EQ(playback.frame, 5);
    EXPECT_FALSE(playback.playing);
    playback.Seek(0, range);
    playback.playing = true;
    EXPECT_FALSE(playback.Advance(std::numeric_limits<float>::quiet_NaN(), range));
    EXPECT_FALSE(playback.Advance(-1.0f, range));
    EXPECT_EQ(playback.frame, 0);
}

namespace
{
    constexpr const char* k_ProbeName = "PreviewProbeActor";
    constexpr NS::uint32 k_ProbeId = 2;

    // 演出・動作のサブオブジェクトを持ち、移動処理が呼ばれた回数を数えるアクター
    class PreviewProbeActor final : public NS::EntityActor
    {
    public:
        NS_REFLECT_NONE(PreviewProbeActor, NS::EntityActor)

        int bodySteps = 0;

    protected:
        void OnInit() override
        {
            CreateSubObj(m_actorAction);
        }
        void OnEntityUpdate() override
        {
            if (!IsStopped())
            {
                StepStateMachine();
            }
            // 状態機械の中でヒットストップを要求したフレームは、体を進めない
            if (!IsStopped())
            {
                ++bodySteps;
            }
        }
    };

    // 動作 Wave と演出 Hit を書いた、PreviewProbeActor の .actor
    nlohmann::json ProbeActorFile()
    {
        const auto screen = TestFlashItem(0.6f, 6);
        NS::ActorActionInfo wave;
        wave.name = "Wave";
        wave.events = {{screen, 2, 6}, {NS::ActionSoundInfo{}, 6, 1}};
        nlohmann::json actorFile = CodeValuesActorFile(k_ProbeName);
        NS::WriteActorActions(actorFile, {wave});
        return actorFile;
    }

    nlohmann::json ProbeActorFileWithCue()
    {
        nlohmann::json actorFile = ProbeActorFile();
        auto entries = NS::ReadActorActions(k_ProbeName, actorFile);
        entries.push_back({.name = "Flash", .events = {{TestFlashItem(0.8f, 9), 0, 9}}, .kind = NS::ActionKind::Cue});
        NS::WriteActorActions(actorFile, entries);
        return actorFile;
    }

    // PreviewProbeActor 1 体を永続 id k_ProbeId で置いた、編集中のシーンの代わり
    void PlaceProbeScene(NS::Scene& scene)
    {
        nlohmann::json doc = NS::MakeSceneJson();
        AddActorJson(doc, k_ProbeName, k_ProbeId, NS::Vector3{});
        scene.ResetFromJson(doc);
    }

    // PlaceProbeScene のシーンで、主役のアクターの target を再生するプレビューの元
    NS::Ed::ActionPreviewSource ProbeSource(const NS::Scene& edit, const char* name)
    {
        NS::Ed::ActionPreviewSource source = SourceOf(edit, 20);
        source.leadActorId = k_ProbeId;
        source.target = NS::Ed::PreviewTarget{.name = name};
        return source;
    }

    // frame まで進めたプレビュー用シーンの主役のアクター
    PreviewProbeActor* ProbeAt(NS::Ed::ActionPreviewRun& run, int frame)
    {
        NS::Scene* scene = run.Seek(frame);
        if (scene == nullptr)
        {
            return nullptr;
        }
        return NS::Cast<PreviewProbeActor>(scene->Actors().FindByActorId(k_ProbeId));
    }
}

NS_PLACEABLE(PreviewProbeActor, "試しの下見の主役")

TEST(EditorActionPreviewPlay, TheSelectedAnimationKeepsPlayingForTheStoppedActor)
{
    const ScopedPlayerActionClips clips({{"Wait", "Assets/Models/Xbot.glb#idle"},
                                         {"Fall", "Assets/Models/Xbot.glb#idle"},
                                         {"Jump", "Assets/Models/Xbot.glb#run"}});
    NS::Scene edit;
    const TestAnimatedPlayerActor* actor = SpawnTestAnimatedPlayer(edit);
    ASSERT_NE(actor, nullptr);
    NS::Ed::ActionPreviewSource source = ProbeSource(edit, "Jump");
    source.leadActorId = actor->Id();
    source.immediateItem = 0;
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));

    NS::Scene* scene = run.Seek(0);
    ASSERT_NE(scene, nullptr);
    const NS::SceneActor* lead = scene->Actors().FindByActorId(actor->Id());
    ASSERT_NE(lead, nullptr);
    const NS::Animation* animation = lead->AnimationSubObj();
    ASSERT_NE(animation, nullptr);
    ASSERT_NE(animation->CurrentClip(), nullptr);
    EXPECT_EQ(animation->CurrentClip()->name, "run");
    const float time = animation->Time();
    ASSERT_EQ(run.Seek(1), scene);
    ASSERT_NE(animation->CurrentClip(), nullptr);
    EXPECT_EQ(animation->CurrentClip()->name, "run");
    EXPECT_GT(animation->Time(), time);
}

TEST(EditorActionPreviewPlay, TheDashAndReboundTailsPlayWithoutMovement)
{
    NS::Scene edit;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", k_ProbeId, {});
    edit.ResetFromJson(doc);
    for (const auto [name, item] : {std::pair{"AirDash", "DashTrail"},
                                    std::pair{"地形の反動の明けの追加[2 回目]", "ReboundFlight"}})
    {
        SCOPED_TRACE(item);
        NS::Ed::ActionPreviewSource source = ProbeSource(edit, name);
        const NS::ActorActionInfo* action =
            NS::Cast<NS::EntityActor>(edit.Actors().FindByActorId(k_ProbeId))->ActorActionSubObj()->FindEntry(name);
        ASSERT_NE(action, nullptr);
        for (std::size_t index = 0; index < action->events.size(); ++index)
        {
            if (action->events[index].item.TypeName() == item)
            {
                source.immediateItem = index;
                break;
            }
        }
        ASSERT_TRUE(source.immediateItem);
        NS::Ed::ActionPreviewRun run;
        run.Open(std::move(source));
        NS::Scene* scene = run.Seek(0);
        ASSERT_NE(scene, nullptr);
        const NS::EffectObj* effects = scene->Actors().FindByActorId(k_ProbeId)->GetEffect();
        ASSERT_NE(effects, nullptr);
        EXPECT_EQ(effects->Records().size(), 1u);
    }
}

// CharaCtrl を持たないアクターに接地を待つ押し方を書くと、待たずに理由を付けて断る
TEST(EditorActionPreviewPlay, WaitingForGroundNeedsACharaCtrl)
{
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::ActionPreviewSource source = ProbeSource(edit, "Wave");
    NS::Ed::PreviewInput input;
    input.action = "Wave";
    input.waitForGround = true;
    input.steps = {NS::Ed::PreviewInputStep{.from = 0, .to = std::nullopt, .button = NS::OS::GamepadButton::A}};
    source.inputs = {input};
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));
    EXPECT_EQ(run.Seek(0), nullptr);
    EXPECT_NE(run.Error().find("waitForGround"), std::string::npos) << run.Error();
}

TEST(EditorActionPreviewPlay, AnActionRunsTheEventsOfEachFrameOnTheStoppedLeadActor)
{
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    const nlohmann::json before = edit.ToJson();
    NS::Ed::ActionPreviewRun run;
    run.Open(ProbeSource(edit, "Wave"));

    PreviewProbeActor* lead = ProbeAt(run, 0);
    ASSERT_NE(lead, nullptr) << run.Error();
    EXPECT_EQ(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 0);

    lead = ProbeAt(run, 1);
    ASSERT_NE(lead, nullptr);
    EXPECT_EQ(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 0);

    lead = ProbeAt(run, 2);
    ASSERT_NE(lead, nullptr);
    EXPECT_GT(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 0);

    lead = ProbeAt(run, 3);
    ASSERT_NE(lead, nullptr);
    EXPECT_EQ(lead->bodySteps, 0);
    EXPECT_FALSE(lead->ActorActionSubObj()->IsRunning());

    // 前のフレームへ戻ると先頭から作り直すので、後のフレームの事象は出ていない
    lead = ProbeAt(run, 1);
    ASSERT_NE(lead, nullptr);
    EXPECT_EQ(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 0);

    EXPECT_EQ(edit.ToJson(), before);
    run.Close();
}

TEST(EditorActionPreviewPlay, AMissingTargetIsRefusedWithAReason)
{
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::ActionPreviewRun run;

    run.Open(ProbeSource(edit, "Nothing"));
    EXPECT_EQ(run.Seek(0), nullptr);
    EXPECT_FALSE(run.Error().empty());

    NS::Ed::ActionPreviewSource noLead = ProbeSource(edit, "Wave");
    noLead.leadActorId = 99;
    run.Open(std::move(noLead));
    EXPECT_EQ(run.Seek(0), nullptr);
    EXPECT_FALSE(run.Error().empty());
    run.Close();
}

TEST(EditorActionPreviewPlay, AnAdditionalCueStartsAtItsOwnFrameAndRewindsTogether)
{
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFileWithCue());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::ActionPreviewSource source = ProbeSource(edit, "Wave");
    source.target.additional = {{.name = "Flash", .start = 4}};
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));

    PreviewProbeActor* lead = ProbeAt(run, 2);
    ASSERT_NE(lead, nullptr);
    const int mainFrames = lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames();
    ASSERT_GT(mainFrames, 0);
    EXPECT_LE(mainFrames, 6);
    lead = ProbeAt(run, 4);
    ASSERT_NE(lead, nullptr);
    EXPECT_GT(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 6);
    lead = ProbeAt(run, 2);
    ASSERT_NE(lead, nullptr);
    EXPECT_EQ(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), mainFrames);
}

TEST(EditorActionPreviewPlay, ThePlayerStaysPutWhileItsActionPlays)
{
    NS::Scene edit;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "PlayerActor", 2, NS::Vector3{0.0f, 1.0f, 0.0f});
    edit.ResetFromJson(doc);
    NS::Ed::ActionPreviewSource source = SourceOf(edit, 60);
    source.leadActorId = 2;
    source.target = NS::Ed::PreviewTarget{.name = "Jump"};
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));

    NS::Scene* preview = run.Seek(30);
    ASSERT_NE(preview, nullptr) << run.Error();
    const NS::SceneActor* player = preview->Actors().FindByActorId(2);
    ASSERT_NE(player, nullptr);
    // 止めていなければ、足場の無い自機は 30 フレームの間に落ちる
    const NS::Vector3 position = player->Transform().Position();
    EXPECT_FLOAT_EQ(position.x, 0.0f);
    EXPECT_FLOAT_EQ(position.y, 1.0f);
    EXPECT_FLOAT_EQ(position.z, 0.0f);
    run.Close();
}

TEST(EditorActionPreviewFilter, OnlyTheChosenItemsArePlayedAndTheActorFileIsUnchanged)
{
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    const nlohmann::json* actorFile = NS::ActorFileLibrary::Get().Values(k_ProbeName);
    ASSERT_NE(actorFile, nullptr);
    const nlohmann::json fileBefore = *actorFile;
    NS::Scene edit;
    PlaceProbeScene(edit);

    NS::Ed::ActionPreviewRun run;
    PreviewProbeActor* lead = nullptr;

    // 動作 Wave の 1 つ目の事象を切ると、そのフレームに光らない
    run.Open(ProbeSource(edit, "Wave"));
    NS::Ed::PreviewItemFilter off;
    off.off = {NS::Ed::PreviewItemRef{.name = "Wave", .index = 0}};
    run.SetFilter(off);
    lead = ProbeAt(run, 2);
    ASSERT_NE(lead, nullptr) << run.Error();
    EXPECT_EQ(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 0);
    ASSERT_EQ(lead->ActorActionSubObj()->Actions()[0].events.size(), 1u);
    EXPECT_EQ(lead->ActorActionSubObj()->Actions()[0].events[0].start, 6);

    // 全部に戻すと、.actor の文書と同じ並びで出る
    run.SetFilter({});
    lead = ProbeAt(run, 2);
    ASSERT_NE(lead, nullptr);
    EXPECT_GT(lead->OwningScene()->GetSceneRenderer()->ActiveScreenFrames(), 0);
    EXPECT_EQ(lead->ActorActionSubObj()->Actions()[0].events.size(), 2u);
    EXPECT_EQ(*NS::ActorFileLibrary::Get().Values(k_ProbeName), fileBefore);
    run.Close();
}

namespace
{
    // シーンで id のアクターを選び、パネルを 1 回描いてその .actor を開かせる
    void OpenActorFileOf(NS::Ed::EditorController& editor,
                         NS::Ed::ActionTimelinePanel& timeline,
                         NS::uint32 id,
                         const char* actorFile)
    {
        editor.SelectActorById(id);
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
        ImGui::SetNextWindowSize(ImVec2{650.0f, 780.0f});
        timeline.Render(editor);
        ImGui::EndFrame();
        ASSERT_EQ(timeline.EditingActorFile(), actorFile);
    }

    // プレビュー用シーンにいる、永続 id が id のアクター
    NS::SceneActor* PreviewActorOf(NS::Ed::ActionTimelinePanel& timeline, NS::uint32 id)
    {
        NS::Ed::TimelinePreview* preview = timeline.Preview();
        if (preview == nullptr || preview->Scene() == nullptr)
        {
            return nullptr;
        }
        return preview->Scene()->Actors().FindByActorId(id);
    }

    // 同梱の PlayerActor.preview.json に書いた、自機のアクションの押し方
    std::vector<NS::Ed::PreviewInput> ShippedPlayerInputs()
    {
        std::string error;
        const std::optional<NS::Ed::PreviewFile> file = NS::Ed::LoadPreviewFile(
            NS::Ed::PreviewFilePath(NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Previews"),
                                    "PlayerActor"),
            error);
        EXPECT_TRUE(file.has_value()) << error;
        if (!file.has_value())
        {
            return {};
        }
        return file->inputs;
    }

    ImGuiWindow* TimelineBandsWindow(ImGuiWindow* panel)
    {
        const ImGuiID childId = panel->GetID("##timeline");
        for (ImGuiWindow* window : ImGui::GetCurrentContext()->Windows)
        {
            if (window->ParentWindow == panel && window->ChildId == childId)
            {
                return window;
            }
        }
        return nullptr;
    }
}

TEST(EditorActionPreview, PanelButtonsDriveThePreviewFrame)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    EXPECT_FALSE(timeline.OpenPreview(editor)) << "作り方を受け取る前は開けない";
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }});
    EXPECT_FALSE(timeline.OpenPreview(editor)) << "再生する動作も束も無い間は開けない";
    EXPECT_EQ(timeline.Preview(), nullptr);

    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    EXPECT_EQ(timeline.CurrentPreviewTarget(), (NS::Ed::PreviewTarget{.name = "Wave"}));
    ASSERT_TRUE(timeline.OpenPreview(editor)) << timeline.Status();
    ASSERT_NE(timeline.Preview(), nullptr);
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{0});

    const float fixed = NS::OS::FrameTimer::FixedDelta();
    timeline.Tick(editor, fixed * 3.5f);
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{0}) << "再生していない間は進まない";
    timeline.PlayPreviewFromStart();
    timeline.Tick(editor, 2.0f);
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{0});
    timeline.Tick(editor, fixed * 3.5f);
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{3});
    // 動作 Wave のフレーム 2 の画面の光が、プレビュー用シーンに出ている
    ASSERT_NE(timeline.Preview()->Scene(), nullptr);
    EXPECT_GT(timeline.Preview()->Scene()->GetSceneRenderer()->ActiveScreenFrames(), 0);
    timeline.PausePreview();
    timeline.Tick(editor, fixed * 3.5f);
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{3});
    timeline.StepPreviewFrame();
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{4});
    timeline.RewindPreview();
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{0});
    EXPECT_EQ(timeline.Preview()->Scene()->GetSceneRenderer()->ActiveScreenFrames(), 0);
    timeline.ClosePreview();
    EXPECT_EQ(timeline.Preview(), nullptr);
}

TEST(EditorActionPreview, ClickingAnItemPreviewsItImmediatelyAndThePanelStepsOneFrame)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    ImGuiWindow* panel = ImGui::FindWindowByName(NS::Ed::k_PanelActionTimeline);
    ASSERT_NE(panel, nullptr);
    ImGuiWindow* bands = TimelineBandsWindow(panel);
    ASSERT_NE(bands, nullptr);

    const auto frame = [&](const char* activate = nullptr) {
        ImGui::NewFrame();
        if (activate != nullptr)
        {
            context->NavActivateId = panel->GetID(activate);
            context->NavActivateDownId = context->NavActivateId;
        }
        ImGui::SetNextWindowSize({650.0f, 780.0f});
        timeline.Render(editor);
        ImGui::EndFrame();
    };
    const ImVec2 origin = bands->DC.CursorStartPos;
    const ImGuiStyle& style = ImGui::GetStyle();
    const float rulerHeight = ImGui::GetFrameHeight();
    ImGui::GetIO().AddMousePosEvent(origin.x + 146.0f,
                                  origin.y + (rulerHeight + style.ItemSpacing.y) * 2.0f +
                                      ImGui::GetFontSize() * 0.5f);
    frame();
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame();
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame();

    ASSERT_NE(timeline.Preview(), nullptr);
    EXPECT_EQ(timeline.Preview()->Frame(), 0);
    const NS::SceneActor* lead = PreviewActorOf(timeline, k_ProbeId);
    ASSERT_NE(lead, nullptr);
    const NS::SceneRenderer* renderer = lead->OwningScene()->GetSceneRenderer();
    const int remaining = renderer->ActiveScreenFrames();
    ASSERT_GT(remaining, 0);
    frame("+1F");
    EXPECT_EQ(timeline.Preview()->Frame(), 1);
    EXPECT_EQ(renderer->ActiveScreenFrames(), remaining - 1);

    timeline.SetPreviewFilter({.only = NS::Ed::PreviewItemRef{.name = "Wave", .index = 1}});
    frame("###preview-play");
    ASSERT_NE(timeline.Preview(), nullptr);
    EXPECT_EQ(timeline.Preview()->Frame(), 0);
    EXPECT_TRUE(timeline.PreviewFilter().IsEmpty());
    lead = PreviewActorOf(timeline, k_ProbeId);
    ASSERT_NE(lead, nullptr);
    renderer = lead->OwningScene()->GetSceneRenderer();
    EXPECT_EQ(renderer->ActiveScreenFrames(), 0);
    frame("+1F");
    frame("+1F");
    EXPECT_GT(renderer->ActiveScreenFrames(), 0);
}

TEST(EditorActionPreview, DraggingACueOnTheSharedTimelineMovesWhenItPlays)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFileWithCue());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    ImGuiWindow* panel = ImGui::FindWindowByName(NS::Ed::k_PanelActionTimeline);
    ASSERT_NE(panel, nullptr);

    const auto frame = [&](ImGuiWindow* window, const char* label, bool closePopup = false) {
        ImGui::NewFrame();
        if (closePopup)
        {
            ImGui::ClosePopupToLevel(0, true);
        }
        if (label != nullptr)
        {
            context->NavActivateId = window->GetID(label);
            context->NavActivateDownId = context->NavActivateId;
        }
        ImGui::SetNextWindowSize({650.0f, 780.0f});
        timeline.Render(editor);
        ImGui::EndFrame();
    };
    frame(panel, "##preview-entries");
    frame(panel, nullptr);
    ImGuiWindow* combo = ImGui::FindWindowByName("##Combo_00");
    ASSERT_NE(combo, nullptr);
    frame(combo, "演出  Flash");
    ASSERT_EQ(timeline.CurrentPreviewTarget().additional, (std::vector<NS::Ed::PreviewEntry>{{"Flash", 0}}));
    frame(panel, nullptr, true);
    frame(panel, nullptr);
    ImGuiWindow* bands = TimelineBandsWindow(panel);
    ASSERT_NE(bands, nullptr);
    const ImVec2 origin = bands->DC.CursorStartPos;
    constexpr float labelWidth = 170.0f;
    const float frameWidth = (bands->ContentSize.x - labelWidth) / 9.0f;
    const float x = origin.x + labelWidth + frameWidth * 1.5f;
    // 目盛り、動作の見出しと 2 項目の次が、演出の見出し
    const float y = origin.y + (ImGui::GetFrameHeight() + ImGui::GetStyle().ItemSpacing.y) * 4.0f +
        ImGui::GetFrameHeight() * 0.5f;
    ImGui::GetIO().AddMousePosEvent(x, y);
    frame(panel, nullptr);
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame(panel, nullptr);
    ImGui::GetIO().AddMousePosEvent(x + frameWidth * 3.0f, y);
    frame(panel, nullptr);
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame(panel, nullptr);
    ASSERT_EQ(timeline.CurrentPreviewTarget().additional, (std::vector<NS::Ed::PreviewEntry>{{"Flash", 3}}));
    frame(panel, "###preview-play");
    ASSERT_NE(timeline.Preview(), nullptr);
    EXPECT_EQ(timeline.Preview()->Frame(), 0);
    const NS::SceneActor* lead = PreviewActorOf(timeline, k_ProbeId);
    ASSERT_NE(lead, nullptr);
    const NS::SceneRenderer* renderer = lead->OwningScene()->GetSceneRenderer();
    EXPECT_EQ(renderer->ActiveScreenFrames(), 0);
    frame(panel, "+1F");
    EXPECT_EQ(renderer->ActiveScreenFrames(), 0);
    frame(panel, "+1F");
    EXPECT_GT(renderer->ActiveScreenFrames(), 0);
    EXPECT_LE(renderer->ActiveScreenFrames(), 6);
    frame(panel, "+1F");
    EXPECT_GT(renderer->ActiveScreenFrames(), 6);
    EXPECT_FALSE(timeline.HasUnsavedChanges());
}

TEST(EditorActionPreview, TheRulerOpensPausedAndPlayResumesFromItsFrame)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    ImGuiWindow* panel = ImGui::FindWindowByName(NS::Ed::k_PanelActionTimeline);
    ASSERT_NE(panel, nullptr);

    const auto frame = [&](const char* activate = nullptr) {
        ImGui::NewFrame();
        if (activate != nullptr)
        {
            context->NavActivateId = panel->GetID(activate);
            context->NavActivateDownId = context->NavActivateId;
        }
        ImGui::SetNextWindowSize({650.0f, 780.0f});
        timeline.Render(editor);
        ImGui::EndFrame();
    };
    frame();
    ImGuiWindow* bands = TimelineBandsWindow(panel);
    ASSERT_NE(bands, nullptr);
    constexpr float labelWidth = 170.0f;
    const float frameWidth = (bands->ContentSize.x - labelWidth) / 8.0f;
    const ImVec2 origin = bands->DC.CursorStartPos;
    ImGui::GetIO().AddMousePosEvent(origin.x + labelWidth + frameWidth * 3.5f,
                                  origin.y + ImGui::GetFrameHeight() * 0.5f);
    frame();
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, true);
    frame();
    ImGui::GetIO().AddMouseButtonEvent(ImGuiMouseButton_Left, false);
    frame();

    ASSERT_NE(timeline.Preview(), nullptr) << timeline.Status();
    const float step = NS::OS::FrameTimer::FixedDelta();
    timeline.Tick(editor, step * 2.5f);
    EXPECT_EQ(timeline.Preview()->Frame(), 3);
    frame("###preview-play");
    timeline.Tick(editor, 0.0f);
    timeline.Tick(editor, step * 2.5f);
    EXPECT_EQ(timeline.Preview()->Frame(), 5);
    frame("###preview-play");
    timeline.Tick(editor, step * 2.5f);
    EXPECT_EQ(timeline.Preview()->Frame(), 5);
    frame("-1F");
    EXPECT_EQ(timeline.Preview()->Frame(), 4);
}

TEST(EditorActionPreview, ChangingTheFilterOrThePropsRebuildsThePreviewWithoutClosingIt)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    ASSERT_TRUE(timeline.OpenPreview(editor)) << timeline.Status();
    timeline.PlayPreviewFromStart();
    timeline.Tick(editor, 0.0f);
    timeline.Tick(editor, NS::OS::FrameTimer::FixedDelta() * 5.5f);
    timeline.PausePreview();
    ASSERT_EQ(timeline.Preview()->Frame(), std::optional<int>{5});
    EXPECT_GT(timeline.Preview()->Scene()->GetSceneRenderer()->ActiveScreenFrames(), 0);

    // 画面の光の事象を切ると、閉じずに同じフレームまで作り直し、光は出ていない
    NS::Ed::PreviewItemFilter filter;
    filter.off = {NS::Ed::PreviewItemRef{.name = "Wave", .index = 0}};
    timeline.SetPreviewFilter(filter);
    EXPECT_EQ(timeline.PreviewFilter().off.size(), 1u);
    ASSERT_NE(timeline.Preview(), nullptr) << "切り替えても下見は閉じない";
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{5});
    EXPECT_EQ(timeline.Preview()->Scene()->GetSceneRenderer()->ActiveScreenFrames(), 0);

    // プレビュー用の対象を足すと、閉じずに同じフレームまで作り直し、プレビュー用シーンにだけ 1 体増える
    NS::Ed::PreviewProp prop;
    prop.actorFile = "PreviewMovingBoxActor";
    prop.offset = NS::Vector3{0.0f, 0.0f, 4.0f};
    EXPECT_FALSE(timeline.HasUnsavedChanges());
    timeline.SetPreviewProps({prop});
    EXPECT_TRUE(timeline.HasUnsavedChanges());
    ASSERT_EQ(timeline.PreviewProps().size(), 1u);
    ASSERT_NE(timeline.Preview(), nullptr) << "仮の物を直しても下見は閉じない";
    EXPECT_EQ(timeline.Preview()->Frame(), std::optional<int>{5});
    EXPECT_EQ(timeline.Preview()->Scene()->Actors().ActorCount(), edit.Actors().ActorCount() + 1);

    // 閉じている間に直したプレビュー用の対象は、次に開いたプレビューに渡る
    timeline.ClosePreview();
    timeline.SetPreviewProps({prop, prop});
    EXPECT_EQ(timeline.Preview(), nullptr);
    ASSERT_TRUE(timeline.OpenPreview(editor)) << timeline.Status();
    EXPECT_EQ(timeline.Preview()->Scene()->Actors().ActorCount(), edit.Actors().ActorCount() + 2);
    timeline.ClosePreview();
}

TEST(EditorActionPreview, EnteringPlayClosesThePreview)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    ASSERT_TRUE(timeline.OpenPreview(editor)) << timeline.Status();
    editor.EnterPlay();
    timeline.Tick(editor, 0.0f);
    EXPECT_EQ(timeline.Preview(), nullptr);
    EXPECT_FALSE(timeline.OpenPreview(editor)) << "プレイ中は開けない";
    editor.EnterEdit();
}

TEST(EditorActionPreview, PlayingFromThePanelChangesTheGameViewPixels)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    NS::OS::Window window(NS::OS::WindowDesc{.title = "パネルからの下見の試し", .size = {160, 90}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets(NS::OS::FileSystem::ContentRoot());
    const NS::AssetManagerScope useAssets{assets};
    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    // 主役は止まるので、絵の変化は主役でない動く立方体で見る
    NS::Scene edit;
    PlaceEditScene(edit);
    const PreviewProbeActor* probe = SpawnFromActorFile<PreviewProbeActor>(edit, k_ProbeName);
    ASSERT_NE(probe, nullptr);
    NS::Ed::EditorController editor(edit);
    NS::Ed::GameViewPanel game;
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment(
        {.makeScene = &MakeEmptyScene, .captureScene = [&edit] { return edit.ToJson(); }, .device = &device});
    OpenActorFileOf(editor, timeline, probe->Id(), k_ProbeName);

    const auto show = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
        ImGui::SetNextWindowSize(ImVec2{320.0f, 200.0f});
        game.Render(editor);
    };
    // EditorLayer::OnRender と同じ順
    const auto renderPreview = [&] {
        NS::Ed::TimelinePreview* preview = timeline.Preview();
        const auto view = game.PreviewView();
        return preview != nullptr && view && preview->RenderView(*view);
    };
    show();
    ImGui::EndFrame();
    const std::optional<NS::SceneView> view = game.CollectView(editor);
    ASSERT_TRUE(view.has_value());
    show();
    device.BeginFrame();
    EXPECT_FALSE(renderPreview()) << "下見を開く前は描かない";
    ASSERT_TRUE(timeline.OpenPreview(editor)) << timeline.Status();
    ASSERT_TRUE(renderPreview());
    const std::vector<NS::uint8> first = ReadPixels(*view->target);
    ASSERT_FALSE(first.empty());
    timeline.PlayPreviewFromStart();
    timeline.Tick(editor, 0.0f);
    timeline.Tick(editor, NS::OS::FrameTimer::FixedDelta() * 15.5f);
    ASSERT_TRUE(renderPreview());
    EXPECT_NE(first, ReadPixels(*view->target));
    ImGui::EndFrame();
    timeline.ClosePreview();
    EXPECT_FALSE(renderPreview());
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}

TEST(EditorActionPreview, PlayingTheShippedDashMovesThePlayerAndDrawsBothViews)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1200.0f, 800.0f}), &ImGui::DestroyContext);
    NS::OS::Window window(NS::OS::WindowDesc{.title = "タイムラインの下見", .size = {160, 90}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets(NS::OS::FileSystem::ContentRoot());
    const NS::AssetManagerScope useAssets{assets};
    GameScene edit;
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "ApricotPlayer", k_ProbeId, {});
    edit.ResetFromJson(std::move(doc));
    ASSERT_NE(PlaceViewCamera(edit, {0.0f, 1.0f, -5.0f}, {}), nullptr);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment({
        .makeScene = [] { return std::make_unique<GameScene>(); },
        .captureScene = [&edit] { return edit.ToJson(); },
        .device = &device,
        .propsDirectory = NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Previews"),
    });
    OpenActorFileOf(editor, timeline, k_ProbeId, "PlayerActor");
    ASSERT_EQ(timeline.CurrentPreviewTarget().name, "AirDash");
    ASSERT_FALSE(timeline.PreviewProps().empty());

    ImGuiWindow* panel = ImGui::FindWindowByName(NS::Ed::k_PanelActionTimeline);
    ASSERT_NE(panel, nullptr);
    ImGui::NewFrame();
    context->NavActivateId = panel->GetID("###preview-play");
    context->NavActivateDownId = context->NavActivateId;
    ImGui::SetNextWindowSize({1000.0f, 780.0f});
    device.BeginFrame();
    timeline.Render(editor);
    ImGui::EndFrame();

    const auto* lead = NS::Cast<PlayerActor>(PreviewActorOf(timeline, k_ProbeId));
    ASSERT_NE(lead, nullptr) << timeline.Status();
    ASSERT_TRUE(lead->IsAirDashing());
    ASSERT_NE(lead->GetEffect(), nullptr);
    EXPECT_FALSE(lead->GetEffect()->Records().empty());
    const NS::Vector3 first = lead->Transform().Position();
    NS::Ed::SceneViewPanel sceneView;
    NS::Ed::GameViewPanel gameView;
    ImGui::NewFrame();
    ImGui::SetNextWindowPos({0.0f, 0.0f});
    ImGui::SetNextWindowSize({320.0f, 200.0f});
    sceneView.Render(editor, true);
    ImGui::SetNextWindowPos({340.0f, 0.0f});
    ImGui::SetNextWindowSize({320.0f, 200.0f});
    gameView.Render(editor);
    ImGui::EndFrame();
    ASSERT_TRUE(sceneView.CollectView(editor));
    ASSERT_TRUE(gameView.CollectView(editor));

    timeline.StepPreviewFrame();
    ASSERT_EQ(timeline.Preview()->Frame(), 1);
    EXPECT_GT((lead->Transform().Position() - first).Length(), 0.0f);
    const auto sceneTarget = sceneView.PreviewView(editor);
    const auto gameTarget = gameView.PreviewView();
    ASSERT_TRUE(sceneTarget);
    ASSERT_TRUE(gameTarget);
    ASSERT_NE(sceneTarget->target, gameTarget->target);
    EXPECT_TRUE(timeline.Preview()->RenderViews({*sceneTarget, *gameTarget}));
    EXPECT_EQ(timeline.Preview()->Scene()->GetSceneRenderer()->ViewConstantsSentCount(), 2u);
    EXPECT_EQ(timeline.Preview()->Frame(), 1);
    EXPECT_EQ(edit.Actors().FindByActorId(k_ProbeId)->Transform().Position(), NS::Vector3{});
    device.BindBackbuffer();
}

TEST(EditorActionPreview, JumpWalkAndRunUseThePlayerMovementInThePreviewCopy)
{
    nlohmann::json doc = NS::MakeSceneJson();
    AddActorJson(doc, "ApricotPlayer", k_ProbeId, {0.0f, 1.15f, 0.0f});
    AddActorJson(doc, "MapPartsActor", k_ProbeId + 1, {0.0f, -0.5f, 0.0f}, {20.0f, 1.0f, 20.0f});

    for (const std::string_view name : {"Jump", "Walk", "Run"})
    {
        SCOPED_TRACE(name);
        NS::Ed::ActionPreviewRun run;
        run.Open({
            .makeScene = [] { return std::make_unique<GameScene>(); },
            .sceneJson = doc,
            .range = {0, 30},
            .leadActorId = k_ProbeId,
            .target = {.name = std::string{name}},
            .inputs = ShippedPlayerInputs(),
        });
        NS::Scene* scene = run.Seek(0);
        ASSERT_NE(scene, nullptr) << run.Error();
        const auto* lead = NS::Cast<PlayerActor>(scene->Actors().FindByActorId(k_ProbeId));
        ASSERT_NE(lead, nullptr);
        const NS::Vector3 first = lead->Transform().Position();
        if (name == "Jump")
        {
            EXPECT_GT(lead->CharaCtrl().VerticalVelocity(), 0.0f);
            EXPECT_EQ(lead->ActorActionSubObj()->CurrentName(), "Jump");
        }
        ASSERT_EQ(run.Seek(8), scene);
        const NS::Vector3 next = lead->Transform().Position();
        EXPECT_GT(name == "Jump" ? next.y - first.y : next.z - first.z, 0.01f);
        scene = run.Seek(0);
        ASSERT_NE(scene, nullptr);
        EXPECT_EQ(scene->Actors().FindByActorId(k_ProbeId)->Transform().Position(), first);
    }
}

namespace
{
    struct PreviewTempDirectory
    {
        explicit PreviewTempDirectory(const char* name)
            : path(std::filesystem::temp_directory_path() / "ns_action_preview_test" / name)
        {
            std::filesystem::remove_all(path);
            std::filesystem::create_directories(path);
        }
        ~PreviewTempDirectory()
        {
            std::error_code ignored;
            std::filesystem::remove_all(path, ignored);
        }
        std::filesystem::path path;
    };

    std::vector<NS::Ed::PreviewProp> TwoProps()
    {
        NS::Ed::PreviewProp wall;
        wall.actorFile = "PreviewMovingBoxActor";
        wall.offset = NS::Vector3{0.0f, 1.0f, 6.0f};
        wall.rotationDegrees = NS::Vector3{0.0f, 90.0f, 0.0f};
        wall.scale = NS::Vector3{4.0f, 3.0f, 0.5f};
        NS::Ed::PreviewProp floor;
        floor.actorFile = "PreviewMovingBoxActor";
        floor.offset = NS::Vector3{0.0f, -1.0f, 0.0f};
        return {wall, floor};
    }

    std::vector<NS::Ed::PreviewInput> TwoInputs()
    {
        NS::Ed::PreviewInput jump;
        jump.action = "Jump";
        jump.waitForGround = true;
        jump.steps = {NS::Ed::PreviewInputStep{.from = 0, .to = std::nullopt, .button = NS::OS::GamepadButton::A}};
        NS::Ed::PreviewInput dash;
        dash.action = "AirDash";
        dash.steps = {NS::Ed::PreviewInputStep{.from = 0,
                                               .to = 0,
                                               .button = NS::OS::GamepadButton::X,
                                               .leftStick = NS::OS::Stick{0.0f, 1.0f}}};
        return {jump, dash};
    }
}

TEST(EditorActionPreviewProps, APropIsAddedAtTheOffsetFromTheLeadActor)
{
    nlohmann::json scene = NS::MakeSceneJson();
    AddActorJson(scene, "MapPartsActor", 1, NS::Vector3{10.0f, 0.0f, 0.0f});
    AddActorJson(scene, "MapPartsActor", 2, NS::Vector3{1.0f, 2.0f, 3.0f});
    NS::ActorJsonSubObjs(NS::SceneJsonActors(scene)[1])["Transform"]["親"] = NS::MakeRefValue(NS::ActorRef{1});
    NS::Ed::PreviewProp prop;
    prop.actorFile = "MapPartsActor";
    prop.offset = NS::Vector3{0.0f, 0.0f, 4.0f};
    prop.scale = NS::Vector3{2.0f, 3.0f, 1.0f};
    const std::vector<NS::Ed::PreviewProp> props{prop};

    NS::Ed::ActionPreviewSource source;
    source.makeScene = &MakeEmptyScene;
    source.sceneJson = scene;
    source.range = NS::Ed::TimelineFrameRange{0, 10};
    source.leadActorId = 2;
    source.props = props;
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));
    NS::Scene* preview = run.Seek(0);
    ASSERT_NE(preview, nullptr) << run.Error();
    EXPECT_EQ(preview->Actors().ActorCount(), 3u);
    const NS::SceneActor* placed = preview->Actors().FindByActorId(NS::NextFreeActorId(scene));
    ASSERT_NE(placed, nullptr);
    EXPECT_EQ(placed->ActorFileName(), "MapPartsActor");
    EXPECT_EQ(placed->Transform().Position(), (NS::Vector3{11.0f, 2.0f, 7.0f}));
    EXPECT_FLOAT_EQ(placed->Transform().Scale().y, 3.0f);
    EXPECT_EQ(NS::SceneJsonActors(scene).size(), 2u);
}

TEST(EditorActionPreviewProps, PropsAreRefusedWithAReasonWhenTheLeadActorIsMissing)
{
    nlohmann::json scene = NS::MakeSceneJson();
    AddActorJson(scene, "PreviewMovingBoxActor", 2, NS::Vector3{});
    NS::Ed::PreviewProp prop;
    prop.actorFile = "PreviewMovingBoxActor";
    const std::vector<NS::Ed::PreviewProp> props{prop};
    NS::Ed::ActionPreviewSource source;
    source.makeScene = &MakeEmptyScene;
    source.sceneJson = scene;
    source.range = NS::Ed::TimelineFrameRange{0, 10};
    source.leadActorId = 99;
    source.props = props;
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));
    EXPECT_EQ(run.Seek(0), nullptr);
    EXPECT_FALSE(run.Error().empty());
}

TEST(EditorActionPreviewProps, PropsAndInputsSurviveTheFileAndBrokenFilesAreRefused)
{
    const PreviewTempDirectory directory("props");
    const std::string path = NS::Ed::PreviewFilePath(directory.path.string(), "PlayerActor");
    EXPECT_NE(path.find("PlayerActor.preview.json"), std::string::npos);
    const NS::Ed::PreviewFile file{.props = TwoProps(), .inputs = TwoInputs()};
    ASSERT_TRUE(NS::Ed::SavePreviewFile(path, file));
    std::string error;
    const std::optional<NS::Ed::PreviewFile> read = NS::Ed::LoadPreviewFile(path, error);
    ASSERT_TRUE(read.has_value()) << error;
    ASSERT_EQ(read->props.size(), 2u);
    EXPECT_EQ(read->props[0].actorFile, "PreviewMovingBoxActor");
    EXPECT_FLOAT_EQ(read->props[0].offset.z, 6.0f);
    EXPECT_FLOAT_EQ(read->props[0].rotationDegrees.y, 90.0f);
    EXPECT_FLOAT_EQ(read->props[0].scale.x, 4.0f);
    ASSERT_EQ(read->inputs.size(), 2u);
    EXPECT_EQ(read->inputs[0].action, "Jump");
    EXPECT_TRUE(read->inputs[0].waitForGround);
    EXPECT_TRUE(read->inputs[0].startsAction);
    ASSERT_EQ(read->inputs[0].steps.size(), 1u);
    EXPECT_FALSE(read->inputs[0].steps[0].to.has_value());
    EXPECT_EQ(read->inputs[0].steps[0].button, NS::OS::GamepadButton::A);
    EXPECT_FALSE(read->inputs[0].steps[0].leftStick.has_value());
    EXPECT_FALSE(read->inputs[1].waitForGround);
    ASSERT_EQ(read->inputs[1].steps.size(), 1u);
    EXPECT_EQ(read->inputs[1].steps[0].to, std::optional<int>{0});
    ASSERT_TRUE(read->inputs[1].steps[0].leftStick.has_value());
    EXPECT_FLOAT_EQ(read->inputs[1].steps[0].leftStick->y, 1.0f);
    EXPECT_EQ(NS::Ed::PreviewFileToJson(*read), NS::Ed::PreviewFileToJson(file));

    // 入力の無い前の形のファイルは、入力が空として読める
    nlohmann::json propsOnly = NS::Ed::PreviewFileToJson(file);
    propsOnly.erase("inputs");
    const std::optional<NS::Ed::PreviewFile> old = NS::Ed::PreviewFileFromJson(propsOnly, error);
    ASSERT_TRUE(old.has_value()) << error;
    EXPECT_TRUE(old->inputs.empty());

    const std::string broken = "{ これは JSON でない";
    ASSERT_TRUE(NS::OS::FileSystem::WriteAllBytes(path, std::as_bytes(std::span{broken.data(), broken.size()})));
    EXPECT_FALSE(NS::Ed::LoadPreviewFile(path, error).has_value());
    EXPECT_FALSE(error.empty());

    const auto isRefused = [&file](const std::function<void(nlohmann::json&)>& change) {
        nlohmann::json json = NS::Ed::PreviewFileToJson(file);
        change(json);
        std::string reason;
        return !NS::Ed::PreviewFileFromJson(json, reason).has_value() && !reason.empty();
    };
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["props"][0]["actor"] = ""; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["props"][1] = 3; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["props"][0]["offset"] = nlohmann::json::array({1.0, 2.0}); }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["props"] = "無い"; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json = nlohmann::json::array(); }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"] = "無い"; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["action"] = ""; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][1]["action"] = "Jump"; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["waitForGround"] = 1; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["steps"] = nlohmann::json::array(); }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["steps"][0]["from"] = -1; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["steps"][0]["from"] = 0.5; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) {
        json["inputs"][1]["steps"][0]["from"] = 2;
        json["inputs"][1]["steps"][0]["to"] = 1;
    }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["steps"][0]["button"] = "Count"; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["steps"][0]["button"] = "Jump"; }));
    EXPECT_TRUE(isRefused([](nlohmann::json& json) { json["inputs"][0]["steps"][0].erase("button"); }));
    EXPECT_TRUE(isRefused(
        [](nlohmann::json& json) { json["inputs"][1]["steps"][0]["leftStick"] = nlohmann::json::array({0.0, 2.0}); }));
    EXPECT_TRUE(isRefused(
        [](nlohmann::json& json) { json["inputs"][1]["steps"][0]["leftStick"] = nlohmann::json::array({0.0}); }));
}

// 仮の物だけを直して保存しても、ファイルの入力は消えない
TEST(EditorActionPreviewProps, SavingPropsKeepsTheInputs)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const PreviewTempDirectory directory("inputs");
    const std::string folder = (directory.path / "previews").string();
    ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(folder));
    const std::string path = NS::Ed::PreviewFilePath(folder, k_ProbeName);
    ASSERT_TRUE(NS::Ed::SavePreviewFile(path, NS::Ed::PreviewFile{.props = {}, .inputs = TwoInputs()}));

    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment({.makeScene = &MakeEmptyScene,
                                    .captureScene = [&edit] { return edit.ToJson(); },
                                    .propsDirectory = folder});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    timeline.SetPreviewProps(TwoProps());
    ASSERT_TRUE(timeline.SaveAll());

    std::string error;
    const std::optional<NS::Ed::PreviewFile> read = NS::Ed::LoadPreviewFile(path, error);
    ASSERT_TRUE(read.has_value()) << error;
    EXPECT_EQ(read->props.size(), 2u);
    EXPECT_EQ(NS::Ed::PreviewFileToJson(*read)["inputs"],
              NS::Ed::PreviewFileToJson(NS::Ed::PreviewFile{.props = {}, .inputs = TwoInputs()})["inputs"]);
}

// パネルが読んだ後にファイルの押し方を手で書き換えても、仮の物の保存は手で書いた押し方を残す
TEST(EditorActionPreviewProps, SavingPropsKeepsInputsEditedByHandAfterOpening)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const PreviewTempDirectory directory("hand");
    const std::string folder = (directory.path / "previews").string();
    ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(folder));
    const std::string path = NS::Ed::PreviewFilePath(folder, k_ProbeName);
    ASSERT_TRUE(NS::Ed::SavePreviewFile(path, NS::Ed::PreviewFile{.props = {}, .inputs = TwoInputs()}));

    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment({.makeScene = &MakeEmptyScene,
                                    .captureScene = [&edit] { return edit.ToJson(); },
                                    .propsDirectory = folder});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);

    std::vector<NS::Ed::PreviewInput> edited = TwoInputs();
    edited[0].steps[0].to = 5;
    ASSERT_TRUE(NS::Ed::SavePreviewFile(path, NS::Ed::PreviewFile{.props = {}, .inputs = edited}));
    timeline.SetPreviewProps(TwoProps());
    ASSERT_TRUE(timeline.SaveAll());

    std::string error;
    const std::optional<NS::Ed::PreviewFile> read = NS::Ed::LoadPreviewFile(path, error);
    ASSERT_TRUE(read.has_value()) << error;
    EXPECT_EQ(read->props.size(), 2u);
    ASSERT_FALSE(read->inputs.empty());
    EXPECT_EQ(read->inputs[0].steps[0].to, std::optional<int>{5});
}

// 壊れたファイルは、読めるまで仮の物を直させずに上書きしない。手で直した後は読み直し、ファイルの仮の物を残す
TEST(EditorActionPreviewProps, ABrokenFileIsReadAgainBeforeItsPropsAreEdited)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const PreviewTempDirectory directory("broken");
    const std::string folder = (directory.path / "previews").string();
    ASSERT_TRUE(NS::OS::FileSystem::CreateDirectories(folder));
    const std::string path = NS::Ed::PreviewFilePath(folder, k_ProbeName);
    const std::string broken = R"({"props": [], "inputs": [{"action": "Jump", "steps": [{"from": 0, "button": "Z"}]}]})";
    ASSERT_TRUE(NS::OS::FileSystem::WriteAllBytes(path, std::as_bytes(std::span{broken.data(), broken.size()})));

    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::ActionTimelinePanel timeline;
    timeline.SetPreviewEnvironment({.makeScene = &MakeEmptyScene,
                                    .captureScene = [&edit] { return edit.ToJson(); },
                                    .propsDirectory = folder});
    OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
    NS::Ed::PreviewProp added;
    added.actorFile = "MapPartsActor";
    timeline.SetPreviewProps({added});
    EXPECT_TRUE(timeline.PreviewProps().empty());
    EXPECT_FALSE(timeline.HasUnsavedChanges());
    ASSERT_TRUE(timeline.SaveAll());
    EXPECT_EQ(NS::OS::FileSystem::ReadAllText(path), std::optional<std::string>{broken});

    // 手で直したファイルには仮の物が 2 つある。空に見えていた並びに足した 1 つで消さない
    ASSERT_TRUE(NS::Ed::SavePreviewFile(path, NS::Ed::PreviewFile{.props = TwoProps(), .inputs = TwoInputs()}));
    timeline.SetPreviewProps({added});
    ASSERT_EQ(timeline.PreviewProps().size(), 2u);
    EXPECT_FALSE(timeline.HasUnsavedChanges());

    std::vector<NS::Ed::PreviewProp> next = timeline.PreviewProps();
    next.push_back(added);
    timeline.SetPreviewProps(next);
    ASSERT_TRUE(timeline.SaveAll()) << timeline.Status();
    std::string error;
    const std::optional<NS::Ed::PreviewFile> read = NS::Ed::LoadPreviewFile(path, error);
    ASSERT_TRUE(read.has_value()) << error;
    EXPECT_EQ(read->props.size(), 3u);
    EXPECT_EQ(read->inputs.size(), 2u);
}

TEST(EditorActionPreviewProps, AFailedSaveKeepsThePropsUnsaved)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    const PreviewTempDirectory directory("panel");
    // ファイルの下にはフォルダを作れないので、ここへは書けない
    const std::string blocker = (directory.path / "blocker").string();
    ASSERT_TRUE(NS::OS::FileSystem::WriteAllBytes(blocker, {}));
    const std::string unwritable = (directory.path / "blocker" / "previews").string();
    const std::string writable = (directory.path / "previews").string();
    EXPECT_FALSE(NS::Ed::SavePreviewFile(NS::Ed::PreviewFilePath(unwritable, k_ProbeName),
                                         NS::Ed::PreviewFile{.props = TwoProps(), .inputs = {}}));

    const ScopedActorFile scoped(k_ProbeName, ProbeActorFile());
    NS::Scene edit;
    PlaceProbeScene(edit);
    NS::Ed::EditorController editor(edit);
    {
        NS::Ed::ActionTimelinePanel timeline;
        timeline.SetPreviewEnvironment({.makeScene = &MakeEmptyScene,
                                        .captureScene = [&edit] { return edit.ToJson(); },
                                        .propsDirectory = unwritable});
        OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
        EXPECT_FALSE(timeline.HasUnsavedChanges());
        timeline.SetPreviewProps(TwoProps());
        EXPECT_TRUE(timeline.HasUnsavedChanges());
        EXPECT_FALSE(timeline.SaveAll());
        EXPECT_TRUE(timeline.HasUnsavedChanges()) << "書けなかった仮の物は未保存のまま残る";
    }
    {
        NS::Ed::ActionTimelinePanel timeline;
        timeline.SetPreviewEnvironment({.makeScene = &MakeEmptyScene,
                                        .captureScene = [&edit] { return edit.ToJson(); },
                                        .propsDirectory = writable});
        OpenActorFileOf(editor, timeline, k_ProbeId, k_ProbeName);
        timeline.SetPreviewProps(TwoProps());
        ASSERT_TRUE(timeline.SaveAll());
        EXPECT_FALSE(timeline.HasUnsavedChanges());
    }
    NS::Ed::ActionTimelinePanel reopened;
    reopened.SetPreviewEnvironment({.makeScene = &MakeEmptyScene,
                                    .captureScene = [&edit] { return edit.ToJson(); },
                                    .propsDirectory = writable});
    OpenActorFileOf(editor, reopened, k_ProbeId, k_ProbeName);
    ASSERT_EQ(reopened.PreviewProps().size(), 2u);
    EXPECT_FLOAT_EQ(reopened.PreviewProps()[0].offset.z, 6.0f);
    EXPECT_FALSE(reopened.HasUnsavedChanges());
}

TEST(EditorActionPreviewProps, TheShippedPlayerPreviewFileIsReadable)
{
    const std::string path = NS::Ed::PreviewFilePath(
        NS::OS::FileSystem::Combine(NS::OS::FileSystem::ContentRoot(), "Assets/Previews"), "PlayerActor");
    std::string error;
    const std::optional<NS::Ed::PreviewFile> file = NS::Ed::LoadPreviewFile(path, error);
    ASSERT_TRUE(file.has_value()) << error;
    ASSERT_EQ(file->props.size(), 1u);
    EXPECT_NE(NS::ActorFileLibrary::Get().Find(file->props[0].actorFile), nullptr);
    std::vector<std::string> actions;
    for (const NS::Ed::PreviewInput& input : file->inputs)
    {
        actions.push_back(input.action);
    }
    EXPECT_EQ(actions, (std::vector<std::string>{"Jump", "AirDash", "Walk", "Run"}));
}

TEST(EditorActionPreview, GameViewShowsThePreviewFrame)
{
    const std::unique_ptr<ImGuiContext, decltype(&ImGui::DestroyContext)> context(
        CreateHeadlessImGui(ImVec2{1000.0f, 800.0f}), &ImGui::DestroyContext);
    NS::OS::Window window(NS::OS::WindowDesc{.title = "Game ビューの下見の試し", .size = {160, 90}, .visible = false});
    NS::Gfx::D3DDevice device(NS::Gfx::D3DDeviceDesc{}, window);
    ASSERT_TRUE(device.IsValid());
    NS::AssetManager assets(NS::OS::FileSystem::ContentRoot());
    const NS::AssetManagerScope useAssets{assets};
    NS::Scene edit;
    PlaceEditScene(edit);
    NS::Ed::EditorController editor(edit);
    NS::Ed::GameViewPanel game;
    NS::Ed::ActionPreviewSource source = SourceOf(edit, 60);
    source.device = &device;
    NS::Ed::ActionPreviewRun run;
    run.Open(std::move(source));

    const auto show = [&] {
        ImGui::NewFrame();
        ImGui::SetNextWindowPos(ImVec2{0.0f, 0.0f});
        ImGui::SetNextWindowSize(ImVec2{320.0f, 200.0f});
        game.Render(editor);
    };
    show();
    ImGui::EndFrame();
    const std::optional<NS::SceneView> view = game.CollectView(editor);
    ASSERT_TRUE(view.has_value());
    ASSERT_TRUE(view->target->IsValid());
    show();
    device.BeginFrame();
    ASSERT_NE(run.Seek(0), nullptr);
    const auto target = game.PreviewView();
    ASSERT_TRUE(target);
    EXPECT_TRUE(run.Preview().RenderView(*target));
    const std::vector<NS::uint8> first = ReadPixels(*view->target);
    ASSERT_FALSE(first.empty());
    ASSERT_NE(run.Seek(15), nullptr);
    EXPECT_TRUE(run.Preview().RenderView(*target));
    EXPECT_NE(first, ReadPixels(*view->target));
    ImGui::EndFrame();

    game.ResetVisibility();
    EXPECT_FALSE(game.PreviewView());
    run.Close();
    device.SetSceneTarget(nullptr);
    device.BindBackbuffer();
}
