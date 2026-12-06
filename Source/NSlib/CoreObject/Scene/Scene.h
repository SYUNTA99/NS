#pragma once

#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/ActorInitInfo.h"
#include "NSlib/CoreObject/ActorList.h"
#include "NSlib/CoreObject/Scene/SceneCamera.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/CoreObject/System/CameraManager.h"
#include "NSlib/CoreObject/System/MusicDirector.h"
#include "NSlib/CoreObject/System/PadRumbleDirector.h"
#include "NSlib/CoreObject/System/SceneRenderer.h"
#include "NSlib/CoreObject/System/UIDirector.h"
#include "NSlib/Gfx/Render/ScreenFade.h"
#include "NSlib/Phys/PhysicsSystem.h"

#include "NSlib/Core/Types.h"
#include <cstddef>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace NS
{
    namespace Gfx
    {
        class EffectSystem;
    }
}

namespace NS
{
    namespace Audio
    {
        class AudioDevice;
    }
}

namespace NS
{
    class AssetManager;
    class Object;
    class UIActor;

    //! アクターと共有システムを所有し、固定更新と描画を行うシーン
    class Scene : public NonCopyable
    {
    public:
        Scene();
        virtual ~Scene();

        void StartPlay();

        [[nodiscard]] virtual const void* Kind() const noexcept { return nullptr; }

        void OnRender();

        [[nodiscard]] SceneRenderer* GetSceneRenderer() const noexcept;

        [[nodiscard]] CameraManager* GetCameraManager() const noexcept;

        [[nodiscard]] SceneCamera* MainCamera() noexcept;

        [[nodiscard]] Gfx::EffectSystem* GetEffectSystem() const noexcept;

        //! シーン全体の暗転
        [[nodiscard]] Gfx::ScreenFade& Fade() noexcept { return m_fade; }
        [[nodiscard]] const Gfx::ScreenFade& Fade() const noexcept { return m_fade; }

        [[nodiscard]] UIDirector& UI() noexcept { return m_ui; }
        [[nodiscard]] const UIDirector& UI() const noexcept { return m_ui; }


        [[nodiscard]] PadRumbleDirector& PadRumble() noexcept { return m_padRumble; }
        [[nodiscard]] const PadRumbleDirector& PadRumble() const noexcept { return m_padRumble; }

        [[nodiscard]] MusicDirector& Music() noexcept { return m_music; }
        [[nodiscard]] const MusicDirector& Music() const noexcept { return m_music; }

        [[nodiscard]] Phys::PhysicsSystem& Physics() noexcept { return m_physics; }
        [[nodiscard]] const Phys::PhysicsSystem& Physics() const noexcept { return m_physics; }

        void SetAudioDevice(Audio::AudioDevice* device) noexcept;
        [[nodiscard]] Audio::AudioDevice* GetAudioDevice() const noexcept { return m_audioDevice; }
        [[nodiscard]] Audio::SoundSystem* GetSoundSystem() noexcept;

        [[nodiscard]] const std::string& SkyboxPath() const noexcept { return m_environment.skybox; }

        [[nodiscard]] const SceneEnvironment& Environment() const noexcept { return m_environment; }
        void SetEnvironment(const SceneEnvironment& environment) noexcept;

        [[nodiscard]] ActorList& Actors() noexcept { return m_actors; }
        [[nodiscard]] const ActorList& Actors() const noexcept { return m_actors; }

        void ResetFromJson(nlohmann::json scene);

        [[nodiscard]] nlohmann::json ToJson() const;

        void SetSimulationEnabled(bool enabled) noexcept;
        [[nodiscard]] bool IsSimulationEnabled() const noexcept { return m_simulationEnabled; }

        void SetSimulationPaused(bool paused) noexcept { m_simulationPaused = paused; }
        [[nodiscard]] bool IsSimulationPaused() const noexcept { return m_simulationPaused; }

        void StepSimulation() noexcept;

        void RequestStopScene(const SceneActor* mover, int steps) noexcept;
        void CancelStopScene() noexcept;
        [[nodiscard]] bool IsSceneStopped() const noexcept { return m_stopSceneSteps > 0; }
        [[nodiscard]] bool IsStopSceneMover(const SceneActor* actor) const noexcept;
        [[nodiscard]] bool IsStopSceneRequester(const SceneActor* actor) const noexcept;

        //! 描く補間の割合 0〜1
        [[nodiscard]] float RenderAlpha(float frameAlpha) const noexcept;

        //! SpawnFromJson と ApplyFromJson に渡すと、並びの末尾へ入れる
        static constexpr std::size_t SPAWN_AT_END = std::numeric_limits<std::size_t>::max();

        SceneActor* SpawnFromJson(const nlohmann::json& actorJson, std::size_t index = SPAWN_AT_END);

        SceneActor* ApplyFromJson(const nlohmann::json& actorJson,
                                  std::unique_ptr<SceneActor>* replaced,
                                  std::size_t spawnIndex = SPAWN_AT_END);

        void RemoveActor(uint32 objectId);

        //! アクターを 1 体、解放せずにシーンから外して返す
        [[nodiscard]] DetachedActor DetachActor(uint32 objectId);

        SceneActor* ReattachActor(DetachedActor detached);

        void OnUpdate();

        void OnShutdown();

    protected:
        virtual void OnStartPlay() {}
        virtual void OnStopPlay() {}

        //! 普段のフレームの、アクター全部と物理の後に 1 回呼ぶ
        virtual void OnSceneUpdate() {}

        //! 普段のフレームとシーンが止まっているフレームの両方で、アクターの PrepareRender の後に 1 回呼ぶ
        virtual void OnSceneVisualUpdate() {}
        virtual void ClearViewEffects() {}

    private:

        void StepWorld();
        void StepStopped();
        void StepView();
        void StepViewStopped();

        void ClearEffects() noexcept;

        void RebuildSceneFrom(const nlohmann::json& scene);

        //! シーンに 1 つの物・暗転・アクター・エフェクト・開発用の図形を捨てる
        void ClearWorld();

        [[nodiscard]] std::unique_ptr<SceneActor> BuildOrKeepUnresolved(const nlohmann::json& actorJson);

        SceneActor* RebuildActorFromJson(const nlohmann::json& snapshot, std::unique_ptr<SceneActor>* replaced);

        void StartSpawned(SceneActor* obj);

        void ApplyStopSceneRequest() noexcept;

        // 描く物は所有者の OnEndPlay で外れるので、アクターより先に宣言して後に破棄する
        SceneRenderer m_sceneRenderer;
        Audio::AudioDevice* m_audioDevice = nullptr;
        // アクターが外れる時にループの音を止めるので、アクターより先に宣言して後に破棄する
        Audio::SoundSystem m_sounds;
        Gfx::ScreenFade m_fade;
        // アクターが持つ画面は破棄で自分を外すので、アクターより先に宣言して後に破棄する
        UIDirector m_ui;
        // 白い光の濃さを m_sceneRenderer へ書くので、m_sceneRenderer より後に宣言する
        PadRumbleDirector m_padRumble;
        MusicDirector m_music;

        Phys::PhysicsSystem m_physics;
        SceneEnvironment m_environment;

        SceneCamera m_mainCamera;
        // 仮想カメラは所有者の OnEndPlay で外れるので、アクターより先に宣言して後に破棄する
        CameraManager m_cameraManager;
        ActorList m_actors;
        // .actor が見つからず作らなかったアクターの JSON
        std::vector<nlohmann::json> m_unresolvedActors;

        bool m_playing = false;
        bool m_simulationEnabled = true;
        bool m_simulationPaused = false;
        int32 m_simulationStepFrames = 0;
        int m_stopSceneSteps = 0;
        const SceneActor* m_stopSceneMover = nullptr;
        uint32 m_stopSceneMoverId = NO_ACTOR_ID;
        bool m_stopSceneRequested = false;
        int m_requestedStopSceneSteps = 0;
        const SceneActor* m_stopSceneRequester = nullptr;
        uint32 m_stopSceneRequesterId = NO_ACTOR_ID;
    };

    //! scene が派生 T ならその T、違うか nullptr なら nullptr
    template <class T> [[nodiscard]] T* SceneCast(Scene* scene) noexcept
    {
        if (scene == nullptr || scene->Kind() != T::StaticKind())
        {
            return nullptr;
        }
        return static_cast<T*>(scene);
    }

    template <class T> [[nodiscard]] const T* SceneCast(const Scene* scene) noexcept
    {
        if (scene == nullptr || scene->Kind() != T::StaticKind())
        {
            return nullptr;
        }
        return static_cast<const T*>(scene);
    }
}
