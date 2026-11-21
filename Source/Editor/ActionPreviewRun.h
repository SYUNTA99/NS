#pragma once

#include "Editor/ActionPreview.h"
#include "Editor/Timeline.h"
#include "Editor/TimelinePreview.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class Scene;
    class SceneActor;
    namespace Gfx
    {
        class D3DDevice;
    }
    namespace Audio
    {
        class AudioDevice;
    }
} // namespace NS

namespace NS
{
    namespace Ed
    {
        struct PreviewEntry
        {
            std::string name;
            int start = 0;

            [[nodiscard]] bool operator==(const PreviewEntry&) const = default;
        };

        //! 下見で再生する物。主役のアクターの動作や演出を名前で指す
        struct PreviewTarget
        {
            std::string name;   // 空なら何も再生せず、シーンを進めるだけ
            std::vector<PreviewEntry> additional;

            [[nodiscard]] bool operator==(const PreviewTarget&) const = default;
        };

        struct ActionPreviewMotion
        {
            std::function<void(SceneActor&, int)> step;
            std::function<bool(const SceneActor&)> ready;
            bool gameplayStartsAction = true;
        };

        using MakeActionPreviewMotion = ActionPreviewMotion (*)(const SceneActor&, std::string_view);

        //! 下見のシーンを作るのに要る物。開く側が編集中のシーンから用意する
        struct ActionPreviewSource
        {
            // 編集中のシーンと同じクラスの、空のシーンを作る
            std::function<std::unique_ptr<Scene>()> makeScene;
            nlohmann::json sceneJson;            // 編集中のシーンの写し (Scene::ToJson)
            Gfx::D3DDevice* device = nullptr;    // 描く装置。nullptr なら描かない
            Audio::AudioDevice* audio = nullptr; // 音の装置。nullptr なら鳴らさない
            // 進められるフレームの範囲。動作を再生する時は、下見のフレームがそのまま動作のフレーム
            TimelineFrameRange range;
            // 主役のアクターの永続 id。target を再生するアクターで、仮の物を置く基準にもする
            uint32 leadActorId = 0;
            PreviewTarget target;
            std::optional<std::size_t> immediateItem;
            std::vector<PreviewProp> props; // 下見のシーンにだけ足す仮の物
            PreviewItemFilter filter;       // 主役のアクターに出す項目の切り替え。空なら全部を出す
            MakeActionPreviewMotion makeActionMotion = nullptr;
        };

        //! 下見を開く側が 1 回だけ受け取る、シーンの作り方と装置
        struct ActionPreviewEnvironment
        {
            // 編集中のシーンと同じクラスの、空のシーンを作る
            std::function<std::unique_ptr<Scene>()> makeScene;
            // 編集中のシーンの今の写しを返す (Scene::ToJson)
            std::function<nlohmann::json()> captureScene;
            Gfx::D3DDevice* device = nullptr;
            Audio::AudioDevice* audio = nullptr;
            std::string propsDirectory; // 仮の物のファイルを置くフォルダ。空なら読まず、保存もできない
            MakeActionPreviewMotion makeActionMotion = nullptr;
        };

        //! 編集中のシーンの写しから下見のシーンを作り、主役のアクターのアクションを、フレームを指して再生する
        //! 入力が定義された動作はゲームの状態機械と移動を進める。演出や単体下見では主役の体を止める。
        //! 編集中のシーンには触らない。装置と素材はこの下見より長く生きること
        class ActionPreviewRun : public NonCopyable
        {
        public:
            //! 前の下見を閉じ、source から作る下見を開く。シーンは最初の Seek で作る
            void Open(ActionPreviewSource source);
            //! 下見のシーンを手放す
            void Close() noexcept;
            [[nodiscard]] bool IsOpen() const noexcept { return m_open; }

            //! 仮の物を置き換える。開いていれば今のシーンを捨て、次の Seek が頭から作り直して進める
            void SetProps(std::vector<PreviewProp> props);
            //! 主役のアクターに出す項目の切り替えを置き換える。作り直しの扱いは SetProps と同じ
            //! .actor の文書は変えず、下見のシーンの主役のアクターにだけ、絞ったアクションを渡す
            void SetFilter(PreviewItemFilter filter);
            //! 最後にシーンを作れなかった理由。作れた後と開く前は空
            [[nodiscard]] const std::string& Error() const noexcept { return m_error; }

            //! 指定のフレームまで進めた下見のシーンを所有せずに返す。開いていない・作れない時は nullptr
            //! 複数フレームの手動シークでは効果音を鳴らさない。前進再生では通過する各フレームで鳴らす
            [[nodiscard]] Scene* Seek(int frame, bool playingForward = false);

            //! 今のフレーム。まだ進めていなければ nullopt
            [[nodiscard]] std::optional<int> Frame() const noexcept { return m_preview.Frame(); }
            //! Game ビューへ描く時に渡す
            [[nodiscard]] TimelinePreview& Preview() noexcept { return m_preview; }

        private:
            [[nodiscard]] std::unique_ptr<Scene> MakeScene();
            // target を再生できない理由。再生できるか、target の名前が空なら空
            [[nodiscard]] std::string TargetError(Scene& scene) const;
            // 切り替えがあれば、作った直後のシーンの主役のアクターへ絞った並びを渡す
            void ApplyFilter(Scene& scene);
            // step のフレームを進める直前に、主役のアクターを止めて target のそのフレームの分を頼む
            void RunTargetFrame(int step, Scene& scene);
            [[nodiscard]] ActionPlayParams PlayParams(Scene& scene, const SceneActor& lead) const;
            // 開いていれば今のシーンを捨て、次の Seek に頭から作り直させる
            void Rebuild();

            ActionPreviewSource m_source;
            std::string m_error;
            TimelinePreview m_preview;
            ActionPreviewMotion m_motion;
            bool m_open = false;
        };
    } // namespace Ed
} // namespace NS
