#pragma once

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/ClassObjs/HitSensorsObj.h"
#include "NSlib/CoreObject/ClassObjs/Transform.h"
#include "NSlib/CoreObject/Object.h"

#include "NSlib/Core/Types.h"
#include <compare>
#include <concepts>
#include <memory>
#include <set>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

namespace NS
{
    class HitSensor;
    class Model;
    class Animation;
    class Shadow;
    class DirectionalLight;
    class Collider;
    class EffectObj;
    class SoundObj;
    class Scene;
    struct ActorInitInfo;

    //! 世界に置く物の基底。Transform と部品を持ち、MapPartsActor / LightActor と、ゲームのアクターが派生する
    //! 所属シーンを持つ。シーンに居ない間の OwningScene は nullptr を返す
    class SceneActor : public Object
    {
    public:
        SceneActor() noexcept;
        virtual ~SceneActor() noexcept;
        [[nodiscard]] uint32 Id() const noexcept { return m_id; }
        [[nodiscard]] const std::string& Name() const noexcept { return m_name; }
        //! 敷いている .actor の名前。型から作ったアクターはクラスと同じ名前で、その .actor が無くても変わらない。
        //! 同じクラスの別の .actor を指す控えを当てると、その名前に替わる
        [[nodiscard]] const std::string& ActorFileName() const noexcept { return m_actorFileName; }

        //! part の部品の欄 field をシーンで上書きしているか
        //! 一覧に入るのはグローバルの項目 (NS_GLOBAL_FIELD・NS_GLOBAL_ACCESSOR)
        //! だけ。参照の欄は一覧に入れず、保存でいつも書く
        [[nodiscard]] bool IsSceneOverride(std::string_view part, std::string_view field) const;
        //! 項目をシーンの上書きの一覧に足す。保存はこの一覧の項目を書く
        void AddSceneOverride(std::string_view part, std::string_view field);
        //! 項目をシーンの上書きの一覧から外す。値は変えないので、.actor の値へ戻すのは RevertSceneOverride
        void RemoveSceneOverride(std::string_view part, std::string_view field);
        //! シーンの上書きの一覧を空にする
        void ClearSceneOverrides() noexcept { m_sceneOverrides.clear(); }
        NS_REFLECT_DECLARE()

        //! 世界に出す。シーンの更新・当たりへ入れ、入れてある描く物を描き始め、センサーを調べる対象にする。出ていれば何もしない
        //! Destroy の後に呼ぶのは呼び手のバグで、NS_ASSERT が止める。出荷版では何もしない
        void Appear();
        //! 世界から外す。出ていなければ何もしない
        //! 解放はしないので Appear で戻せる。描く物とセンサーは入れたまま、描かず調べない
        void Disappear() noexcept;
        //! 世界から外し、その歩を回し終えた後に解放させる。2 回目からは何もしない
        //! その場では解放しないので、同じ歩の中では指したまま読める。やり直しの知らせは
        //! 届かず戻らないので、戻す物は Disappear を使う
        void Destroy() noexcept;
        //! このアクターがシーンに出ているか
        [[nodiscard]] bool IsAppeared() const noexcept { return m_presence == Presence::Appeared; }
        //! Destroy を呼ばれて、歩の後の解放を待っている場合 true、それ以外の場合は false
        [[nodiscard]] bool IsPendingDestroy() const noexcept { return m_presence == Presence::PendingDestroy; }

        //! 入るシーン。作る時の ActorInitInfo::scene で、OnInit の前から決まっている。シーンへ入らない物は nullptr
        [[nodiscard]] Scene* OwningScene() const noexcept { return m_scene; }

        // エフェクトの再生を受け持つ部品。持たなければ nullptr
        [[nodiscard]] EffectObj* GetEffect() const noexcept { return m_effect.get(); }
        // 鳴らし続ける音を受け持つ部品。持たなければ nullptr
        [[nodiscard]] SoundObj* GetSound() const noexcept { return m_sound.get(); }

        //! 個体の位置・回転・大きさを持つ部品
        [[nodiscard]] Transform& TransformObj() noexcept;
        [[nodiscard]] const Transform& TransformObj() const noexcept;

        //! 重力の向き。シーンによらず真下
        [[nodiscard]] Vector3 GravityDirection() const noexcept;
        //! 重力の向きへ加速する。strength は m/s²、dt は秒
        //! 非有限値または dt が 0 以下なら変更しない
        void AddGravity(Vector3& velocity, float strength, float dt) const noexcept;

        [[nodiscard]] Model* ModelClassObj() noexcept { return m_model.get(); }
        [[nodiscard]] const Model* ModelClassObj() const noexcept { return m_model.get(); }
        [[nodiscard]] Animation* AnimationClassObj() noexcept { return m_animation.get(); }
        [[nodiscard]] const Animation* AnimationClassObj() const noexcept { return m_animation.get(); }
        [[nodiscard]] Shadow* ShadowClassObj() noexcept { return m_shadow.get(); }
        [[nodiscard]] const Shadow* ShadowClassObj() const noexcept { return m_shadow.get(); }
        //! シーンを照らす平行光。光を持つクラスが OnInit で作る。持たないクラスでは nullptr
        [[nodiscard]] DirectionalLight* LightClassObj() noexcept { return m_light.get(); }
        [[nodiscard]] const DirectionalLight* LightClassObj() const noexcept { return m_light.get(); }
        [[nodiscard]] Collider* ColliderClassObj() noexcept { return m_collider.get(); }
        [[nodiscard]] const Collider* ColliderClassObj() const noexcept { return m_collider.get(); }
        //! センサーを名前つきで持つ部品。センサーを持つクラスが OnInit で作る。持たないクラスでは nullptr
        [[nodiscard]] HitSensorsObj* HitSensorsClassObj() noexcept { return m_hitSensors.get(); }
        [[nodiscard]] const HitSensorsObj* HitSensorsClassObj() const noexcept { return m_hitSensors.get(); }
        //! 止まっている場合 true。シーンが止まっていて、自分が止め始めたアクターでない時。
        //! 当たりの止めを持つ EntityActor は、その間も true を返す
        [[nodiscard]] virtual bool IsStopped() const noexcept;

        //! 1 固定フレームぶん進める。OnFixedUpdate を 1 回呼ぶ
        //! シーンは出ているアクターを全部、物理の前の 1 か所で一覧の順に 1 回ずつ呼ぶ (シーンが止まっている間も呼ぶ)
        void Update();
        virtual void PrepareRender();

        //! 全アクターの初期化後に一度呼ぶ。他のアクターを必要とする初期化を行う
        virtual void InitAfterPlacement() {}

        //! シーンに保存する項目の ActorRef から、指す相手を取得し直して部品へ渡す
        //! OnStart と、エディタがアクターの並びか ActorRef の欄を書き換えた後に呼ぶ。上書きは何回呼ばれてもよい形で書く
        virtual void ResolveActorRefs() {}

        //! 自分のセンサー self と、異なる持ち主のセンサー other が重なり始めた固定フレームに 1 回呼ばれる
        //! 応じるかは other の種類を見て決め、要るメッセージを送る。重なった組の両方の持ち主へ、
        //! 自分と相手を入れ替えて届く
        virtual void OnSensorEnter(HitSensor* self, HitSensor* other)
        {
            (void)self;
            (void)other;
        }
        //! 重なり始めた次の固定フレームから、重なっている間ずっと毎回呼ばれる
        virtual void OnSensorStay(HitSensor* self, HitSensor* other)
        {
            (void)self;
            (void)other;
        }
        //! OnSensorEnter を受けた組の重なりが終わった時に 1 回呼ばれる
        //! 形が離れた時と、どちらかのセンサーが調べる対象から外れた時 (Invalidate・持ち主の Disappear) に届く。
        //! 相手のセンサーが一覧から外れた時 (相手のアクターが終わった時) は、次の固定フレームに other を nullptr
        //! で届く。 自分のセンサーが一覧から外れた時 (自分のアクターが終わる時) は、SceneActor::OnEndPlay
        //! の中でその場で届く
        virtual void OnSensorExit(HitSensor* self, HitSensor* other)
        {
            (void)self;
            (void)other;
        }

        //! 一度だけ開始する
        void Start();
        virtual void OnStart();
        //! Disappear で世界から外し、基底のメンバーの部品 (Model・Shadow・当たり・センサー)
        //! のうち作った物をシーンの仕組みから外す 消えたままでも外し、当たりの body
        //! は壊す。入れていない部品は何もしないので、2 回呼ばれてもよい
        virtual void OnEndPlay();

        //! .actor だけに書き、シーンでは上書きしない値 (センサーとアクション) を今の .actor から読み直す
        //! 再生中の動作は止まる。作る時と、アクターの指す .actor が替わった時に呼ぶ
        //! 基底はセンサーの値を読み直す。動作を持つ EntityActor は続けて動作も読み直す
        virtual void ReloadActorFileOnlyValues();
        //! ReloadActorFileOnlyValues のうちセンサーの値を読み直す。再生中の動作は止まらない
        void ReloadActorFileOnlyValuesExceptActions();

        //! 部品の素材の欄を引き直し、続けて OnAssetsLoaded を呼ぶ
        //! 作る時は Init が欄を書いた直後に呼ぶ。エディタやシーンが欄を書き換えた後も、これを呼んで読み直す
        void ReloadAssets();

    protected:
        // 基底の部品の型を替える派生は、基底の OnInit を呼ばずに自分で作る
        //! 入るシーンはもう決まっているので、部品へシーンの仕組みを渡せる。id と名前はまだ付いていない
        virtual void OnInit() {}
        //! 素材の欄を引いた直後に呼ぶ。読んだ物から作る物を、部品を名指しで呼んで作る
        //! 作る時と ReloadAssets の両方で呼ぶので、何回呼ばれても同じ姿になるように書く。上書きする派生は基底も呼ぶ
        virtual void OnAssetsLoaded();

        //! 部品を member に作る。未登録・作成済みのメンバーや使用済みの保存キーは変更せず nullptr を返す
        //! センサーは作れない。センサーは HitSensorsObj の AddShape か AddFollow で作る
        template <class TBase, class T = TBase, class... TArgs>
            requires std::derived_from<T, TBase> && std::derived_from<T, Object>
        T* CreateClassObj(std::unique_ptr<TBase>& member, TArgs&&... args)
        {
            static_assert(!std::is_base_of_v<HitSensor, T>, "センサーは HitSensorsObj の AddShape か AddFollow で作る");
            return EmplaceClassObj<TBase, T>(member, std::forward<TArgs>(args)...);
        }
        //! 音の部品を member に作り、入るシーン (OwningScene) を渡す。シーンへ入らないアクターでは nullptr を渡す
        //! 作れない時の扱いは上の CreateClassObj と同じ
        SoundObj* CreateClassObj(std::unique_ptr<SoundObj>& member);
        //! エフェクトの部品を member に作り、入るシーン (OwningScene) と追従する先の姿勢 (TransformObj) を渡す。
        //! シーンへ入らないアクターではシーンに nullptr を渡す。作れない時の扱いは上の CreateClassObj と同じ
        EffectObj* CreateClassObj(std::unique_ptr<EffectObj>& member);

        virtual void OnAppear();
        virtual void OnDisappear() noexcept;
        //! 派生が上書きする更新の関数はこれ 1 つ。Update が 1 固定フレームに 1 回呼ぶ
        //! 既定は UpdateSound、SyncPartsToBody の順に呼ぶ。上書きする派生は、部品の関数と自分の処理の順を自分で書く
        virtual void OnFixedUpdate();
        //! 機器を繋ぎ直して止まった音を鳴らし直す
        void UpdateSound();
        //! 体を動かした後の姿へ、当たりをそろえ、追従するエフェクトを置き直す
        void SyncPartsToBody();

    private:
        friend class ActorList;
        template <class T, class... TArgs> friend std::unique_ptr<T> CreateActor(TArgs&&... args);
        friend std::unique_ptr<SceneActor> CreateActorOfClass(std::string_view className);
        friend std::unique_ptr<SceneActor> CreateActorOfClass(std::string_view className, const ActorInitInfo& info);
        friend std::unique_ptr<SceneActor> CreateActorWithCodeValues(std::string_view className,
                                                                     std::string_view actorFile);
        //! アクターを作る順。部品とセンサーを作る (OnInit) → .actor の全部の値とセンサーの値 → シーンの上書き → 素材
        //! 呼ぶのは作る関数だけで、作った直後に 1 回。private にして 2 回目を起こさない。
        //! info が nullptr のアクターも、シーンの上書きを飛ばすだけで同じ順を通る。
        //! 断らない。シーンの上書きが書いてよい項目だけを持つかは、作る前に ActorFromJson が確かめる
        void Init(const ActorInitInfo* info);
        //! OnInit で部品とセンサーを作るだけで、.actor も素材も読まない。項目の値はコンストラクタと OnInit が書いた物。
        //! actorFile は .actor の名前として持つだけで、空ならクラスと同じ名前
        void InitWithCodeValues(std::string_view actorFile);
        //! OnInit が作った Model・Shadow・平行光を根と組にしてシーンの描く仕組みへ入れる
        //! 隠れていれば隠れた組で入る。Init が OnInit の直後に 1 回呼ぶ
        //! シーンに居なければ入れない
        void RegisterDrawParts();
        //! 補間の前の値として、根の Transform と Model の今の値を控える
        //! ActorList::SnapshotActors が固定ステップの頭で全ての SceneActor
        //! に呼ぶ。世界を止めている間も呼ばれる
        void SnapshotForInterpolation() noexcept;
        //! 影があれば、根の真下の地面の高さを探させる。ActorList::SyncShadows と基底の OnAppear が呼ぶ。影を持つアクターはシーンに居る事が前提
        void UpdateShadowGround() noexcept;
        void SetId(uint32 id) noexcept { m_id = id; }
        void SetName(std::string name) noexcept { m_name = std::move(name); }
        // member を指すアクターの表の行。表に無ければ nullptr
        [[nodiscard]] const ClassObjInfo* FindReflectedMember(const void* member) const;
        // 別のメンバーが同じ保存キーで作成済みか。同じキーの部品が 2 つあると保存で片方が消える
        [[nodiscard]] bool IsClassObjKeyCreated(std::string_view key) const;
        void ReportInvalidClassObj(const ClassObjInfo* field) const;
        // 未登録・作成済みのメンバーや使用済みの保存キーは変更せず nullptr を返す
        template <class TBase, class T = TBase, class... TArgs>
            requires std::derived_from<T, TBase> && std::derived_from<T, Object>
        T* EmplaceClassObj(std::unique_ptr<TBase>& member, TArgs&&... args)
        {
            const ClassObjInfo* field = FindReflectedMember(&member);
            if (field == nullptr || member != nullptr || IsClassObjKeyCreated(field->key))
            {
                ReportInvalidClassObj(field);
                return nullptr;
            }
            std::unique_ptr<T> classObj = std::make_unique<T>(std::forward<TArgs>(args)...);
            T* raw = classObj.get();
            member = std::move(classObj);
            return raw;
        }
        // PendingDestroy からはどこへも移らない
        enum class Presence : uint8
        {
            Disappeared,
            Appeared,
            PendingDestroy,
        };
        uint32 m_id = 0;
        std::string m_name;
        std::string m_actorFileName; // 書くのは Init と、一覧へ入れる時と控えを当てる時の ActorList::ApplyIdentity
        struct SceneOverrideKey
        {
            std::string classObjKey;
            std::string fieldName;

            [[nodiscard]] std::strong_ordering operator<=>(const SceneOverrideKey& other) const noexcept = default;
        };
        std::set<SceneOverrideKey> m_sceneOverrides; // シーンで上書きしている (部品の鍵, 欄の名前)
        Scene* m_scene = nullptr;                    // 入るシーン
        Presence m_presence = Presence::Disappeared;
        std::unique_ptr<Transform> m_transform;

    protected:
        std::unique_ptr<Model> m_model;
        std::unique_ptr<Animation> m_animation;
        std::unique_ptr<Shadow> m_shadow;
        std::unique_ptr<DirectionalLight> m_light;
        std::unique_ptr<Collider> m_collider;
        std::unique_ptr<HitSensorsObj> m_hitSensors;
        std::unique_ptr<EffectObj> m_effect;
        std::unique_ptr<SoundObj> m_sound;

    private:
        bool m_started = false;
    };

    //! T を作り、部品・クラスと同じ名前の .actor・素材まで済ませて返す
    //! シーンへ入れるアクターは .actor から作る (Scene::SpawnFromJson)。この関数で作った物はシーンへ入らない。
    //! Scene に入れずに部品を触る試しは、この関数で作る
    template <class T, class... TArgs> [[nodiscard]] std::unique_ptr<T> CreateActor(TArgs&&... args)
    {
        static_assert(std::derived_from<T, SceneActor>, "T は SceneActor の派生でなければならない");
        std::unique_ptr<T> actor = std::make_unique<T>(std::forward<TArgs>(args)...);
        SceneActor& base = *actor;
        base.Init(nullptr);
        return actor;
    }

} // namespace NS
