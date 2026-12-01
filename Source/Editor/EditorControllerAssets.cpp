#include "Editor/EditorController.h"
#include "NSlib/Core/Assert.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Reflection/ReflectedSubObjs.h"

#include "Editor/AssetPicker.h"
#include "Editor/Undo/ActorSnapshotCommand.h"
#include "NSlib/App/Application.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Windows/Filesystem.h"
#include "NSlib/CoreObject/ActorInitInfo.h"
#include "NSlib/CoreObject/ActorJson.h"
#include "NSlib/CoreObject/EntityActor.h"
#include "NSlib/CoreObject/Asset/AssetManager.h"
#include "NSlib/CoreObject/Asset/Material.h"
#include "NSlib/CoreObject/Asset/Mesh.h"
#include "NSlib/CoreObject/Asset/Texture.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/SubObjs/Model.h"
#include "NSlib/CoreObject/Reflection/ActorFile.h"
#include "NSlib/CoreObject/Reflection/SubObjEntry.h"
#include "NSlib/CoreObject/Reflection/Reflection.h"
#include "NSlib/CoreObject/Reflection/ReflectionJson.h"
#include "NSlib/CoreObject/Reflection/TypeRegistry.h"
#include "NSlib/CoreObject/Scene/Scene.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"
#include "NSlib/Gfx/D3DTexture.h"

#include <charconv>
#include <optional>
#include <span>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

namespace NS
{
    namespace Ed
    {
        namespace
        {
            nlohmann::json FieldJson(const Object& comp, std::string_view fieldName)
            {
                const nlohmann::json fields = SerializeSubObjFields(&comp);
                const nlohmann::json::const_iterator it = fields.find(std::string{fieldName});
                if (it == fields.end())
                {
                    return nullptr;
                }
                return *it;
            }

            // name の .actor を document に差し替えてファイルへ書き、name を指すアクターと nameの派生を指すアクターの全部へ、全部の値をコピー直す
            void WriteActorFile(Scene& scene,
                                std::set<std::string>& unsaved,
                                const std::string& name,
                                const nlohmann::json& document)
            {
                ActorFileLibrary& library = ActorFileLibrary::Get();
                if (!library.Set(name, document))
                {
                    return;
                }
                if (!library.SaveExceptActions(name))
                {
                    unsaved.insert(name);
                    if (library.HasFileChangedOutside(name))
                    {
                        NS_LOG_WARN(App, ".actor {} は外で変更されたので書かない。編集は未保存のまま残す", name);
                    }
                    else
                    {
                        NS_LOG_WARN(App, ".actor {} をファイルへ書けなかった。終了時に再試行する", name);
                    }
                }
                else
                {
                    unsaved.erase(name);
                }
                for (SceneActor* actor : scene.Actors())
                {
                    const nlohmann::json* actorFile = library.Find(actor->ActorFileName());
                    if (actorFile == nullptr || (actor->ActorFileName() != name && ActorFileBase(*actorFile) != name))
                    {
                        continue;
                    }
                    ApplyActorFile(actor);
                    actor->ReloadAssets();
                }
            }

            // baseName の .actor から作る、name の派生の .actor の文書
            std::optional<nlohmann::json> NewDerivedActorFile(std::string_view baseName, std::string_view name)
            {
                ActorFileLibrary& library = ActorFileLibrary::Get();
                if (name.empty() || name.find_first_of("\\/:*?\"<>|.") != std::string_view::npos)
                {
                    NS_LOG_WARN(App, "派生の .actor の名前 \"{}\" はファイルの名前に使えないので作らない", name);
                    return std::nullopt;
                }
                if (library.Find(name) != nullptr)
                {
                    NS_LOG_WARN(App, ".actor {} は既にあるので派生を作らない", name);
                    return std::nullopt;
                }
                const nlohmann::json* baseFile = library.Find(baseName);
                if (baseFile == nullptr)
                {
                    NS_LOG_WARN(App, ".actor {} が読まれていないので派生 {} を作らない", baseName, name);
                    return std::nullopt;
                }
                // 派生は元を 1 つだけ受け継ぎ、サブオブジェクトは元と同じなので、派生から作る時もその元から作り、派生の値はコピーしない
                std::string_view origin = baseName;
                if (!ActorFileBase(*baseFile).empty())
                {
                    origin = ActorFileBase(*baseFile);
                }
                nlohmann::json derived = nlohmann::json::object();
                SetActorFileClass(derived, ActorFileClass(*baseFile));
                SetActorFileBase(derived, origin);
                ActorJsonSubObjs(derived) = nlohmann::json::object();
                return derived;
            }

            // name の .actor を document で足してファイルへ書く
            bool AddActorFile(std::string_view name, const nlohmann::json& document)
            {
                ActorFileLibrary& library = ActorFileLibrary::Get();
                // 読めない訳は Set が ERROR で出している
                if (!library.Set(name, document))
                {
                    return false;
                }
                if (!library.Save(name))
                {
                    NS_LOG_WARN(App, ".actor {} をファイルへ書けなかったので足さない", name);
                    library.Erase(name);
                    return false;
                }
                return true;
            }

            // nlohmann::json::diff が作る 1 つの操作を document に当てられるか
            bool CanApplyPatchOperation(const nlohmann::json& document, const nlohmann::json& operation)
            {
                const nlohmann::json::json_pointer path{operation.at("path").get<std::string>()};
                if (operation.at("op") != "add")
                {
                    return document.contains(path);
                }
                if (path.empty())
                {
                    return true;
                }
                const nlohmann::json::json_pointer parentPath = path.parent_pointer();
                if (!document.contains(parentPath))
                {
                    return false;
                }
                const nlohmann::json& parent = document[parentPath];
                if (parent.is_object())
                {
                    return true;
                }
                if (!parent.is_array())
                {
                    return false;
                }
                const std::string& last = path.back();
                if (last == "-")
                {
                    return true;
                }
                std::size_t index = 0;
                const std::from_chars_result parsed = std::from_chars(last.data(), last.data() + last.size(), index);
                return parsed.ec == std::errc{} && parsed.ptr == last.data() + last.size() && index <= parent.size();
            }

            class ActorFileCommand final : public ICommand
            {
            public:
                ActorFileCommand(Scene& scene,
                                 std::set<std::string>& unsaved,
                                 std::string name,
                                 const nlohmann::json& before,
                                 const nlohmann::json& after,
                                 std::shared_ptr<std::set<std::string, std::less<>>> dirtyActions = {})
                    : m_scene(scene), m_unsaved(unsaved), m_name(std::move(name)),
                      m_redo(nlohmann::json::diff(before, after)), m_undo(nlohmann::json::diff(after, before)),
                      m_dirtyActions(std::move(dirtyActions))
                {
                    m_bytes = sizeof(*this) + m_name.size() + m_redo.dump().size() + m_undo.dump().size();
                }

                void Do() noexcept override { Apply(m_redo); }
                void Undo() noexcept override { Apply(m_undo); }
                [[nodiscard]] std::size_t EstimatedBytes() const noexcept override { return m_bytes; }
                [[nodiscard]] bool ChangesScene() const noexcept override { return false; }

            private:
                void Apply(const nlohmann::json& patch) noexcept
                {
                    const nlohmann::json* current = ActorFileLibrary::Get().Find(m_name);
                    if (current == nullptr)
                    {
                        NS_LOG_WARN(App, ".actor {} が読まれていないので、取り消しかやり直しを当てない", m_name);
                        return;
                    }
                    nlohmann::json document = *current;
                    // 例外を切ってあるので、当てられない差分を patch に渡すと止まる
                    for (const nlohmann::json& operation : patch)
                    {
                        if (!CanApplyPatchOperation(document, operation))
                        {
                            NS_LOG_WARN(
                                App, ".actor {} の取り消しかやり直しを当てられなかった: {}", m_name, operation.dump());
                            return;
                        }
                        document = document.patch(nlohmann::json::array({operation}));
                    }
                    if (m_dirtyActions == nullptr)
                    {
                        WriteActorFile(m_scene, m_unsaved, m_name, document);
                        return;
                    }
                    if (ActorFileLibrary::Get().Set(m_name, std::move(document)))
                    {
                        m_dirtyActions->insert(m_name);
                        for (SceneActor* actor : m_scene.Actors())
                        {
                            EntityActor* entity = Cast<EntityActor>(actor);
                            if (entity != nullptr && ActorFileToWrite(actor, FieldDestination::ActorFile) == m_name)
                            {
                                entity->ReloadActions();
                            }
                        }
                    }
                }

                Scene& m_scene;
                std::set<std::string>& m_unsaved;
                std::string m_name;
                nlohmann::json m_redo;
                nlohmann::json m_undo;
                std::shared_ptr<std::set<std::string, std::less<>>> m_dirtyActions;
                std::size_t m_bytes = 0;
            };

            [[nodiscard]] Object* LoadSelectableAsset(std::string_view path)
            {
                if (IsMaterialAssetPath(path))
                {
                    return AssetManager::Get().LoadMaterial(path);
                }
                if (IsModelAssetPath(path))
                {
                    return AssetManager::Get().LoadMesh(path);
                }
                if (IsTextureAssetPath(path))
                {
                    const std::optional<std::string> resolved = ResolveContentPath(std::string{path});
                    if (resolved)
                    {
                        return AssetManager::Get().LoadTexture(*resolved);
                    }
                }
                return nullptr;
            }

            [[nodiscard]] bool IsReadable(const Object& asset)
            {
                if (const Material* material = Cast<Material>(&asset))
                {
                    return !material->IsEmpty();
                }
                if (const Mesh* mesh = Cast<Mesh>(&asset))
                {
                    return !mesh->IsEmpty();
                }
                if (const Texture* texture = Cast<Texture>(&asset))
                {
                    return texture->D3D()->IsValid() && !texture->D3D()->IsUsingFallback();
                }
                return false;
            }
        }

        void EditorController::MirrorPlayEditToBaseline(const SceneActor* actor,
                                                             const SubObjInfo& row,
                                                             std::string_view fieldName)
        {
            NS_ASSERT(App, actor != nullptr, "MirrorPlayEditToBaseline: アクターが null");
            if (m_mode != Mode::Play || !m_playBaseline)
            {
                return;
            }
            const std::size_t index = FindActorIndexById(*m_playBaseline, actor->Id());
            if (index == k_NoActorIndex)
            {
                return;
            }
            const Object* part = row.get(actor);
            if (part == nullptr)
            {
                return;
            }
            // .actor へ書くフィールドはプレイを始めた時の JSONが持たない
            const FieldDesc* field = FindField(part->GetReflection(), fieldName);
            if (field == nullptr || FieldDestinationOf(actor, *field) != FieldDestination::Scene)
            {
                return;
            }
            nlohmann::json& baselineParts = ActorJsonSubObjs(SceneJsonActors(*m_playBaseline)[index]);
            // 上書きの一覧から外した項目は、JSON からも消す
            if (field->type != FieldType::ActorRef && !actor->IsSceneOverride(row.key, fieldName))
            {
                const nlohmann::json::iterator baselinePart = baselineParts.find(row.key);
                if (baselinePart != baselineParts.end() && baselinePart->erase(std::string{fieldName}) > 0)
                {
                    m_playEdited = true;
                }
                return;
            }
            const nlohmann::json fields = SerializeSubObjFields(part);
            const nlohmann::json::const_iterator value = fields.find(std::string{fieldName});
            if (value == fields.end())
            {
                return;
            }
            baselineParts[std::string{row.key}][std::string{fieldName}] = *value;
            m_playEdited = true;
        }

        const nlohmann::json& EditorController::PlayBaseline() const
        {
            NS_ASSERT(
                App, m_playBaseline.has_value(), "PlayBaseline: プレイ中でないので、プレイを始めた時の JSON が無い");
            return *m_playBaseline;
        }

        void EditorController::NoteFieldEdit(const SceneActor* actor,
                                                  const SubObjInfo& row,
                                                  std::string_view fieldName)
        {
            NS_ASSERT(App, actor != nullptr, "NoteFieldEdit: アクターが null");
            const Object* part = row.get(actor);
            if (part == nullptr)
            {
                return;
            }
            const FieldDesc* field = FindField(part->GetReflection(), fieldName);
            if (field == nullptr)
            {
                return;
            }
            if (FieldDestinationOf(actor, *field) == FieldDestination::Scene)
            {
                // 保存は上書きの一覧の項目だけを書くので、直したら一覧に足す
                SceneActor* edited = m_scene.Actors().FindByActorId(actor->Id());
                if (edited != nullptr && field->type != FieldType::ActorRef)
                {
                    edited->AddSceneOverride(row.key, fieldName);
                }
                MirrorPlayEditToBaseline(actor, row, fieldName);
                return;
            }
            for (const ActorFileEdit& edit : m_actorFileEdits)
            {
                if (edit.actorId == actor->Id() && edit.row == &row && edit.fieldName == fieldName)
                {
                    return;
                }
            }
            m_actorFileEdits.push_back(ActorFileEdit{actor->Id(), &row, std::string{fieldName}});
        }

        void EditorController::NoteActorFileFieldEdit(const SubObjInfo& row, std::string_view fieldName)
        {
            if (m_actorFileDraft == nullptr)
            {
                return;
            }
            const Object* part = row.get(m_actorFileDraft.get());
            if (part == nullptr)
            {
                return;
            }
            const FieldDesc* field = FindField(part->GetReflection(), fieldName);
            if (field == nullptr || field->type == FieldType::ActorRef)
            {
                return;
            }
            m_assetEdited = true;
            for (const ActorFileEdit& edit : m_actorFileEdits)
            {
                if (edit.actorId == k_NoActorId && edit.row == &row && edit.fieldName == fieldName)
                {
                    return;
                }
            }
            m_actorFileEdits.push_back(ActorFileEdit{k_NoActorId, &row, std::string{fieldName}});
        }

        void EditorController::CommitActorFileEdits()
        {
            std::vector<ActorFileEdit> edits = std::move(m_actorFileEdits);
            m_actorFileEdits.clear();
            ActorFileLibrary& library = ActorFileLibrary::Get();
            for (const ActorFileEdit& edit : edits)
            {
                // 選んだ .actor の 1 体は作り直さずに読む
                const SceneActor* actor = m_actorFileDraft.get();
                if (edit.actorId != k_NoActorId)
                {
                    actor = m_scene.Actors().FindByActorId(edit.actorId);
                }
                if (actor == nullptr)
                {
                    continue;
                }
                const Object* part = edit.row->get(actor);
                if (part == nullptr)
                {
                    continue;
                }
                const FieldDesc* field = FindField(part->GetReflection(), edit.fieldName);
                if (field == nullptr)
                {
                    continue;
                }
                FieldDestination destination = FieldDestinationOf(actor, *field);
                if (destination == FieldDestination::Scene)
                {
                    destination = FieldDestination::DerivedActorFile;
                }
                const std::string name = ActorFileToWrite(actor, destination);
                const nlohmann::json* current = library.Find(name);
                if (current == nullptr)
                {
                    NS_LOG_WARN(App, ".actor {} が読まれていないので、欄 {} を書かない", name, edit.fieldName);
                    continue;
                }
                const nlohmann::json before = *current;
                nlohmann::json after = before;
                ActorJsonSubObjs(after)[std::string{edit.row->key}][edit.fieldName] =
                    FieldJson(*part, edit.fieldName);
                if (after == before)
                {
                    continue;
                }
                // .actor は配置の姿でないので、プレイ中に直した物も積む
                m_editor.Undo().Push(
                    std::make_unique<ActorFileCommand>(m_scene, m_unsavedActorFiles, name, before, after));
            }
        }

        void EditorController::WriteActorFileActions(std::string_view actorFileName,
                                                     const std::vector<ActorActionInfo>& actions,
                                                     std::shared_ptr<std::set<std::string, std::less<>>> dirty)
        {
            PushActorFileChange(
                actorFileName, [&actions](nlohmann::json& document) { WriteActorActions(document, actions); },
                "アクション", std::move(dirty));
        }

        void EditorController::PushActorFileChange(std::string_view actorFileName,
                                                        const std::function<void(nlohmann::json&)>& change,
                                                        std::string_view what,
                                                        std::shared_ptr<std::set<std::string, std::less<>>> dirtyActions)
        {
            const std::string name{actorFileName};
            const nlohmann::json* current = ActorFileLibrary::Get().Find(name);
            if (current == nullptr)
            {
                NS_LOG_WARN(App, ".actor {} が読まれていないので、{}を書かない", name, what);
                return;
            }
            nlohmann::json before = *current;
            nlohmann::json after = before;
            change(after);
            if (after == before)
            {
                return;
            }
            // .actor は配置の姿でないので、プレイ中に直した物も積む
            m_editor.Undo().Push(std::make_unique<ActorFileCommand>(
                m_scene, m_unsavedActorFiles, name, before, after, std::move(dirtyActions)));
        }

        bool EditorController::CreateDerivedActorFile(std::string_view baseName, std::string_view name)
        {
            const std::optional<nlohmann::json> document = NewDerivedActorFile(baseName, name);
            if (!document.has_value())
            {
                return false;
            }
            return AddActorFile(name, *document);
        }

        bool EditorController::DeriveActorFileFromActor(uint32 actorId, std::string_view name)
        {
            if (!IsSceneEditable())
            {
                NS_LOG_WARN(App, "編集モードでないので、アクターから派生 {} を作らない", name);
                return false;
            }
            SceneActor* actor = m_scene.Actors().FindByActorId(actorId);
            if (actor == nullptr)
            {
                NS_LOG_WARN(App, "アクター {} が居ないので派生 {} を作らない", actorId, name);
                return false;
            }
            std::optional<nlohmann::json> document = NewDerivedActorFile(actor->ActorFileName(), name);
            const std::optional<nlohmann::json> saved = CaptureActor(m_scene.Actors(), actorId);
            if (!document.has_value() || !saved.has_value())
            {
                return false;
            }
            // 保存の JSON はシーンの上書きと参照のフィールドだけを持つ
            std::vector<std::pair<std::string, std::string>> moved;
            ForEachReflectedSubObj(actor, [&](const SubObjInfo& row, const Object* part) {
                const nlohmann::json* fields = SubObjFields(*saved, row.key);
                if (fields == nullptr)
                {
                    return;
                }
                for (nlohmann::json::const_iterator entry = fields->begin(); entry != fields->end(); ++entry)
                {
                    const FieldDesc* field = FindField(part->GetReflection(), entry.key());
                    if (field == nullptr || !CanWriteField(FieldDestination::DerivedActorFile, *field))
                    {
                        continue;
                    }
                    ActorJsonSubObjs(*document)[std::string{row.key}][entry.key()] = entry.value();
                    moved.emplace_back(std::string{row.key}, entry.key());
                }
            });
            if (!AddActorFile(name, *document))
            {
                return false;
            }
            for (const std::pair<std::string, std::string>& entry : moved)
            {
                actor->RemoveSceneOverride(entry.first, entry.second);
            }
            m_scene.Actors().ChangeActorFile(actor, name);
            ApplyActorFile(actor);
            actor->ReloadActorFileOnlyValues();
            actor->ReloadAssets();
            std::optional<nlohmann::json> after = CaptureActor(m_scene.Actors(), actorId);
            if (after)
            {
                m_editor.Undo().Record(std::make_unique<ActorSnapshotCommand>(m_scene, actorId, saved, std::move(after)));
            }
            m_editor.MarkEdited();
            ResolveSelectionFromId();
            return true;
        }

        void EditorController::FinishFieldWrite(SceneActor* actor, FieldType writtenType)
        {
            NS_ASSERT(App, actor != nullptr, "FinishFieldWrite: アクターが null");
            // インスペクタで主対象の姿勢を書いた時は、保存した子孫へギズモと同じ差分をかける
            if (m_subObjFollowing && actor->Id() == m_subObjEditBaselineId)
            {
                ApplyDragToFollowers();
            }
            // サブオブジェクトは ActorRef の指す相手を取得して持つので、フィールドを書き換えた時に取得し直す
            if (writtenType == FieldType::ActorRef)
            {
                actor->ResolveActorRefs();
                return;
            }
            // 素材のフィールドはパスを設定するだけで、描くメッシュの差し替え・描くマテリアル・メッシュの当たりの形は読み直しで作る
            if (writtenType != FieldType::Asset)
            {
                return;
            }
            actor->ReloadAssets();
        }

        bool EditorController::ApplyMaterialToSelected(std::string_view matPath)
        {
            Application* app = Application::Get();
            if (!IsSceneEditable() || app == nullptr)
            {
                return false;
            }

            if (m_selectedActorId == k_NoActorId)
            {
                return false;
            }
            SceneActor* go = SelectedActor();
            if (go == nullptr)
            {
                return false;
            }

            Model* mesh = go->ModelSubObj();
            if (mesh == nullptr)
            {
                return false;
            }

            // .mat パスは ContentRoot 相対で持つ
            const std::optional<std::string> stored =
                OS::FileSystem::RelativeUnder(OS::FileSystem::ContentRoot(), matPath);
            if (!stored)
            {
                NS_LOG_ERROR(App, "マテリアル {} が ContentRoot の外にあるので付けない", matPath);
                return false;
            }
            const Material* material = app->Assets().LoadMaterial(*stored);
            if (material->IsEmpty())
            {
                return false;
            }

            // matRef を実体へ書き込み、変わったフィールドをギズモと同じく上書きの一覧に足す
            std::optional<nlohmann::json> before = CaptureActor(m_scene.Actors(), m_selectedActorId);
            const nlohmann::json beforeFields = AllFieldValues(go);
            mesh->SetMaterialRef(*stored);
            FinishFieldWrite(go, FieldType::Asset);
            if (AddChangedSceneOverrides(go, beforeFields))
            {
                std::optional<nlohmann::json> after = CaptureActor(m_scene.Actors(), m_selectedActorId);
                if (before && after)
                {
                    m_editor.Undo().Record(std::make_unique<ActorSnapshotCommand>(
                        m_scene, m_selectedActorId, std::move(before), std::move(after)));
                }
                m_editor.MarkEdited();
            }
            return true;
        }

        void EditorController::SelectAsset(std::string_view assetPath)
        {
            std::optional<std::string> stored = OS::FileSystem::RelativeUnder(OS::FileSystem::ContentRoot(), assetPath);
            if (!stored)
            {
                NS_LOG_ERROR(App, "素材 {} が ContentRoot の外にあるので選ばない", assetPath);
                return;
            }

            ClearAssetSelection();
            SelectActorById(k_NoActorId);

            if (IsActorFileAssetPath(*stored))
            {
                if (ActorFileLibrary::Get().Find(OS::FileSystem::Stem(*stored)) == nullptr)
                {
                    NS_LOG_WARN(App, ".actor {} を読めていないので選ばない", *stored);
                    return;
                }
                m_selectedAssetPath = std::move(*stored);
                return;
            }
            const Object* asset = LoadSelectableAsset(*stored);
            if (asset == nullptr || !IsReadable(*asset))
            {
                NS_LOG_WARN(App, "素材 {} を読めないので選ばない", *stored);
                return;
            }
            m_selectedAssetPath = std::move(*stored);
        }

        bool EditorController::IsAssetSelected(std::string_view assetPath) const
        {
            if (m_selectedAssetPath.empty())
            {
                return false;
            }
            return OS::FileSystem::RelativeUnder(OS::FileSystem::ContentRoot(), assetPath) == m_selectedAssetPath;
        }

        Object* EditorController::SelectedAsset()
        {
            if (m_selectedAssetPath.empty())
            {
                return nullptr;
            }
            if (IsActorFileAssetPath(m_selectedAssetPath))
            {
                return SelectedActorFile();
            }
            return LoadSelectableAsset(m_selectedAssetPath);
        }

        void EditorController::ClearAssetSelection()
        {
            CommitAssetEdit();
            m_selectedAssetPath.clear();
            m_actorFileDraft.reset();
        }

        SceneActor* EditorController::SelectedActorFile()
        {
            const std::string name = OS::FileSystem::Stem(m_selectedAssetPath);
            const nlohmann::json* document = ActorFileLibrary::Get().Find(name);
            if (document == nullptr)
            {
                m_actorFileDraft.reset();
                return nullptr;
            }
            if (m_actorFileDraft == nullptr || m_actorFileDraft->ActorFileName() != name ||
                m_actorFileDraftSource != *document)
            {
                m_actorFileDraftSource = *document;
                const ActorInitInfo info{.actorFile = name};
                m_actorFileDraft = CreateActorOfClass(ActorFileClass(m_actorFileDraftSource), info);
            }
            return m_actorFileDraft.get();
        }

        void EditorController::MarkAssetEdited() noexcept
        {
            m_assetEdited = true;
        }

        void EditorController::CommitAssetEdit()
        {
            if (!m_assetEdited)
            {
                return;
            }
            m_assetEdited = false;

            if (IsActorFileAssetPath(m_selectedAssetPath))
            {
                CommitActorFileEdits();
                // 直した 1 体は書いた文書と同じ値だが、作った時の文書と比べると取り消しで元の文書へ戻った事を見落とす
                m_actorFileDraftSource = nlohmann::json{};
                return;
            }

            Material* material = Cast<Material>(SelectedAsset());
            if (material == nullptr)
            {
                return;
            }
            AssetManager& assets = AssetManager::Get();
            // 共有のマテリアルは書く先が無いので、絵も作り直さない
            if (!assets.MakeMaterialFileJson(*material))
            {
                return;
            }
            (void)assets.RebuildMaterial(*material);
            const std::optional<std::string> path = ResolveContentPath(m_selectedAssetPath);
            if (!path)
            {
                return;
            }
            if (WriteMaterialFile(assets, *material, *path))
            {
                m_unsavedMaterialFiles.erase(m_selectedAssetPath);
            }
            else
            {
                m_unsavedMaterialFiles.insert(m_selectedAssetPath);
            }
        }

        bool EditorController::SavePendingAssets()
        {
            const std::set<std::string> actorFiles = m_unsavedActorFiles;
            for (const std::string& name : actorFiles)
            {
                if (ActorFileLibrary::Get().SaveExceptActions(name))
                {
                    m_unsavedActorFiles.erase(name);
                }
            }
            AssetManager& assets = AssetManager::Get();
            const std::set<std::string> materialFiles = m_unsavedMaterialFiles;
            for (const std::string& name : materialFiles)
            {
                const std::optional<std::string> path = ResolveContentPath(name);
                const Material* material = assets.LoadMaterial(name);
                if (path && WriteMaterialFile(assets, *material, *path))
                {
                    m_unsavedMaterialFiles.erase(name);
                }
            }
            return !HasUnsavedAssetWrites();
        }

        bool WriteMaterialFile(const AssetManager& assets, const Material& material, std::string_view filePath)
        {
            const std::optional<std::string> text = assets.MakeMaterialFileJson(material);
            if (!text)
            {
                NS_LOG_WARN(
                    App, "マテリアル {} は .mat から読んだ物でないか、書けない値を持つので書かない", material.Path());
                return false;
            }
            const std::span<const std::byte> bytes = std::as_bytes(std::span<const char>{text->data(), text->size()});
            if (!OS::FileSystem::ReplaceAllBytes(filePath, bytes))
            {
                NS_LOG_WARN(App, "マテリアル {} を {} に書けないので前の .mat を残す", material.Path(), filePath);
                return false;
            }
            return true;
        }
    }
}
