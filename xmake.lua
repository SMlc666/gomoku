-- 设置构建模式为Debug和Release
add_rules("mode.debug", "mode.release")

-- 添加对pybind11的依赖，xmake会自动下载和管理
add_requires("pybind11")

set_languages("c++17")

-- 定义我们的目标：一个名为gomoku_core的Python模块
target("gomoku_core")
    -- 我们要编译成一个动态链接库（在Windows上是.pyd，Linux上是.so）
    set_kind("shared")
    -- pybind11要求我们定义这个宏
    add_defines("PYBIND11_USE_SMART_HOLDER_AS_DEFAULT")

    -- 添加所有在src目录下的cpp文件到编译列表
    add_files("src/*.cpp")

    -- 添加pybind11的包配置，这会自动处理包含目录和链接库
    add_packages("pybind11")

    -- 在构建后，将编译好的模块复制并重命名为Python期望的模块名
    after_build(function (target)
        -- 在Windows上，Python模块的扩展名是 .pyd
        local extension = ".pyd"
        -- 在其他系统（Linux, macOS）上，通常是 .so
        if not is_plat("windows") then
            extension = ".so"
        end
        local targetfile = target:targetfile()
        os.cp(targetfile, path.join(os.scriptdir(), "gomoku_core" .. extension))
        print("built and copied to " .. path.join(os.scriptdir(), "gomoku_core" .. extension))
    end)
    