# 音の素材

効果音 13 本と曲 1 本。水に落ちた音は 2026-11-14 に、連続の成功の音 3 本は 2026-11-19 に、画面の遷移の音 3 本 (`ui_*`) は 2026-12-04 に、ほかは 2026-10-26 に ComfyUI で作った。音は `ContentRoot` からの相対パス (`"Assets/Sounds/<名前>.wav"`) で `Sound*` として参照する。

| 名前 | 何の音 | 元の候補 | 形 | 長さ |
|---|---|---|---|---|
| `hit` | 当たり | `sfx_hit_00001` | PCM 16 bit・44.1 kHz・ステレオ | 0.32 秒 |
| `jump` | 跳び | `sfx_jump_00001` | 同上 | 0.19 秒 |
| `land` | 着地 | `sfx_land_00003` | 同上 | 0.35 秒 |
| `goal` | ゴール | `sfx_goal_00003` | 同上 | 4.06 秒 |
| `fall` | 落下 | `sfx_fall_00001` | 同上 | 1.14 秒 |
| `rebound` | 反動 | `sfx_rebound_00001` | 同上 | 0.58 秒 |
| `water_splash` | 水に落ちた | `sfx_water_splash_00002` | 同上 | 0.20 秒 |
| `rebound_success_1` | 反動の連続の成功 1 回目 | `sfx_rebound_impact_1_00002` に `sfx_rebound_launch_1_00002` を重ねた | 同上 | 0.93 秒 |
| `rebound_success_2` | 反動の連続の成功 2 回目 | `sfx_rebound_impact_2_00001` に `sfx_rebound_launch_2_00002` を重ねた | 同上 | 0.68 秒 |
| `rebound_success_3` | 反動の連続の成功 3 回目から | `sfx_rebound_impact_3_00003` に `sfx_rebound_launch_3_00001` を重ねた | 同上 | 0.75 秒 |
| `ui_decide` | タイトルの決定 | `sfx_ui_decide_00004` | 同上 | 0.30 秒 |
| `ui_count_tick` | リザルトの時間の数え上げの刻み | `sfx_ui_count_tick_00001` | 同上 | 0.05 秒 |
| `ui_clear` | リザルトのクリアの文字 | `sfx_ui_clear_00003` | 同上 | 0.72 秒 |
| `bgm_course` | コースの曲 | `bgm_course_s20261027_m6db_00001` | PCM 16 bit・48 kHz・ステレオ | 86.0 秒 |

## 選び方と直し方

- 効果音は 1 本につき 4 本の候補から選んだ。音割れ (振幅 0.999 以上の標本) はどの候補にも無い。立ち上がりの短い物を選び、立ち上がりが揃う物は最大の音量の大きい物を選んだ。耳では聞いていない
- 効果音は、前と後ろの -60 dB 以下の無音を ffmpeg の `silenceremove` で切った。反動の候補は 4 本とも先頭に 0.53 秒の無音があったので、それを切った
- 跳ぶ音は、跳んだ後に遅れて聞こえたので (2026-10-28)、先頭の 20 ミリ秒 (最大の 11% 以下) を切り、切り口を 2 ミリ秒で大きくした。最大の 76% に届くのが 35 ミリ秒から 15 ミリ秒になった
- 水に落ちた音は、4 本の候補の立ち上がりがどれも 0.05 秒前後で揃ったので、最大の音量の一番大きい 2 本目 (−10.3 dBFS) を選んだ。前後の −60 dB 以下を切ると、1.49 秒が 0.20 秒になった。鳴らすのは落下死の範囲 `DeathZoneActor` で、海の範囲だけがこの音を持つ。耳では聞いていない
- 連続の成功の音は、ぶつかる音と弾ける音の 2 つを重ねて作った (2026-11-19)。初めは鐘のような音で作ったが、衝突の反発の音に聞こえなかった。次に、弾性のある物が壁から弾き出される音 (`sfx_rebound_launch_*`) で作り直したが、衝突の手応えが無かった。そこで、重い玉が壁にぶつかる音 (`sfx_rebound_impact_*`) を作り、その 0.03 秒後ろに弾ける音を重ねた
  - どちらも段階ごとに 4 本の候補から選んだ。振幅 0.999 以上の標本がある候補は選んでいない。ぶつかる音は、250 Hz 以下の割合が 84〜88% の物を選んだ (当たりの音 `hit` は 85%)
  - 重ねる時は、前後の −60 dB 以下を切り、2 つの最大の音量を揃えてから、弾ける音を 10 dB 下げた。4 dB 下げただけでは、1 回目と 2 回目で弾ける音の方が多く聞こえた (250 Hz 以下の割合が 32%・28%)。10 dB 下げると 49%・57%・85% になった
  - 重ねた後の最大の音量は、段階ごとに −5・−3・−1 dBFS に揃えた。生成したままでは 3 回目が一番小さかった
  - 重ねる台本は NS-design の `ui-assets/sounds-2026-11-18/work/workflows/mix_impact_launch.py`。本人がスピーカーで聞いて選んだ
- 画面の遷移の音 3 本 (2026-12-04) は、どれも 4 本の候補から選んだ。振幅 0.999 以上の標本はどの候補にも無い。耳では聞いていない
  - 決定の音と刻みの音は、どの候補も 0.9 秒あたりから −60 dB を超える小さな音が残り、`silenceremove` では切れなかった。音の本体が終わった後 (決定は 0.2 秒、刻みは 0.04 秒で −60 dB を下回る) の所で切った
  - 決定の音は、立ち上がり (最大の 76% に届くまで) が 5〜6 ミリ秒で揃ったので、2 つ目の山が一番大きく最大の音量も一番大きい 4 本目 (−2.6 dBFS) を選んだ。0.30 秒で切り、最後の 20 ミリ秒を小さくした
  - 刻みの音は、4 フレームごとに鳴らすので、1 回が 4 フレーム (60 fps で 67 ミリ秒) に収まる 0.05 秒で切り、最後の 10 ミリ秒を小さくした。最大の音量の一番大きい 1 本目 (−18.1 dBFS) を選び、音量はそのままにした
  - クリアの音は、立ち上がりが一番短く (28 ミリ秒) 前後の −60 dB 以下を切った後が一番長い 3 本目を選んだ。生成したままでは −10.5 dBFS で決定の音より小さかったので、最大を −3 dBFS に上げた
- 曲は 3 本の候補から、後ろの無音が一番遅く始まる物 (87.39 秒) を選んだ。120 BPM・4 拍子の小節の切れ目の 86.0 秒で切った。ループのつなぎ目が滑らかかは聞いて確かめていない
- 曲の MS-ADPCM は、fmt の `cbSize` が 32・係数が標準の 7 つ・`wSamplesPerBlock` (500) が `nBlockAlign` (512) から出る値と同じ・データの長さが `nBlockAlign` の倍数 (8256 ブロック) である事を、ファイルを読んで確かめた
- 曲は初め 1 ブロック 1012 標本 (1024 バイト) で作っていた。XAudio2 の MS-ADPCM が受け付けるのは 1 ブロック 32〜512 標本なので、鳴らす時にソースボイスを作れず止まった (2026-10-28)。元の FLAC から ffmpeg の `adpcm_ms` で `-block_size 512` (500 標本) に作り直した。ffmpeg はブロックのバイト数を 2 の累乗しか受けないので 512 標本にはできない。86.0 秒の 4,128,000 標本は 500 で割り切れ、XAudio2 の「ループの長さは 1 ブロックの標本の数の倍数」も満たす。ffmpeg が `nAvgBytesPerSec` に 16000 を書いたので、48000 ÷ 500 × 512 = 49152 に書き直した
- 1 ブロック 500 標本の曲でも、Game.exe が起動して曲を鳴らす時に XAudio2 の `CreateSourceVoice` が 0x88960001 を返し、止まった (2026-11-01)。MS-ADPCM をやめ、そのファイルを ffmpeg の `pcm_s16le` で 16 ビットの PCM に変えた。長さは 4,128,000 標本のままで、大きさは約 16.5 MB になった。出荷の WAV が全部 XAudio2 でソースボイスを作れる事は、テスト `SoundAssetTest.ShippedSoundsCreateXAudio2Voice` が確かめる
- XAudio2 の `CreateSourceVoice` に 1 ブロックの標本の数を 16 通り渡して実測すると、成功したのは 32・64・128・256・512 だけだった (2026-11-02、モノラルとステレオ。判断 719)。上の「32〜512 標本」は範囲が広すぎた。`SoundClip` はこの 5 つ以外の MS-ADPCM を読む時に断る

## 作ったモデルとプロンプト

### 効果音: Stable Audio 3 Small SFX

- モデル: `Comfy-Org/stable-audio-3` の `stable_audio_3_small_sfx.safetensors`。文の読み取りは `t5gemma_b_b_ul2.safetensors`
- KSampler: steps 8・cfg 1.0・lcm・simple・denoise 1.0。シード 20261026 で 1 回に 4 本 (候補の番号 `_00001`〜`_00004`)
- 否定の文: `music, melody, vocals, speech, noise, hiss, reverb tail`

| 名前 | 秒 | プロンプト |
|---|---|---|
| `hit` | 2.0 | `punchy cartoon impact hit, two rubber balls colliding hard, snappy bouncy thump with a bright pop, short one-shot game sound effect, dry, close` |
| `jump` | 1.5 | `short cartoon jump sound effect, quick springy whoosh going upward, light and bouncy, one-shot game sound effect, dry, close` |
| `land` | 1.5 | `short soft landing thud on the ground, light body impact with a little dust, one-shot game sound effect, dry, close` |
| `goal` | 4.0 | `short bright victory jingle for reaching the goal, cheerful chimes and sparkling fanfare, one-shot game sound effect` |
| `fall` | 3.0 | `cartoon falling sound effect, descending whistle dropping away into the distance, one-shot game sound effect` |
| `rebound` | 2.0 | `springy rebound boing, bouncing off a wall with an elastic snap and a quick whoosh, one-shot game sound effect, dry, close` |
| `water_splash` | 1.5 | `small water splash, a light object plopping into calm water, single short plop with a few droplets, one-shot game sound effect, dry, close` |

連続の成功の音は、ぶつかる音と弾ける音を別々に作った。どれも 1.5 秒で、否定の文に `bell, chime` を足した。ぶつかる音はシード 20261119、弾ける音はシード 20261118。

| 候補の名前 | プロンプト |
|---|---|
| `sfx_rebound_impact_1` | `instant punchy impact hit, a heavy rubber ball slamming hard into a wall, deep thump with a sharp snappy crack, no silence before the sound, one-shot game sound effect, dry, close` |
| `sfx_rebound_impact_2` | `instant very hard impact hit, a heavy rubber ball smashing into a wall, deeper booming thump with a loud sharp crack and a short bounce, no silence before the sound, one-shot game sound effect, dry, close` |
| `sfx_rebound_impact_3` | `instant massive impact hit, a heavy rubber ball crashing into a wall at full speed, huge booming thump with an explosive crack and a burst, most powerful, no silence before the sound, one-shot game sound effect, dry, close` |
| `sfx_rebound_launch_1` | `instant springy rebound launch, a rubber ball snapping off a wall with a sharp elastic boing and a quick whoosh, no silence before the sound, one-shot game sound effect, dry, close` |
| `sfx_rebound_launch_2` | `instant hard springy rebound launch, a rubber ball slamming and snapping off a wall with a stronger elastic boing and a faster brighter whoosh, no silence before the sound, one-shot game sound effect, dry, close` |
| `sfx_rebound_launch_3` | `instant powerful springy rebound launch, a rubber ball blasting off a wall with an explosive elastic snap and a fast rising whoosh, very energetic, no silence before the sound, one-shot game sound effect, dry, close` |

画面の遷移の音は、否定の文は初めの物と同じで、シード 20261204。ComfyUI の `EmptyLatentAudio` は 1.0 秒より短い長さを受け付けないので、刻みの音も 1.0 秒で作ってから切った。

| 名前 | 秒 | プロンプト |
|---|---|---|
| `ui_decide` | 1.0 | `bright clear menu confirm sound, a crisp two-note rising chime blip, cheerful and decisive, instant attack, no silence before the sound, short one-shot game ui sound effect, dry, close` |
| `ui_count_tick` | 1.0 | `tiny soft ui tick, a very short light click blip for a score counter, subtle and gentle, instant attack, no silence before the sound, one-shot game ui sound effect, dry, close` |
| `ui_clear` | 1.5 | `short bright stage clear sound, a quick rising sparkling chord stinger, triumphant and satisfying, instant attack, no silence before the sound, one-shot game ui sound effect, dry, close` |

### 曲: ACE-Step 1.5 turbo

- モデル: `Comfy-Org/ace_step_1.5_ComfyUI_files` の `ace_step_1.5_turbo_aio.safetensors`
- tags: `instrumental, upbeat playful video game background music, bouncy synth bass, plucky marimba, light electronic drums, cheerful and energetic, steady groove, seamless loop, no vocals`
- lyrics は `[instrumental]`。bpm 120・拍子 4・C major・90 秒・cfg_scale 2.0・temperature 0.85・top_p 0.9
- KSampler: steps 8・cfg 1.0・euler・simple。シード 20261027
- 音を下げずに作ると音割れしたので、保存の前に −6 dB 下げた

ワークフローの全部と測った表は、NS-design の `ui-assets/sounds-2026-10-26/` にある (`report.md`・`work/`)。連続の成功の音の候補とワークフローは `ui-assets/sounds-2026-11-18/` にある (`sfx/`・`work/workflows/`)。使ったのは `sfx_rebound_impact_*` と `sfx_rebound_launch_*` の 12 本ずつで、`sfx_rebound_success_*` の 12 本は使わなかった鐘の音。画面の遷移の音の候補 12 本 (メタデータを消した FLAC) とワークフローは NS-design の `sounds-2026-12-04/` にある (`work/make_ui.py`・`work/measure.py`)。

## ライセンス

`hit`〜`rebound_success_3` と `ui_decide`・`ui_count_tick`・`ui_clear` は Stable Audio 3 Small SFX で作った音で、下の Stability AI Community License の注意に当たる。`bgm_course` は ACE-Step 1.5 で作った。

### Stable Audio 3 Small SFX — Stability AI Community License Agreement

出どころ: https://stability.ai/community-license-agreement (Last Updated: July 5, 2024)

- 年の売り上げが 100 万ドル未満なら無料で使える: "this Agreement preserves free access to the Models for people or organizations generating annual revenue of less than US $1,000,000" (I)
- **商用で使う時は Stability AI への登録が要る。** 年の売り上げが 100 万ドルを超えると許可が切れる: "If You are using or distributing the Stability AI Materials for a Commercial Purpose, You must register with Stability AI. If at any time You or Your Affiliate(s) ... generate more than USD $1,000,000 in annual revenue ... any licenses granted to You under this Agreement shall terminate as of such date." (III)
  - 商用でない例として "personal use (i.e., hobbyist) or evaluation and testing" が挙がっている。Steam で売る時は登録が要る
- 作った音は作った人の物で、モデルの派生物に入らない: "You own any outputs generated from the Models or Derivative Works to the extent permitted by applicable law." (IV.c.(iii))・"but do not include the output of any Model."
- 配る時の表示: 素材かそれを使う製品を配る時は、本文の写しを付け、"This Stability AI Model is licensed under the Stability AI Community License, Copyright © Stability AI Ltd. All Rights Reserved" を残し、"Powered by Stability AI" を目立つ所に出す (IV.a)。作った音だけを配る時にこれが要るかは、本文からははっきりしない。売る前に確かめる
- 作った音で、生成 AI の基盤のモデルを作る・良くする事はしない (IV.b)
- 文の読み取りの T5Gemma は Gemma Terms of Use (https://ai.google.dev/gemma/terms): "Google claims no rights in Outputs you generate using Gemma." (3.3)

### ACE-Step 1.5 — MIT

出どころ: https://raw.githubusercontent.com/ace-step/ACE-Step-1.5/main/LICENSE

- 条件は、モデルの写しを配る時に著作権の表示 "Copyright (c) 2026 ACEStep" と許可の文を付ける事だけ。作った曲の扱いは書かれていない
