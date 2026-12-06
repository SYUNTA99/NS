#include "NSlib/Audio/XA2Sound.h"

#include "NSlib/Audio/AudioDevice.h"
#include "NSlib/Core/Logger.h"
#include "NSlib/Core/Types.h"
#include "NSlib/Core/Windows/StringUtils.h"

#include <Audio.h>
#include <SoundCommon.h>
#include <WAVFileReader.h>

#include <bit>
#include <cstdint>
#include <string>

namespace NS
{
    namespace Audio
    {
        namespace
        {
            [[nodiscard]] bool IsSupportedFormat(const WAVEFORMATEX* wfx) noexcept
            {
                switch (DirectX::GetFormatTag(wfx))
                {
                case WAVE_FORMAT_PCM:
                case WAVE_FORMAT_IEEE_FLOAT:
                case WAVE_FORMAT_ADPCM:
                    return true;
                default:
                    return false;
                }
            }

            // XAudio2 の MS-ADPCM が受け付ける 1 ブロックの標本の数は、この範囲の 2 の累乗
            constexpr uint16 MIN_ADPCM_SAMPLES_PER_BLOCK = 32;
            constexpr uint16 MAX_ADPCM_SAMPLES_PER_BLOCK = 512;

            //! MS-ADPCM の時だけ、1 ブロックの標本の数を XAudio2 が受け付けるかを見る
            [[nodiscard]] bool IsXAudio2AdpcmBlock(const WAVEFORMATEX* wfx) noexcept
            {
                if (DirectX::GetFormatTag(wfx) != WAVE_FORMAT_ADPCM)
                {
                    return true;
                }
                const uint16 samples = reinterpret_cast<const ADPCMWAVEFORMAT*>(wfx)->wSamplesPerBlock;
                return samples >= MIN_ADPCM_SAMPLES_PER_BLOCK && samples <= MAX_ADPCM_SAMPLES_PER_BLOCK &&
                       std::has_single_bit(samples);
            }
        }

        XA2Sound::XA2Sound(AudioDevice* device, std::string_view path)
        {
            // 読み込みと形式の確かめを装置より先に行い、装置の無いテストでも壊れた素材を見つける
            const std::wstring widePath = OS::StringUtils::WideFromUtf8(path);
            std::unique_ptr<uint8_t[]> bytes;
            DirectX::WAVData wav{};
            const HRESULT hr = DirectX::LoadWAVAudioFromFileEx(widePath.c_str(), bytes, wav);
            if (FAILED(hr))
            {
                NS_LOG_ERROR(Audio, "XA2Sound: WAV を読めない: {} (hr=0x{:08X})", path, static_cast<uint>(hr));
                return;
            }
            // SoundEffect の構築子は形式が違うと throw するので、渡す前に同じ検査をする
            if (!IsSupportedFormat(wav.wfx) || !DirectX::IsValid(wav.wfx) || wav.startAudio == nullptr ||
                wav.audioBytes == 0)
            {
                NS_LOG_ERROR(Audio, "XA2Sound: WAV の形式が PCM・IEEE float・MS-ADPCM でないか壊れている: {}", path);
                return;
            }
            // 受け付けない標本の数は SoundEffect を作れても、鳴らす時に XAudio2 がソースボイスを作れず DirectXTK が例外を投げる
            if (!IsXAudio2AdpcmBlock(wav.wfx))
            {
                NS_LOG_ERROR(Audio,
                             "XA2Sound: MS-ADPCM の 1 ブロックの標本の数 {} が、XAudio2 が受け付ける {}〜{} の 2 の累乗でない: {}",
                             reinterpret_cast<const ADPCMWAVEFORMAT*>(wav.wfx)->wSamplesPerBlock,
                             MIN_ADPCM_SAMPLES_PER_BLOCK,
                             MAX_ADPCM_SAMPLES_PER_BLOCK,
                             path);
                return;
            }

            if (device == nullptr || !device->IsValid())
            {
                return;
            }
            // TODO: XAudio2 の中の失敗は DirectXTK が throw し、例外を切ったビルドでは終了する。
            // 素材を読んだ時に落ちる報告が来たら、SoundEffect を使わず XAudio2 のソースボイスを直に作る
            m_effect = std::make_unique<DirectX::SoundEffect>(
                device->Engine(), bytes, wav.wfx, wav.startAudio, static_cast<size_t>(wav.audioBytes));
        }

        XA2Sound::~XA2Sound() = default;
    }
}
