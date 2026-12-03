local root = _MAIN_SCRIPT_DIR
local here = path.getdirectory(_SCRIPT)

group "_Tools"
project "AssetConverter"
    kind "ConsoleApp"
    location (root .. "/build/AssetConverter")
    targetdir (root .. "/" .. bindir .. "/%{prj.name}")
    objdir (root .. "/" .. objdir_base .. "/%{prj.name}")
    files { here .. "/main.cpp" }
    links { "NSlib" }
    applyCommonBuildOptions()
group ""
