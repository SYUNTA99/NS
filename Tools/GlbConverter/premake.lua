local root = _MAIN_SCRIPT_DIR
local here = path.getdirectory(_SCRIPT)

group "_Tools"
project "GlbConverter"
    kind "ConsoleApp"
    location (root .. "/build/GlbConverter")
    targetdir (root .. "/" .. bindir .. "/%{prj.name}")
    objdir (root .. "/" .. objdir_base .. "/%{prj.name}")
    files { here .. "/main.cpp", here .. "/GlbConverter.h" }
    includedirs { root .. "/Source/ThirdParty/cgltf", root .. "/Source/ThirdParty/magic_enum/include" }
    defines { "NS_GLB_CONVERTER_APP" }
    links { "NSlib" }

    -- 開発構成のコンテンツルートはリポジトリ。最初のビルドで変換済み素材を用意する。
    filter "configurations:Debug or Development or GameDebug"
        postbuildcommands {
            'python "%{wks.location}/../Tools/GlbConverter/convert_glb.py" "%{cfg.buildtarget.abspath}" "%{wks.location}/../Assets"'
        }
    filter {}
    applyCommonBuildOptions()
group ""
