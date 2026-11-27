#pragma once

#include "Editor/EditorAppearance.h"
#include "Editor/InspectorReflection.h"
#include "NSlib/Core/NonCopyable.h"
#include "NSlib/CoreObject/ClassObjs/HitReaction.h"

#include "NSlib/Core/Types.h"
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    class ActorList;
    class Material;
    class Mesh;
    class Object;
    namespace Gfx
    {
        class D3DRenderTarget;
        class Skybox;
    } // namespace Gfx
    namespace Ed
    {
        class EditorController;
        struct AssetPreviewItem;

        //! 選択物の名前・姿勢・部品の値を編集する。改名の適用は描画後に行う
        class InspectorPanel : public NonCopyable
        {
        public:
            InspectorPanel();
            ~InspectorPanel();
            //! インスペクターを 1 枚描く。名前・トランスフォーム・アクターの持ち物の編集は controller へ流す
            void Render(EditorController& editor) noexcept;

        private:
            void DrawSceneSettings(EditorController& editor);
            //! 曲の下書きを適用する・戻すボタンを描く。playing の間は押せない
            void DrawSceneMusicButtons(EditorController& editor, bool playing);
            //! 曲・音量・音の届く距離の元の値と下書きを、シーンの今の値にする
            void TakeSceneMusicFrom(const EditorController& editor);
            bool DrawSkyboxPreview(std::string_view path);
            void DrawSelectedAsset(EditorController& editor, Object& asset);
            void DrawMaterialPreview(const Material& material);
            void DrawMeshPreview(const Mesh& mesh);
            void DrawAssetPreview(const AssetPreviewItem& item);
            //! actor の元の .actor の名前の束の欄を描き、直し終えた束をその .actor へ書く。.actor
            //! が無ければ何も描かない
            void DrawHitReactionSets(EditorController& editor, const SceneActor* actor);
            //! set の末尾へ、選んだ種類の項目を足す欄を描く。足したフレームに true
            bool DrawAddHitReactionEntry(HitReactionSet& set);
            //! actor のセンサーの値の欄を描き、直し終えた値を元の .actor の hitSensors へ書く。値を持つセンサーが無ければ何も描かない
            void DrawHitSensors(EditorController& editor, SceneActor* actor);
            //! actor の .actor の名前と、上書きから派生を作る欄を描く。押した操作は Render を描き終えてから流す
            void DrawActorFileChoice(const SceneActor* actor);

            std::unique_ptr<Gfx::D3DRenderTarget> m_assetPreview;
            std::unique_ptr<Gfx::D3DRenderTarget> m_environmentPreview;
            std::unique_ptr<Gfx::Skybox> m_skyboxPreview;
            std::string m_skyboxSource;
            std::string m_skyboxDraft;
            std::string m_skyboxPreviewPath;
            bool m_skyboxPreviewFailed = false;
            // 曲の元の値と下書き。元の値がシーンと違ったら (元に戻す・読み直し) 下書きを合わせ直す
            std::string m_musicSource;
            float m_musicVolumeSource = 0.0f;
            std::string m_musicDraft;
            float m_musicVolumeDraft = 0.0f;
            // 位置から鳴らす音の届く距離の元の値と下書き。曲と同じボタンで適用する
            float m_soundDistanceSource = 0.0f;
            float m_soundDistanceDraft = 0.0f;
            std::string m_previewMeshPath;
            float m_previewYaw = 0.45f;
            float m_previewPitch = -0.15f;
            float m_previewZoom = 1.0f;
            char m_nameBuffer[64]{};        // 最上部の名前欄
            uint32 m_nameId = 0;            // 名前欄が今映している対象。打っていない間は毎回入れ直す
            uint32 m_nameCommitId = 0;      // このフレームに確定した名前の対象、0 なら無し
            uint32 m_nameEditId = 0;        // 名前を打ち始めた対象。0 なら打っていない
            char m_derivedNameBuffer[64]{}; // 作る派生の .actor の名前の欄
            bool m_deriveRequested = false; // このフレームに上書きから派生を作るを押した。描き終えてから作る
            uint32 m_actorFileTargetId = 0; // 派生を作る対象のアクター
            EditorAppearance m_appearance;  // 欄の行の地の色。シーン設定の下で直す
            // 束の欄が直している写し。直し終えるまでは .actor の文書が変わっても読み直さない
            std::string m_hitSetsActorFile;
            nlohmann::json m_hitSetsSource; // 写しを読んだ時の .actor の hitReactions
            std::vector<HitReactionSet> m_hitSets;
            bool m_hitSetsEditing = false; // 値を変えて、まだ .actor へ書いていない
            int m_hitAddKind = 0;          // 束へ足す項目の種類。AddableHitReactionKinds の番号
        };

        //! ActorRef の欄の参照先の候補。PlacedActors の並びと番号で、アクター一覧と同じ表示名を出す
        [[nodiscard]] std::vector<ActorRefOption> MakeActorRefOptions(const ActorList& objects);
    } // namespace Ed
} // namespace NS
