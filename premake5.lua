--============================================================================
-- premake5.lua
-- NS プロジェクト構成
--============================================================================

-- compile_commands.json生成モジュール
require "Tools/premake5/modules/export-compile-commands/export-compile-commands"

--============================================================================
-- ワークスペース
--============================================================================
workspace "NS"
    configurations { "Debug", "Development", "GameDebug", "GameRelease" }
    platforms { "x64" }
    location "build"

    language "C++"
    cppdialect "C++20"
    characterset "Unicode"

    -- 例外は使わない方針。 /EHs-c- と _HAS_EXCEPTIONS=0 を依存も含む全 project に揃える。
    -- _HAS_EXCEPTIONS は標準ライブラリの型の定義を変えるので、 lib ごとに食い違うとリンカが検出しないまま定義が 2 通りになる
    exceptionhandling "Off"

    -- 全プロジェクト共通 include root = "Source/"
    includedirs { "Source" }

    -- Windows 共通定義 (全プロジェクト共通)
    --   ThirdParty (spdlog 等) からの transitive <windows.h> でも NOMINMAX が確実に効くよう
    --   コマンドライン /D で global 伝搬させる (header 経由では取りこぼし発生)
    defines {
        "_WIN32_WINNT=0x0A00",
        "WIN32_LEAN_AND_MEAN",
        "NOMINMAX",
        "UNICODE",
        "_UNICODE",
        -- ImGui の設定を NS 側のファイルに置き、ThirdParty の imconfig.h を元の形に保つ。
        -- ImGui の設定は ImGui を読む全部の .cpp で揃える必要があるので、全プロジェクトに付ける
        'IMGUI_USER_CONFIG="NSlib/UI/ImGuiConfig.h"'
    }

    -- Profile build opt-in: 環境変数 NS_ENABLE_PROFILING=1 で有効化。
    -- NS_SCOPED_TIMER が clock.h で何もしない実装から ScopedTimer 展開に切替わる。
    -- 通常 build では未定義 = profiling マクロは ((void)0) で 0 overhead。
    -- Tools\@build_profile.cmd 経由で 1 cmd 実行可能。
    if os.getenv("NS_ENABLE_PROFILING") == "1" then
        defines { "NS_ENABLE_PROFILING" }
        print("[premake5] NS_ENABLE_PROFILING enabled — profile build")
    end

    --------------------------------------------------------------------------
    -- 構成別設定
    --   - NSlib 層列の最適化を構成デフォルトとし、Game.exe 固有調整は
    --     Game プロジェクト側で filter override する
    --------------------------------------------------------------------------
    filter "configurations:Debug"
        defines {
            "NS_BUILD_DEBUG",
            "NS_EDITOR_ENABLED=1",
            "NS_LOG_LEVEL=0",          -- Trace+
            "NS_ENABLE_ASSERT=1",
            "_ITERATOR_DEBUG_LEVEL=2", -- フルチェック
            "DEBUG", "_DEBUG"
        }
        symbols "On"
        optimize "Off"
        runtime "Debug"

    filter "configurations:Development"
        defines {
            "NS_BUILD_DEV",
            "NS_EDITOR_ENABLED=1",
            "NS_LOG_LEVEL=1",          -- Debug+
            "NS_ENABLE_ASSERT=1",
            "_ITERATOR_DEBUG_LEVEL=0",
            "NDEBUG"
        }
        symbols "On"
        optimize "On"
        runtime "Release"

    filter "configurations:GameDebug"
        -- ns.lib は -O2、Game.exe は -O0（Game プロジェクト側で上書き）
        defines {
            "NS_BUILD_GAMEDEBUG",
            "NS_EDITOR_ENABLED=1",
            "NS_LOG_LEVEL=1",
            "NS_ENABLE_ASSERT=1",
            "_ITERATOR_DEBUG_LEVEL=1", -- 境界チェックのみ
            "NDEBUG"
        }
        symbols "On"
        optimize "On"
        runtime "Release"

    filter "configurations:GameRelease"
        defines {
            "NS_BUILD_RELEASE",
            "NS_EDITOR_ENABLED=0",
            "NS_LOG_LEVEL=4",          -- Error/Fatal のみ
            "NS_ENABLE_ASSERT=0",
            "_ITERATOR_DEBUG_LEVEL=0",
            "NDEBUG", "NS_SHIPPING"
        }
        symbols "Off"
        optimize "Full"
        runtime "Release"
        flags { "LinkTimeOptimization", "MultiProcessorCompile" }

    filter "platforms:x64"
        architecture "x64"

    filter {}

--============================================================================
-- 共通変数
--============================================================================
outputdir = "%{cfg.buildcfg}-%{cfg.system}-%{cfg.architecture}"
bindir = "build/bin/" .. outputdir
objdir_base = "build/obj/" .. outputdir

-- 共通 build options (全 NSlib 層 / Game / Tests project で使用)
function applyCommonBuildOptions()
    warnings "Extra"
    -- flags { "FatalWarnings" }  -- build 安定後に有効化
    -- 実行時型情報は使わない方針。 /GR- で切り、 dynamic_cast / 多態 typeid の使用 (C4541) は error で弾く
    rtti "Off"
    -- 例外は workspace で切ってある。 try / catch (C4530) も error で弾く。 throw だけの行には MSVC が警告を出さないので、 ここでは止まらない
    fatalwarnings { "4541", "4530" }
    buildoptions { "/utf-8", "/permissive-", "/FS" }
    linkoptions { "/ignore:4006" }
end

require "Tools/premake5/modules/nslib"

-- Jolt の定義。 jolt project と Jolt を include する全 project が必ず呼ぶ。
-- 定義が食い違うと RegisterTypes が起動時に Trace を出して abort する。 照合されるのは 11 個
-- (JPH_DOUBLE_PRECISION / JPH_CROSS_PLATFORM_DETERMINISTIC / JPH_FLOATING_POINT_EXCEPTIONS_ENABLED /
--  JPH_PROFILE_ENABLED / JPH_EXTERNAL_PROFILE / JPH_DEBUG_RENDERER / JPH_DISABLE_TEMP_ALLOCATOR /
--  JPH_DISABLE_CUSTOM_ALLOCATOR / JPH_OBJECT_LAYER_BITS / JPH_ENABLE_ASSERTS / JPH_OBJECT_STREAM)。
-- 既定のまま使う物は書かない。 書けば両側で書き忘れる余地が増える
function applyJoltDefines()
    -- NS_ENABLE_ASSERT と同じ構成で入れる
    filter { "configurations:Debug or Development or GameDebug" }
        defines { "JPH_ENABLE_ASSERTS" }
    filter {}
end

--============================================================================
-- DirectXTK 必要サブセット (StaticLib)
--   NS が使う 4 機能: CommonStates / DDSTextureLoader /
--   WICTextureLoader / Audio。 Effects / SpriteBatch / GeometricPrimitive 等は精
--   コンパイル済 HLSL (`.inc`) を要求するため exclude。
--   pch.h が Windows.h まで巻き込むため、 本体に汚染を持ち込まないように
--   隔離した独立プロジェクトとしてビルドする。
--   Solution Explorer では _ThirdParty フォルダへ畳み、自作の層と混ざらないようにする。
--============================================================================
group "_ThirdParty"

project "directxtk"
    kind "StaticLib"
    location "build/directxtk"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        -- PCH (DirectXTK 標準パターン、 各 .cpp が冒頭で `#include "pch.h"`)
        "Source/ThirdParty/DirectXTK/Src/pch.cpp",
        "Source/ThirdParty/DirectXTK/Src/pch.h",
        -- NS が利用する最小サブセット
        "Source/ThirdParty/DirectXTK/Src/CommonStates.cpp",
        "Source/ThirdParty/DirectXTK/Src/DDSTextureLoader.cpp",
        "Source/ThirdParty/DirectXTK/Src/WICTextureLoader.cpp",
        -- 上記 .cpp が依存する内部ヘッダ
        "Source/ThirdParty/DirectXTK/Src/DDS.h",
        "Source/ThirdParty/DirectXTK/Src/LoaderHelpers.h",
        "Source/ThirdParty/DirectXTK/Src/PlatformHelpers.h",
        -- Audio 層が使う XAudio2 の包み。 ループと一度鳴らし切る音と、 WAV の読み込み
        "Source/ThirdParty/DirectXTK/Inc/Audio.h",
        "Source/ThirdParty/DirectXTK/Audio/AudioEngine.cpp",
        "Source/ThirdParty/DirectXTK/Audio/SoundEffect.cpp",
        "Source/ThirdParty/DirectXTK/Audio/SoundEffectInstance.cpp",
        "Source/ThirdParty/DirectXTK/Audio/SoundCommon.cpp",
        "Source/ThirdParty/DirectXTK/Audio/SoundCommon.h",
        "Source/ThirdParty/DirectXTK/Audio/WAVFileReader.cpp",
        "Source/ThirdParty/DirectXTK/Audio/WAVFileReader.h",
        "Source/ThirdParty/DirectXTK/Audio/WaveBank.cpp",
        "Source/ThirdParty/DirectXTK/Audio/WaveBankReader.cpp",
        "Source/ThirdParty/DirectXTK/Audio/WaveBankReader.h",
        "Source/ThirdParty/DirectXTK/Audio/SoundStreamInstance.cpp",
    }

    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/DirectXTK/Src",  -- "pch.h" 解決用
        "Source/ThirdParty/DirectXTK/Audio"
    }

    -- DirectXTK 標準の pch.h を PCH 化 (各 .cpp が冒頭で `#include "pch.h"` 済)
    pchheader "pch.h"
    pchsource "Source/ThirdParty/DirectXTK/Src/pch.cpp"

    warnings "Off"
    buildoptions { "/utf-8", "/FS" }

--============================================================================
-- Jolt Physics (StaticLib)
--   剛体と当たり判定。 Physics 層が使う。
--   vendoring したのはライブラリ本体 (Jolt/) だけで、 Samples / UnitTests / Docs は入れていない。
--   定義は applyJoltDefines() に集約する。 jolt と使う側で食い違うと起動時に abort する。
--============================================================================
project "jolt"
    kind "StaticLib"
    location "build/jolt"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/ThirdParty/JoltPhysics/Jolt/**.h",
        "Source/ThirdParty/JoltPhysics/Jolt/**.inl",
        "Source/ThirdParty/JoltPhysics/Jolt/**.cpp",
    }

    -- Jolt の内部 include は "Jolt/..." 形式。 起点は Jolt/ の 1 つ上
    includedirs { "Source/ThirdParty/JoltPhysics" }

    applyJoltDefines()

    warnings "Off"
    buildoptions { "/utf-8", "/FS" }

--============================================================================
-- Effekseer 1.80.7 (StaticLib)
--   衝突の視覚効果の生成と再生。 Graphics 層が使う。
--   vendoring したのは実行時に要る物だけで、 ツール・他の描画 API・CMake 設定・シェーダーの原本 (.fx) は入れていない。
--   シェーダーはコンパイル済みの ShaderHeader/ を使うので、 ビルド中に fxc は走らない。
--   上流の CMake は本体 / 共通部 / DX11 部の 3 つの lib に分けるが、 使い手が Graphics だけなので 1 つにまとめる。
--   __EFFEKSEER_NETWORK_ENABLED__ は付けない。 付けるとエディタとの生編集のためにスレッドと winsock が入る。
--   ヘッダーはこの定義と SIMD の選択 (/arch で決まる) で分岐する。 どちらも使う側と揃えるため、 ここにも使う側にも書かない
--============================================================================

-- 上流の include の起点は 3 つの lib のルート。 兄弟へは "../3rdParty/..." のように起点から 1 段上がって辿る。
-- Effekseer の型は Graphics の公開ヘッダ (EffectSystem.h) へ出す方針なので、 それを読む project も同じ起点を入れる
effekseerIncludeDirs = {
    "Source/ThirdParty/Effekseer/Effekseer",
    "Source/ThirdParty/Effekseer/EffekseerRendererCommon",
    "Source/ThirdParty/Effekseer/EffekseerRendererDX11",
}

project "effekseer"
    kind "StaticLib"
    location "build/effekseer"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/ThirdParty/Effekseer/Effekseer/**.h",
        "Source/ThirdParty/Effekseer/Effekseer/**.cpp",
        "Source/ThirdParty/Effekseer/EffekseerRendererCommon/**.h",
        "Source/ThirdParty/Effekseer/EffekseerRendererCommon/**.cpp",
        "Source/ThirdParty/Effekseer/EffekseerRendererDX11/**.h",
        "Source/ThirdParty/Effekseer/EffekseerRendererDX11/**.cpp",
        -- DX11 部が .efkmat を実行時に HLSL へ起こすのに使う。 上流も DX11 部の lib に焼き込んでいる
        "Source/ThirdParty/Effekseer/EffekseerMaterialCompiler/**.h",
        "Source/ThirdParty/Effekseer/EffekseerMaterialCompiler/**.cpp",
        "Source/ThirdParty/Effekseer/3rdParty/stb_effekseer/**.h",
    }

    includedirs(effekseerIncludeDirs)

    warnings "Off"
    buildoptions { "/utf-8", "/FS" }

--============================================================================
-- ヘッダだけの依存 (Utility)
--   ビルドする物が無く、 使う側が includedirs で読むだけ。 同梱の依存を Solution Explorer に
--   全部並べるために、 何もビルドしないプロジェクトとして置く。 リンクにもビルド順にも関わらない
--   cgltf の実装は GlbConverter と glTF の入力を検証するテストでコンパイルする。
--============================================================================
local headerOnlyLibraries = {
    { name = "cgltf", headers = { "Source/ThirdParty/cgltf/**.h" } },
    { name = "magic_enum", headers = { "Source/ThirdParty/magic_enum/include/**.hpp" } },
    { name = "nlohmann", headers = { "Source/ThirdParty/nlohmann/**.hpp" } },
    { name = "spdlog", headers = { "Source/ThirdParty/spdlog/include/**.h" } },
}
for _, library in ipairs(headerOnlyLibraries) do
    project(library.name)
        kind "Utility"
        location ("build/" .. library.name)
        files(library.headers)
end

--============================================================================
-- 描画の低層と共通描画は別々の静的ライブラリとしてビルドする。
--============================================================================
group ""

project "D3D11"
    kind "StaticLib"
    location "build/D3D11"
    -- Windows SDK の d3d11.lib と区別する。
    targetname "NSlibD3D11"
    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")
    files {
        "Source/NSlib/D3D11/**.h",
        "Source/NSlib/D3D11/**.cpp",
        "Source/ThirdParty/DirectXTex/ScreenGrab/ScreenGrab11.h",
        "Source/ThirdParty/DirectXTex/ScreenGrab/ScreenGrab11.cpp",
    }
    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/DirectXTex/DirectXTex",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
    }
    includedirs(effekseerIncludeDirs)
    defines { "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE", "SPDLOG_NO_EXCEPTIONS" }
    pchheader "NSlib/D3D11/D3D11Pch.h"
    pchsource "Source/NSlib/D3D11/D3D11Pch.cpp"
    buildoptions { '/FI"NSlib/D3D11/D3D11Pch.h"' }
    applyCommonBuildOptions()

project "CoreRender"
    kind "StaticLib"
    location "build/CoreRender"
    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")
    files {
        "Source/NSlib/CoreRender/**.h",
        "Source/NSlib/CoreRender/**.cpp",
    }
    includedirs {
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
    }
    includedirs(effekseerIncludeDirs)
    defines { "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE", "SPDLOG_NO_EXCEPTIONS" }
    dependson { "D3D11" }
    pchheader "NSlib/CoreRender/CoreRenderPch.h"
    pchsource "Source/NSlib/CoreRender/CoreRenderPch.cpp"
    buildoptions { '/FI"NSlib/CoreRender/CoreRenderPch.h"' }
    applyCommonBuildOptions()

--============================================================================
-- NSlib: 残りの層をまとめ、層ごとの PCH はファイル単位で当てる
--============================================================================
project "NSlib"
    kind "StaticLib"
    location "build/NSlib"
    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")
    files {
        "Source/NSlib/**.h",
        "Source/NSlib/**.cpp",
    }
    removefiles {
        "Source/NSlib/App/WinMain.cpp",
        "Source/NSlib/D3D11/**",
        "Source/NSlib/CoreRender/**",
    }
    vpaths {
        ["*"] = { "Source/NSlib/**" },
    }
    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        -- Audio 層が WAV の形式を確かめる SoundCommon.h を読み、それが Src の PlatformHelpers.h を読む
        "Source/ThirdParty/DirectXTK/Audio",
        "Source/ThirdParty/DirectXTK/Src",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/JoltPhysics"
    }
    includedirs(effekseerIncludeDirs)
    defines { "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE", "SPDLOG_NO_EXCEPTIONS" }
    applyJoltDefines()
    dependson { "CoreRender", "directxtk", "jolt", "effekseer" }
    filter "configurations:Debug or Development or GameDebug"
        dependson { "imgui" }
        includedirs { "Source/ThirdParty/imgui", "Source/ThirdParty/imgui/backends" }
    filter {}
    applyCommonBuildOptions()

--============================================================================
--============================================================================
-- Game (StaticLib) — ゲーム本体 (content / logic)
--   PlayerActor / Block / LevelPlayScene / Level / Theme 等。
--   editor を一切知らない (依存の向きは Editor → Game の一方向)。 出荷を含む全構成でビルド。
--   合成 Layer ::Game もここに置き、 editor から Game::Get() で参照できるようにする。
--============================================================================
group "Game"
project "Game"
    kind "StaticLib"
    location "build/Game"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/Game/**.h",
        "Source/Game/**.cpp"
    }
    -- GameMain.cpp (CreateApplication = 合成ルート) は exe 側。 Game からは除外する
    removefiles { "Source/Game/GameMain.cpp" }

    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/JoltPhysics",
    }
    includedirs(effekseerIncludeDirs)

    applyJoltDefines()

    defines {
        "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE",
        "SPDLOG_NO_EXCEPTIONS"
    }

    links { "NSlib" }

    -- Game の .cpp が使う安定 NSlib API を全 .cpp へ /FI 強制 include する (GameApp・EditorApp・Tests も同じ物を使う)。
    -- GamePch.cpp は Source/Game/**.cpp の glob で既に拾われる。 GamePch.h は
    -- include root (Source) 経由で全 .cpp から一意に解決できる論理名で渡す。
    pchheader "Game/GamePch.h"
    pchsource "Source/Game/GamePch.cpp"
    buildoptions { "/FI\"Game/GamePch.h\"" }

    applyCommonBuildOptions()

--============================================================================
-- Editor (StaticLib) — エディタモジュール (NS::Ed)
--   Editor / EditorController / EditorCamera / EditorMode /
--   GizmoEditor / LevelFileBrowser / LevelFilePaths。
--   NSlib + UI(ImGui) だけに依存し、 Game を読まない。 Game の型を知るのは
--   EditorApp の EditorMain.cpp だけ。
--   GameRelease では kind None で出荷から物理排除し、
--   「ゲーム本体は editor を知らない」をリンカで強制する。
--============================================================================
group "Editor"
project "Editor"
    kind "StaticLib"
    location "build/Editor"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/Editor/**.h",
        "Source/Editor/**.cpp"
    }
    -- EditorMain.cpp (Editor.exe の CreateApplication) は exe 側。 Editor からは除外する
    removefiles { "Source/Editor/EditorMain.cpp" }

    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/imgui",
        "Source/ThirdParty/imgui/backends",
        "Source/ThirdParty/JoltPhysics",
    }
    includedirs(effekseerIncludeDirs)

    applyJoltDefines()

    defines {
        "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE",
        "SPDLOG_NO_EXCEPTIONS"
    }

    links { "NSlib" }

    -- GameRelease では editor を丸ごとビルドしない (出荷から物理排除)
    filter "configurations:GameRelease"
        kind "None"
    filter {}

    -- Game の PCH は Game のヘッダを読むので、 NSlib だけを並べた Editor の PCH を使う
    -- (EditorPch.cpp は Source/Editor/**.cpp の glob で拾われる)
    pchheader "Editor/EditorPch.h"
    pchsource "Source/Editor/EditorPch.cpp"
    buildoptions { "/FI\"Editor/EditorPch.h\"" }

    applyCommonBuildOptions()

--============================================================================
-- Game 実行ファイル (WindowedApp) — 薄い合成ルート
--   GameMain.cpp (CreateApplication) のみ。 どの構成でも Editor をリンクしない。
--   出荷 (GameRelease) には imgui も積まない (ゲーム UI の UI 層は積む)。
--============================================================================
group "Game"
project "GameApp"
    kind "WindowedApp"
    location "build/GameApp"
    targetname "Game"

    targetdir (bindir)        -- exe は build/bin/<Config>/ 直下
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/Game/GameMain.cpp",
        "Source/NSlib/App/WinMain.cpp",
        -- Game 側 PCH を共有するため pchsource 用に取り込む
        "Source/Game/GamePch.cpp",
        -- パスの文字コードと長さの上限は起動時に決まるので、コードからは変えられない
        "Source/Game/Game.manifest"
    }

    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/JoltPhysics",
    }
    includedirs(effekseerIncludeDirs)

    applyJoltDefines()

    defines {
        "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE",
        "SPDLOG_NO_EXCEPTIONS"
    }

    links { "Game", "NSlib" }
    dependson { "GlbConverter" }

    -- Object の自己登録は NSlib モジュールの生成設定が保持する。
    -- Game 層の配置物のクラスも同じ理由で落ちる。Source/Game に足したクラスは
    -- 他のコードから型を参照されない限り Game.lib の中で未参照のまま残り、
    -- 対策が無いと登録ごと捨てられてエディタのヒエラルキーの追加メニューとパレットに出ない
    linkoptions { "/WHOLEARCHIVE:Game.lib" }

    -- 出荷 (GameRelease) のみ exe 隣へ Shaders/ Assets/ をコピーする (exe 相対で読込む配布レイアウト)
    -- 開発構成は FileSystem::ContentRoot() がリポ直下を直接読むためコピーしない (ビルド毎のコピーを排除)
    filter "configurations:GameRelease"
        postbuildcommands {
            '{MKDIR} "%{cfg.buildtarget.directory}/Shaders"',
            '{COPYDIR} "%{wks.location}/../Shaders" "%{cfg.buildtarget.directory}/Shaders"',
            '{MKDIR} "%{cfg.buildtarget.directory}/Assets"',
            '{COPYDIR} "%{wks.location}/../Assets" "%{cfg.buildtarget.directory}/Assets"',
            'python "%{wks.location}/../Tools/GlbConverter/convert_glb.py" "%{cfg.buildtarget.directory}/GlbConverter/GlbConverter.exe" "%{wks.location}/../Assets" "%{cfg.buildtarget.directory}/Assets"',
        }
    filter {}

    -- GameDebug: Game.exe のみ -O0 + symbols フル
    filter "configurations:GameDebug"
        optimize "Off"
    filter {}

    -- Game と同じ Game 側 PCH を共有する (GamePch.cpp は files に追加済)
    pchheader "Game/GamePch.h"
    pchsource "Source/Game/GamePch.cpp"
    buildoptions { "/FI\"Game/GamePch.h\"" }

    applyCommonBuildOptions()

--============================================================================
-- Editor 実行ファイル (WindowedApp) — エディタの合成ルート
--   EditorMain.cpp (CreateApplication) のみ。 Game と Editor を積む。
--   開発の構成だけで作り、 GameRelease では kind None で作らない。
--============================================================================
group "Editor"
project "EditorApp"
    kind "WindowedApp"
    location "build/EditorApp"
    targetname "Editor"

    targetdir (bindir)        -- exe は build/bin/<Config>/ 直下
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/Editor/EditorMain.cpp",
        "Source/NSlib/App/WinMain.cpp",
        -- Game 側 PCH を共有するため pchsource 用に取り込む
        "Source/Game/GamePch.cpp",
        -- パスの文字コードと長さの上限は起動時に決まるので、コードからは変えられない
        "Source/Game/Game.manifest"
    }

    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/imgui",
        "Source/ThirdParty/imgui/backends",
        "Source/ThirdParty/JoltPhysics",
    }
    includedirs(effekseerIncludeDirs)

    applyJoltDefines()

    defines {
        "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE",
        "SPDLOG_NO_EXCEPTIONS"
    }

    links { "Editor", "Game", "NSlib" }
    dependson { "GlbConverter" }

    -- Game.exe と同じ理由で、Game 層の配置物のクラスの自己登録をリンカに捨てさせない
    linkoptions { "/WHOLEARCHIVE:Game.lib" }

    filter "configurations:GameRelease"
        kind "None"
    filter {}

    -- Game と同じ Game 側 PCH を共有する (GamePch.cpp は files に追加済)
    pchheader "Game/GamePch.h"
    pchsource "Source/Game/GamePch.cpp"
    buildoptions { "/FI\"Game/GamePch.h\"" }

    applyCommonBuildOptions()

--============================================================================
-- テスト関連（ソリューションフォルダで非表示）
--============================================================================
group "_Tests"

--============================================================================
-- Dear ImGui (docking branch v1.92.6、 GameRelease 以外で build)
--   NS::UI 内部実装で使用、 GameRelease のみ link しない
--============================================================================
project "imgui"
    kind "StaticLib"
    location "build/imgui"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/ThirdParty/imgui/imgui.h",
        "Source/ThirdParty/imgui/imgui.cpp",
        "Source/ThirdParty/imgui/imgui_internal.h",
        "Source/ThirdParty/imgui/imconfig.h",
        "Source/ThirdParty/imgui/imgui_draw.cpp",
        "Source/ThirdParty/imgui/imgui_widgets.cpp",
        "Source/ThirdParty/imgui/imgui_tables.cpp",
        "Source/ThirdParty/imgui/imgui_demo.cpp",
        "Source/ThirdParty/imgui/backends/imgui_impl_win32.h",
        "Source/ThirdParty/imgui/backends/imgui_impl_win32.cpp",
        "Source/ThirdParty/imgui/backends/imgui_impl_dx11.h",
        "Source/ThirdParty/imgui/backends/imgui_impl_dx11.cpp",
        "Source/ThirdParty/imgui/imstb_textedit.h",
        "Source/ThirdParty/imgui/imstb_truetype.h",
        "Source/ThirdParty/imgui/imstb_rectpack.h",
    }

    includedirs {
        "Source/ThirdParty/imgui",
        "Source/ThirdParty/imgui/backends",
        -- NSlib/UI/ImGuiConfig.h が NS の Assert / Logger を取り込むので spdlog / magic_enum が要る
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
    }

    warnings "Off"
    buildoptions { "/utf-8", "/FS" }

    -- GameRelease では build しない (kind を None にして空 project 化)
    filter "configurations:GameRelease"
        kind "None"
    filter {}

--============================================================================
-- Google Test ライブラリ（Source/ThirdParty/ source drop）
--============================================================================
project "googletest"
    kind "StaticLib"
    location "build/googletest"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/ThirdParty/googletest/googletest/src/gtest-all.cc",
        "Source/ThirdParty/googletest/googlemock/src/gmock-all.cc"
    }

    includedirs {
        "Source/ThirdParty/googletest/googletest/include",
        "Source/ThirdParty/googletest/googletest",
        "Source/ThirdParty/googletest/googlemock/include",
        "Source/ThirdParty/googletest/googlemock"
    }

    -- Google Testの警告を無視
    warnings "Off"
    -- Tests 側 (/GR-) と実行時型情報の有無を揃え、 header と lib で経路が食い違わないようにする
    rtti "Off"
    buildoptions { "/utf-8", "/FS" }

--============================================================================
-- Tests 実行ファイル (ConsoleApp)
--   GoogleTest ベース、 NSlib 各層をリンクして個別モジュールをテスト
--============================================================================
project "NSlibLinkTests"
    kind "ConsoleApp"
    location "build/NSlibLinkTests"
    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")
    files { "Source/Tests/n_slib_test.cpp", "Source/Tests/test_main.cpp" }
    includedirs {
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/googletest/googletest/include",
        "Source/ThirdParty/JoltPhysics"
    }
    includedirs(effekseerIncludeDirs)
    applyJoltDefines()
    links { "googletest", "NSlib" }
    defines { "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE", "SPDLOG_NO_EXCEPTIONS" }
    filter "configurations:GameRelease"
        kind "None"
    filter {}
    applyCommonBuildOptions()

project "Tests"
    kind "ConsoleApp"
    location "build/Tests"

    targetdir (bindir .. "/%{prj.name}")
    objdir (objdir_base .. "/%{prj.name}")

    files {
        "Source/Tests/**.h",
        "Source/Tests/**.cpp",
        "Tools/GlbConverter/main.cpp",
        -- Game.cpp の Application と Window への依存は OnAttach / OnUpdate / OnRender の中だけなので、
        -- 開始シーンのパスの試験はそれらを呼ばずに済む。リンクは既に App を繋いでいる
        "Source/Game/Game.cpp",
        -- 単体の外枠は Esc の判断 ResolveEscape だけを試す。Application に触るのは OnAttach / OnUpdate の中だけ
        "Source/Game/StandaloneLayer.cpp",
        "Source/Editor/EditorCamera.cpp",
        -- EditorController は EnterPlay / EnterEdit / 値型 PlayMode の配線テストで参照する。
        -- Setup は Application::Get() を要求するため test では呼ばないが、 ctor / EnterPlay /
        -- EnterEdit / 値メンバ accessor の symbol が要るので .cpp を Tests に取り込む。
        "Source/Editor/EditorController.cpp",
        "Source/Editor/EditorControllerViewShapes.cpp",
        "Source/Editor/EditorControllerAssets.cpp",
        -- Game のアクター・シーン・部品と Undo Command は Application に依存しないので
        -- Tests project から直接 compile する。
        -- 登録のマクロ (NS_PLACEABLE・NS_SUBOBJ・NS_ACTION_ITEM) は静的初期化に載る。
        -- Tests が自分でコンパイルした obj はリンカが必ず取り込むので、ここへ足せば /WHOLEARCHIVE は要らない
        "Source/Game/Player/**.cpp",
        "Source/Game/Scene/**.cpp",
        "Source/Game/Stage/**.cpp",
        "Source/Game/Camera/**.cpp",
        "Source/Game/HitReaction/**.cpp",
        "Source/Game/Screen/**.cpp",
        "Source/Editor/Undo/**.cpp",
        -- editor のうち Application 非依存なものだけ取り込む (Editor は Application 依存のため除外)
        "Source/Editor/EditorActors.cpp",
        "Source/Editor/EditorMode.cpp",
        "Source/Editor/InspectorReflection.cpp",
        "Source/Editor/MaterialParamFields.cpp",
        "Source/Editor/ActorFileGenerator.cpp",
        "Source/Editor/AssetPicker.cpp",
        "Source/Editor/AssetPreview.cpp",
        "Source/Editor/AssetsPanel.cpp",
        "Source/Editor/InspectorPanel.cpp",
        "Source/Editor/GizmoEditor.cpp",
        "Source/Editor/GridMath.cpp",
        "Source/Editor/PlacementCatalog.cpp",
        "Source/Editor/LevelFileBrowser.cpp",
        "Source/Editor/LevelFilePaths.cpp",
        "Source/Editor/PlayControls.cpp",
        "Source/Editor/ActionTimelineEdit.cpp",
        "Source/Editor/ActionTimelinePanel.cpp",
        -- 終了の確認の問いと保存を試す。Application に触るのは Render の中だけ
        "Source/Editor/QuitModal.cpp",
        "Source/Editor/Timeline.cpp",
        "Source/Editor/TimelinePreview.cpp",
        "Source/Editor/ActionPreviewRun.cpp",
        "Source/Editor/ActionPreview.cpp",
        "Source/Editor/DockController.cpp",
        "Source/Editor/GameViewPanel.cpp",
        "Source/Editor/SceneViewPanel.cpp",
        "Source/Editor/ViewportSurface.cpp",
        "Source/Editor/Theme/**.cpp",
        -- Game の .cpp は GamePch、 Editor の .cpp は EditorPch の /FI 前提で NSlib include を持たない。
        -- GamePch は EditorPch の並びを全部含むので、同じソースを直接コンパイルする Tests は GamePch 1 つで足りる
        "Source/Game/GamePch.cpp"
    }

    includedirs {
        "Source/ThirdParty/googletest/googletest/include",
        "Source/ThirdParty/googletest/googlemock/include",
        "Source/ThirdParty/cgltf",
        "Tools/GlbConverter",
        "Source/ThirdParty/DirectXTK/Inc",
        "Source/ThirdParty/spdlog/include",
        "Source/ThirdParty/magic_enum/include",
        "Source/ThirdParty/JoltPhysics",
    }
    includedirs(effekseerIncludeDirs)

    applyJoltDefines()

    defines {
        "SPDLOG_WCHAR_TO_UTF8_SUPPORT", "SPDLOG_UTF8_TO_WCHAR_CONSOLE",
        "SPDLOG_NO_EXCEPTIONS"
    }

    -- Game と同じ GamePch を共有し、 strip 済ソースへ /FI で prelude を与える
    pchheader "Game/GamePch.h"
    pchsource "Source/Game/GamePch.cpp"
    buildoptions { "/FI\"Game/GamePch.h\"" }

    links { "googletest", "NSlib" }

    -- editor 構成の Tests は ImGui のヘッダも直接使う。実装のリンクは NSlib に集約する。
    filter "configurations:Debug or Development or GameDebug"
        dependson { "GlbConverter" }
        includedirs {
            "Source/ThirdParty/imgui",
            "Source/ThirdParty/imgui/backends",
        }
    filter {}

    -- 出荷 (GameRelease) ではテストをビルドしない。テストは Debug/Development/GameDebug の関心事で
    -- shipping 構成の成果物ではない。
    filter "configurations:GameRelease"
        kind "None"
    filter {}

    -- Skybox / Texture 等のテストは Shaders / Assets を実行時に exe 隣ディレクトリから
    -- 読み込むため、 Game.exe と同じ postbuild で出力先にコピーしておく。
    postbuildcommands {
        '{MKDIR} "%{cfg.buildtarget.directory}/Shaders"',
        '{COPYDIR} "%{wks.location}/../Shaders" "%{cfg.buildtarget.directory}/Shaders"',
        '{MKDIR} "%{cfg.buildtarget.directory}/Assets"',
        '{COPYDIR} "%{wks.location}/../Assets" "%{cfg.buildtarget.directory}/Assets"',
    }

    debugdir "."
    disablewarnings { "4244", "4834" }  -- テスト用: 暗黙変換、[[nodiscard]]無視

    applyCommonBuildOptions()

--============================================================================
-- Tools/<名前>/premake.lua を置いた道具は、 ここに名前を書かなくても一緒に建つ
--   道具の premake.lua から呼べるよう、 applyCommonBuildOptions / applyJoltDefines / effekseerIncludeDirs は local にしていない
--============================================================================
for _, toolScript in ipairs(os.matchfiles("Tools/*/premake.lua")) do
    include(toolScript)
end
