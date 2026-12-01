# M5GFX Cpp 模拟器

## 工具链：

- **macOS:**  `brew install sdl2 cmake make`  
- **Ubuntu:**  `sudo apt install build-essential cmake libsdl2-dev`  

项目使用 CMake 3.21 或更高版本、支持 C++20 的编译器和 Python 3.8 或更高版本。模拟器使用固件锁定的 MooncakeUI 版本。先在仓库根目录执行 `python3 fetch_repos.py` 拉取共享组件。构建会用 Python 生成与固件共用的启动引导素材。 [MooncakeUI 组件](../repos.json)

## 拉取依赖：

```bash
python3 ./fetch_repos.py
```

## 编译：

```bash
mkdir build && cd build
```

```bash
cmake .. && make -j20
```

## 显示诊断

在 `simu/` 下执行 `./build/m5gfx_cpp_simulator --display-probe`。窗口会循环显示静态、局部运动和全屏刷新三个阶段，终端输出帧率、脏区和提交统计。

## Launcher 性能对照

用 `cmake -S . -B build/launcher-profile -DSTOPWATCH_LAUNCHER_PROFILE=ON` 和 `cmake --build build/launcher-profile --parallel` 构建测试版。运行 `./build/launcher-profile/m5gfx_cpp_simulator > build/launcher-profile.log`，脚本跑完后关闭窗口。可用 `python3 ../tools/launcher_perf.py compare build/launcher-profile.log` 查看统计，也可传入多个同环境的日志对照。C152 屏幕传输耗时需在实机测试。
