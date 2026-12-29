# SmartPalm

**手掌搭在屏幕上，旁边的手指还能滑动。** 一个面向触摸驱动的 C++17 小型判定库。

[English](README.md) · [接入约定](docs/integration.md) · [可运行示例](examples/compare.cpp) · [许可证](LICENSE)

握着平板时，触摸屏可能把一块手掌识别成多个接触点。仅凭“离手掌很近”，无法判断小触点是掌根的一部分，还是正在滑动的手指。

SmartPalm 只复核**尚未上报、靠近手掌、身份不确定**的触点。明确手掌仍由驱动拦截，普通手指不走这条路径。对于可疑触点，比较它和附近手掌各自的净位移。

![竖屏时橙线末端变平。下方两组模拟对比手指滑动和调整握姿时，两版驱动如何识别触摸。](docs/figures/near-palm-swipe-zh.png)

**a · 实机测试。** 手指还在滑，指针却卡住了。竖屏时，触控板连续 1.525 秒没有发出移动指针的信号。横竖屏用的是同一版驱动。

**b–c · 模拟对照。** SmartPalm 原型从第 3 次采样起识别出了滑动，PadGuard 没有识别出来。调整握姿时，两版都没有误触发滑动。

## 本地运行

```sh
git clone https://github.com/Frederic711/SmartPalm.git
cd SmartPalm
c++ -std=c++17 -Iinclude examples/compare.cpp -o ./smartpalm-demo
./smartpalm-demo
```

![合成轨迹：两次指尖都移动了 48 像素。手掌不动时识别为独立滑动；手掌同步移动时继续观察。](docs/motion.svg)

两组输入中，指尖都从 100 移到 148 像素。第三次采样时，静止手掌旁的指尖得到 `START MOTION`，与手掌同向同速的触点仍为 `HOLD`。这些是合成示例，**图里的 16 ms 不是实机延迟**。

## 如何接入

- [通用核心](include/smartpalm/smartpalm.hpp)：每个候选触点独立保存状态，只做整数计算，无动态内存、无系统依赖。
- [OPD2515 示例参数](include/smartpalm/opd2515.hpp)：以屏幕物理像素计算位移。先取得连续 3 个合格样本，指尖净位移至少 40 px，且有可跟踪手掌时，手掌净位移严格小于指尖的一半。250 ms 是复核上限，不是固定等待时间。
- `hold` 不上报；`start_motion` 只出现一次，表示有独立运动证据；`motion` 表示持续运动状态；`reject` 持续到该触点结束。没有完成复核就抬手，不能补发点击。
- 输入驱动负责电容分割、触点跟踪、目标区域和最终事件。切换屏幕方向或输入目标时要重新核验，不能将滑动变成下层窗口的一次点按。此库不替代系统驱动，也不是可直接安装的 App。

## 验证范围

早期定制驱动在一台 OPPO Pad Mini 上试用，使用者反馈流畅。整机版本还包含其他改动，**不等于独立库已在多设备上验证**。本仓库的测试基于合成数据；起步很慢、掌旁轻点、两只手同时移动，仍可能被保守拦截。尚未分开的掌指信号也不属于本库的处理范围。

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

欢迎通过 [Issue](https://github.com/Frederic711/SmartPalm/issues) 提供其他设备的分辨率、采样率和最小合成轨迹，请勿上传原始触摸记录、固件或含账号信息的截图。

由 [Frederic711](https://github.com/Frederic711) 发起，源自对 [OPPO Pad Mini macOS 移植项目](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release) 的定制开发。不是 OPPO 或苹果官方项目，未复刻 iPadOS 源码。详见 [NOTICE](NOTICE) 和 [贡献说明](CONTRIBUTING.md)。
