#include "NSlib/CoreObject/ClassObjs/SoundObj.h"

#include "NSlib/Core/Assert.h"
#include "NSlib/CoreObject/Scene/Scene.h"

#include <utility>

namespace NS
{
    SoundObj::SoundObj(Scene* scene) noexcept : m_scene(scene) {}

    uint32 SoundObj::Play(const Sound* sound, float volume, bool loop)
    {
        return Start(sound, nullptr, volume, loop);
    }

    uint32 SoundObj::PlayAt(const Sound* sound, const Vector3& position, float volume, bool loop)
    {
        return Start(sound, &position, volume, loop);
    }

    uint32 SoundObj::Start(const Sound* sound, const Vector3* position, float volume, bool loop)
    {
        if (sound == nullptr || sound->Path().empty())
        {
            return 0;
        }
        NS_ASSERT(Scene, m_scene != nullptr, "SoundObj::Start: シーンに居ないアクターの音の部品で鳴らしている");
        PlayingSound record;
        record.loop = loop;
        Audio::SoundSystem* sounds = m_scene->GetSoundSystem();
        if (sounds != nullptr && position != nullptr)
        {
            record.handle = sounds->PlayAt(sound->XA2(), *position, volume, loop);
        }
        else if (sounds != nullptr)
        {
            record.handle = sounds->Play(sound->XA2(), volume, loop);
        }
        record.id = m_nextId;
        ++m_nextId;
        m_records.push_back(std::move(record));
        return m_records.back().id;
    }

    void SoundObj::Stop(uint32 id) noexcept
    {
        const std::size_t index = IndexOf(id);
        if (index == m_records.size())
        {
            return;
        }
        NS_ASSERT(Scene, m_scene != nullptr, "SoundObj::Stop: シーンに居ないアクターの音の部品で止めている");
        if (Audio::SoundSystem* sounds = m_scene->GetSoundSystem())
        {
            sounds->Stop(m_records[index].handle);
        }
        m_records.erase(m_records.begin() + static_cast<std::ptrdiff_t>(index));
    }

    void SoundObj::StopLoopAll() noexcept
    {
        NS_ASSERT(Scene, m_scene != nullptr, "SoundObj::StopLoopAll: シーンに居ないアクターの音の部品で止めている");
        if (Audio::SoundSystem* sounds = m_scene->GetSoundSystem())
        {
            for (const PlayingSound& record : m_records)
            {
                if (record.loop)
                {
                    sounds->Stop(record.handle);
                }
            }
        }
        m_records.clear();
    }

    void SoundObj::SetVolume(uint32 id, float volume)
    {
        const std::size_t index = IndexOf(id);
        if (index == m_records.size())
        {
            return;
        }
        NS_ASSERT(Scene, m_scene != nullptr, "SoundObj::SetVolume: シーンに居ないアクターの音の部品で音量を変えている");
        if (Audio::SoundSystem* sounds = m_scene->GetSoundSystem())
        {
            sounds->SetVolume(m_records[index].handle, volume);
        }
    }

    void SoundObj::SetPitch(uint32 id, float octaves)
    {
        const std::size_t index = IndexOf(id);
        if (index < m_records.size())
        {
            NS_ASSERT(Scene, m_scene != nullptr, "SoundObj::SetPitch: シーンに居ないアクターの音の部品で高さを変えている");
            if (Audio::SoundSystem* sounds = m_scene->GetSoundSystem())
            {
                sounds->SetPitch(m_records[index].handle, octaves);
            }
        }
    }

    void SoundObj::Update() noexcept
    {
        NS_ASSERT(Scene, m_scene != nullptr, "SoundObj::Update: シーンに居ないアクターの音の部品を進めている");
        const Audio::SoundSystem* sounds = m_scene->GetSoundSystem();
        if (sounds == nullptr)
        {
            // 鳴らしていないので、終わったかを問えない。1 回の音は止める呼び出しが来ないので、ここで外す
            std::erase_if(m_records, [](const PlayingSound& record) { return !record.loop; });
            return;
        }
        std::erase_if(m_records,
                      [sounds](const PlayingSound& record) { return !record.loop && !sounds->Exists(record.handle); });
    }

    std::size_t SoundObj::IndexOf(uint32 id) const noexcept
    {
        for (std::size_t index = 0; index < m_records.size(); ++index)
        {
            if (m_records[index].id == id)
            {
                return index;
            }
        }
        return m_records.size();
    }
} // namespace NS
