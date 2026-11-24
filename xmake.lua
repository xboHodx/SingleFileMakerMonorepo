--[[
  等价于 CMakeLists.txt 的 xmake 工程: 一个工程同时编译 SFXBG 与 SingleFileMaker,
  共用 common/ 下的公共代码。

  用法(Linux 交叉到 Windows):
      xmake f -p windows -a x64 --toolchain=mingw -c && xmake -j8
  用法(Windows + MSVC):
      xmake f -p windows -a x64 --toolchain=msvc -c && xmake -j8

  注意: 本文件按 xmake 2.9 写法编写, 编写时所在环境无法下载 xmake release, 未做实测;
        CMake 版本(CMakeLists.txt)已实测通过。
]]

set_project("SingleFileMakerSuite")
set_version("1.0.0")
set_languages("c++20")
set_encodings("utf-8")

local win_libs = {"cabinet", "comctl32", "ole32", "shell32", "shlwapi", "uuid"}

-- 公共静态库: 两个 exe 共用同一份实现
target("sfm_common")
    set_kind("static")
    add_files("common/src/*.cpp")
    add_includedirs("common/include", {public = true})
    if is_plat("windows") then
        add_syslinks(table.unpack(win_libs))
    end

-- 把一个 target 配成 Windows GUI 程序 (入口 wWinMain, 子系统 WINDOWS)
local function gui_app(t, srcdir)
    t:add_deps("sfm_common")
    t:add_includedirs(srcdir, {public = false})
    t:add_defines("UNICODE", "_UNICODE")
    if is_plat("windows") then
        t:add_syslinks(table.unpack(win_libs))
        if is_toolchain("mingw") then
            t:add_ldflags("-municode", "-mwindows", {force = true})
            -- 静态链接 C++ 运行时, 生成物不依赖 libstdc++-6.dll
            t:add_ldflags("-static", "-static-libgcc", "-static-libstdc++", {force = true})
            t:add_cxflags("-ffunction-sections", "-fdata-sections")
            t:add_ldflags("-Wl,--gc-sections", {force = true})
        elseif is_toolchain("msvc") then
            t:add_ldflags("/SUBSYSTEM:WINDOWS", "/ENTRY:wWinMainCRTStartup", {force = true})
            t:set_runtimes("MT")
        end
    end
end

target("SFXBG")
    set_kind("binary")
    add_files("SFXBG/*.cpp")
    gui_app(target, "SFXBG")

target("SingleFileMaker")
    set_kind("binary")
    add_files("SingleFileMaker/*.cpp")
    gui_app(target, "SingleFileMaker")

    -- 两个 exe 放同一目录; 再生成带版本资源的 SingleFileMaker111.exe (= merge.cmd 的 copy /b)
    after_build(function (t)
        local dir = t:targetdir()
        local out = path.join(dir, "SingleFileMaker111.exe")
        local w = io.open(out, "wb")
        for _, f in ipairs({t:targetfile(), "SingleFileMaker/split.txt", "SingleFileMaker/version.res"}) do
            local r = io.open(f, "rb")
            w:write(r:read("*a"))
            r:close()
        end
        w:close()
        print("merged: %s", out)
    end)
