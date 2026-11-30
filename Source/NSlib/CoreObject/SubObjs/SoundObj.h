#pragma once

#include "NSlib/Audio/SoundSystem.h"
#include "NSlib/Core/Types.h"
#include "NSlib/CoreObject/Asset/Sound.h"
#include "NSlib/CoreObject/Object.h"

#include <cstddef>
#include <vector>

namespace NS
{
    class Scene;

    //! 個体が鳴らして、まだ終わっていない音 1 つ
    struct PlayingSound
    {
        uint32 id = 0;               //!< 音の番号。1 から振り、同じ部品の中で使い回さない
        Audio::SoundHandle handle{}; //!< 鳴らした音。音を出さない世界では無効
        bool loop = false;           //!< 止めるまで繰り返す音なら true
    };

    //! 個体が鳴らす音の再生・停止・音量を受け持つ部品
    //! 作る時に、持ち主が入るシーンを受けて覚える。
    //! 鳴らす先は使うたびに Scene::GetSoundSystem で問い、nullptr は音を出さない世界 (装置を受け取っていないシーン)。
    //! 鳴らす・止める・音量を変える関数は、シーンに居る事を前提にする (居なければ NS_ASSERT が止める)
    class SoundObj : public Object
    {
    public:
        //! @param[in] scene 持ち主が入るシーン。シーンへ入らないアクターの部品は nullptr。この部品より長く生きる
        explicit SoundObj(Scene* scene) noexcept;

        //! 音を鳴らし始め、終わるまで一覧に残す
        //! 音を出さない世界では、鳴らさずに一覧に残す
        //! @param[in] sound 鳴らす素材。AssetManager が持つ物で、鳴り終わるまで生きている事
        //! @param[in] volume Audio::SoundSystem::Play に渡す音量
        //! @param[in] loop true なら Stop まで繰り返す。false なら 1 回鳴らし、鳴り終わると Update が一覧から外す
        //! @return 音の番号。nullptr と空の道筋は 0 で、一覧に残さない
        [[nodiscard]] uint32 Play(const Sound* sound, float volume, bool loop);

        //! 世界の位置から音を鳴らし始める。position は Audio::SoundSystem::PlayAt に渡す。ほかは Play と同じ
        [[nodiscard]] uint32 PlayAt(const Sound* sound, const Vector3& position, float volume, bool loop);

        //! 止めて一覧から外す。無い番号なら何もしない
        void Stop(uint32 id) noexcept;

        //! 一覧のループの音を全部止め、一覧を空にする。1 回の音は止めず、最後まで鳴る。
        //! 持ち主が世界から外れる時に SceneActor が呼ぶ
        void StopLoopAll() noexcept;

        //! 音量を変える。無い番号なら何もしない
        void SetVolume(uint32 id, float volume);
        void SetPitch(uint32 id, float octaves);

        //! 鳴り終わった 1 回の音を一覧から外す。SceneActor::Update が先頭で 1 回呼ぶ
        //! 音を出さない世界では、1 回の音を全部外す (鳴らした歩の終わりまでは一覧に残る)
        void Update() noexcept;

        //! 鳴らした順に並んだ、終わっていない音
        [[nodiscard]] const std::vector<PlayingSound>& Records() const noexcept { return m_records; }

        NS_REFLECT_NONE(SoundObj, Object)

    private:
        //! Play と PlayAt の中身。position が nullptr なら位置なし
        [[nodiscard]] uint32 Start(const Sound* sound, const Vector3* position, float volume, bool loop);

        //! 番号の音の、一覧の中の位置。無ければ一覧の長さ
        [[nodiscard]] std::size_t IndexOf(uint32 id) const noexcept;

        Scene* m_scene = nullptr; // 持ち主が入るシーン (非所有)。シーンへ入らないアクターの部品は nullptr
        std::vector<PlayingSound> m_records;
        uint32 m_nextId = 1;
    };
} // namespace NS
