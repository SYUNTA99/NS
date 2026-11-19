#pragma once

#include "NSlib/Core/Math.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Action/ActorActionInfo.h"
#include "NSlib/CoreObject/ClassObjs/HitReaction.h"
#include "NSlib/CoreObject/Scene/SceneJson.h"

#include <cstddef>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace NS
{
    namespace Ed
    {
        //! 下見のシーンにだけ置く仮の物。主役のアクターの位置からのずれで置く
        struct PreviewProp
        {
            std::string actorFile;    // 置くアクターの .actor の名前
            Vector3 offset;           // 主役のアクターの位置からのずれ (ワールドの軸、m)
            Vector3 rotationDegrees;  // 向き (オイラー角、度)
            Vector3 scale{1.0f, 1.0f, 1.0f};
        };

        //! scene (シーンの文書) に props のアクターを足す。位置は永続 id が leadActorId のアクターの位置に offset を足した所
        //! 足したアクターの永続 id は、足す前の NextFreeActorId(scene) から props の順に続く
        //! @return 足せた場合 true。主役のアクターが居ない・.actor の名前が空の時は、scene を変えずに outError に理由を書いて false
        [[nodiscard]] bool AddPropsToScene(nlohmann::json& scene,
                                           uint32 leadActorId,
                                           std::span<const PreviewProp> props,
                                           std::string& outError);

        //! 仮の物の並びを {"props": [{"actor", "offset", "rotation", "scale"}]} の形にする
        [[nodiscard]] nlohmann::json PropsToJson(std::span<const PreviewProp> props);
        //! PropsToJson の形の文書を読む。offset・rotation・scale は無ければ初期値
        //! @return 読めた並び。props の配列が無い・actor が空・数 3 つの配列でない値がある時は、
        //!         outError に理由を書いて nullopt
        [[nodiscard]] std::optional<std::vector<PreviewProp>> PropsFromJson(const nlohmann::json& json,
                                                                            std::string& outError);

        //! 動作の事象か束の項目 1 つを、名前と並びの番号で指す
        struct PreviewItemRef
        {
            bool isSet = false;    // 束の項目なら真、動作の事象なら偽
            std::string name;      // 動作か束の名前
            std::size_t index = 0; // 動作の events か束の entries の番号 (.actor の並びでの番号)

            [[nodiscard]] bool operator==(const PreviewItemRef&) const = default;
        };

        //! 下見の主役のアクターに出す項目の切り替え。保存しない
        struct PreviewItemFilter
        {
            std::optional<PreviewItemRef> only; // 入っていれば、この 1 個だけを出す
            std::vector<PreviewItemRef> off;    // 出さない項目

            [[nodiscard]] bool IsEmpty() const noexcept { return !only.has_value() && off.empty(); }
            //! item を出す場合 true
            [[nodiscard]] bool Shows(const PreviewItemRef& item) const noexcept;
        };

        //! filter が出さない事象を抜いた動作の並び。動作そのものと、長さ・センサーの入り切りは残す
        [[nodiscard]] std::vector<ActorActionInfo> FilterActions(std::vector<ActorActionInfo> actions,
                                                                 const PreviewItemFilter& filter);
        //! filter が出さない項目を抜いた束の並び。束そのものと止めの長さは残す
        [[nodiscard]] std::vector<HitReactionSet> FilterSets(std::vector<HitReactionSet> sets,
                                                             const PreviewItemFilter& filter);

        //! directory の下の、actorFile の仮の物のファイルのパス (<directory>/<actorFile>.preview.json)
        [[nodiscard]] std::string PreviewPropsPath(std::string_view directory, std::string_view actorFile);
        //! 仮の物をファイルへ書く。書けなければ false
        [[nodiscard]] bool SavePreviewProps(std::string_view path, std::span<const PreviewProp> props);
        //! 仮の物をファイルから読む。読めない・壊れている時は outError に理由を書いて nullopt
        [[nodiscard]] std::optional<std::vector<PreviewProp>> LoadPreviewProps(std::string_view path,
                                                                               std::string& outError);
    } // namespace Ed
} // namespace NS
