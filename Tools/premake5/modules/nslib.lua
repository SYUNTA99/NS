-- NSlib を使う側のリンクの設定。生成の時に、使う側が links { "NSlib" } と書くだけで済むよう、層のプロジェクトへ広げる
-- 層の名前は premake5.lua の nslibLayer が定義した順に足す。広げるのは全部のスクリプトを読んだ後なので、全部の層が揃っている
nslibLayers = {}
local layers = nslibLayers
-- 層が使う外部ライブラリ。実行ファイルだけがリンクする
local bundled = { "directxtk", "jolt", "effekseer", "imgui" }

premake.override(premake.project, "bake", function(base, prj)
    base(prj)

    for cfg in premake.project.eachconfig(prj) do
        if cfg.kind == "StaticLib" and table.contains(cfg.links or {}, "NSlib") then
            -- ビルドの順だけを付け、層の中身を自分の .lib へ写さない。写すと実行ファイルで重複定義になる
            local remaining = {}
            local dependencies = table.shallowcopy(cfg.dependson or {})
            for _, name in ipairs(cfg.links or {}) do
                if name == "NSlib" then
                    for _, layer in ipairs(layers) do
                        table.insert(dependencies, layer)
                    end
                else
                    table.insert(remaining, name)
                end
            end
            cfg.links = remaining
            cfg.dependson = dependencies
        elseif (cfg.kind == "ConsoleApp" or cfg.kind == "WindowedApp") and table.contains(cfg.links or {}, "NSlib") then
            -- CoreObject の自己登録の翻訳単位はどこからも参照されないので、リンカに捨てさせない
            local options = table.shallowcopy(cfg.linkoptions or {})
            table.insert(options, "/WHOLEARCHIVE:NSlibCoreObject.lib")
            cfg.linkoptions = options
            local libraries = {}
            for _, name in ipairs(cfg.links) do
                if name == "NSlib" then
                    for _, layer in ipairs(layers) do
                        table.insert(libraries, layer)
                    end
                else
                    table.insert(libraries, name)
                end
            end
            for _, name in ipairs(bundled) do
                if name ~= "imgui" or cfg.buildcfg ~= "GameRelease" then
                    if not table.contains(libraries, name) then
                        table.insert(libraries, name)
                    end
                end
            end
            cfg.links = libraries
        end
    end
end)
