# SmartPalm

**面向多种触控驱动的防误触组件**

[English](README.md) · [C++17 核心](include/smartpalm/smartpalm.hpp) · [接入指南](docs/integration.md) · [驱动补丁与复测](ports/opd2515) · [双驱动回放](ports/host) · [许可证](LICENSE)

**SmartPalm 用于区分主动滑动和调整握姿。** 这是一个供触控驱动使用的 C++17 头文件组件。驱动负责跟踪触点、拦截明确的掌触；SmartPalm 只复核手掌附近尚未上报、难以判断的小触点。

## 同一套判定，两种触控驱动

[主机对照回放](ports/host)中，我们保持指尖测量值不变，只去掉手掌位移比较。两套驱动的回放都出现了同一个差异：只看指尖会把调整握姿当作滑动；比较两者的位移后，调整握姿不再产生移动，主动滑动的起步也没有推迟。

| 合成输入 | OPD2515 | Novatek NT36532E |
| --- | --- | --- |
| 指尖滑动，手掌静止 | 第 3 个样本建立起点，之后移动 7 次 | 第 3 个样本建立起点，之后移动 7 次 |
| 指尖与手掌一起移动 | 无移动 | 无移动 |

[`MotionContact`](include/smartpalm/motion.hpp) 只输出相对位移，不生成按下或点击。它以确认时的位置为起点，遇到超时、跟踪中断或输入目标变化时只结束一次。每个场景取 10 个样本，这不是硬件延迟测试。参见[接入约定](docs/integration.md#motion-only-delivery)和[复测步骤](ports/host#reproduce)。

## 真机案例：OPPO Pad Mini

在 OPPO Pad Mini 的 UniXNU 触控驱动中，一次误判可能影响整段操作。手掌移开后，[残留的掌触记录](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L1023-L1040)可能挡住新落下的指尖。已经开始的滑动也可能被打断：转向时指尖接触面短暂变宽，[单帧判掌](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L704-L718)会触发[触点取消](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/blob/d6cf3546562defbea561d4bb419171a072592144/board/opd2515/package/Opd2515TouchHbp.h#L1068-L1079)，接触面恢复后也无法接着滑。

### 驱动层修复：先匹配轨迹，再判掌

SmartPalm 把**新触点的识别**与**已确认触点的持续跟踪**分开。对于掌边的新触点，驱动比较指尖和手掌的净位移，区分独立滑动与调整握姿。对于触控板已接收的手指，2.2 把判定结果绑定到原始轨迹和输入目标。只要两者仍然有效，驱动就不会因为接触面变宽而取消触点，也不会把这根手指误记成手掌，影响附近的其他触点。

**转向时更少误判。** 在[合成转向测试](ports/opd2515#results)中，我们只在第 9、10 次扫描增大接触面。原算法在第 9 次扫描中断跟踪，SmartPalm 2.2 在全部 140 次扫描中保持了同一个触点 ID。

**SmartPalm 2.2 已通过 OPPO Pad Mini 真机验证。** 屏幕直触和触控板在竖屏下都与横屏一样流畅，底角点按不灵敏和滑动中断的问题均已解决。

[驱动补丁与复测](ports/opd2515) · [OPPO #389](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release/issues/389) · [UniXNU #470](https://github.com/UniXNU/UniXNU/issues/470)

## 触摸网格实拍与滑动轨迹

| 网格实拍 A · 全部点亮 | 网格实拍 B · 底部 24 格未亮 |
| :---: | :---: |
| <a href="docs/figures/grid-before.png"><img src="docs/figures/grid-before.png" width="205" alt="屏幕网格实拍 A：672 格全部点亮。"></a> | <a href="docs/figures/grid-after.png"><img src="docs/figures/grid-after.png" width="205" alt="屏幕网格实拍 B：底部还有 24 格未点亮。"></a> |
| **2.1 第 5 轮 · 滑动中断** | **2.1 第 10 轮 · 连续滑动** |
| <a href="docs/figures/track-run-05.png"><img src="docs/figures/track-run-05.png" width="390" alt="2.1 第 5 轮：手指轨迹止于 3.19 秒，指针也停止移动。"></a> | <a href="docs/figures/track-run-10.png"><img src="docs/figures/track-run-10.png" width="390" alt="2.1 第 10 轮：手指轨迹持续到 5.96 秒。"></a> |

上排为早期网格实拍，绿色表示拍照时已响应的区域。下排两次竖屏实测均在 **同一版本的 SmartPalm 2.1** 上完成，每轮 6 秒。

第 5 轮手指没有抬起，蓝色轨迹却在 **3.19 秒**中断，指针也同时停止移动。直到 5.94 秒仍能采到触摸信号。第 10 轮蓝线持续到 **5.96 秒**。红色标出疑似误滤时段。

两张照片仅做裁切与透视校正。轨迹图使用相对坐标，灰、红线是平滑示意，蓝线和右侧时间图未经平滑。点击图片查看原图。

## 如何判断手指在独立滑动

**只看指尖，调整握姿也可能像一次滑动。** [通用算法](include/smartpalm/smartpalm.hpp)同时看指尖和手掌各自移动了多远。只有靠近手掌、尚未上报且难以判断的触点才需要复核。

![单次判定流程：输入失效则拒绝，已通过复核的滑动继续；待定触点须有清晰的指尖信号和独立运动证据。](docs/figures/candidate-flow-zh.png)

[流程图源文件](docs/figures/candidate-flow-zh.drawio) · [参考配置](include/smartpalm/opd2515.hpp) · [边界用例](tests/candidate.cpp)

1. **确定起点。** 以本轮第一个合格样本中指尖和手掌各自的位置为起点，计算净位移。手指原地抖动，累积路程可能很长，实际却没离开起点多远。
2. **比较位移。** 以 OPD2515 为例，至少要有 3 个连续合格样本，指尖净位移达到 40 px。能跟踪到手掌时，指尖净位移必须**严格大于手掌净位移的两倍**。例如，手掌移动 20 px 时，指尖移动 40 px 仍要继续观察，移动 41 px 就可以放行。
3. **保留最初的复核时限。** 信号不清或当前手掌无法匹配时，清空连续样本计数；参照手掌换了，就重新确定起点。这些情况都不重置 250 ms 的计时。只有当前已无手掌、仅有历史掌迹时，才跳过两者的位移比较。

通过复核时，算法只返回一次 `start_motion`。驱动复核输入目标后，从当前位置开始滑动，不回放之前的轨迹，也不补发点击。250 ms 只限制等待时间，不会截断已获准的长滑动。

## 运行对照示例

```sh
git clone https://github.com/Frederic711/SmartPalm.git
cd SmartPalm
c++ -std=c++17 -Iinclude examples/compare.cpp -o ./smartpalm-demo
./smartpalm-demo
```

SmartPalm 看的是**指尖移动了多少，作为参照的手掌又移动了多少**。下图中，两次指尖都移动了 48 px。手掌静止时，第三次采样就有了独立滑动的证据；手掌也移动了 48 px 时，算法继续观察。

![合成轨迹：指尖同样移动 48 px，手掌静止时得到 START MOTION，手掌也移动 48 px 时仍为 HOLD。](docs/motion.svg)

```text
Synthetic traces | Same tip, different palm
time   tip x   still palm        moving palm
 0 ms   100    HOLD              HOLD
 8 ms   124    HOLD              HOLD
16 ms   148    START MOTION      HOLD
```

坐标和时间戳均为合成数据。**16 ms 是第三次采样的时间，不是实测延迟。**

## 只用通用头文件

[通用核心](include/smartpalm/smartpalm.hpp)接收已跟踪的触点，不读取原始传感器帧。下面的完整示例复现了左图中手掌静止的情形，无需引入任何设备配置：

```cpp
#include <smartpalm/smartpalm.hpp>

int main() {
    using namespace smartpalm;
    Candidate tip(Config{40, 3, 250});
    const Palm palm = Palm::tracked(7, {300, 120});
    const auto a = tip.update({ 0, {100, 120}, palm, Quality::tip, 1});
    const auto b = tip.update({ 8, {124, 120}, palm, Quality::tip, 1});
    const auto c = tip.update({16, {148, 120}, palm, Quality::tip, 1});
    return a == Decision::hold && b == Decision::hold &&
           c == Decision::start_motion ? 0 : 1;
}
```

这里的 `7` 是手掌轨迹标识，`1` 是原始输入目标标识。示例要求指尖净位移至少达到 40 个坐标单位，并取得至少 3 个连续合格样本。250 ms 是复核时限，超时不会自动放行。

能跟踪到手掌时，还要求手掌的净位移**严格小于指尖的一半**。两个触点都从本轮连续合格采样中各自的起点算起。比较的是位移大小，不是运动方向，也不是两点间距的变化。

## 接入触摸驱动

通用核心不依赖操作系统接口，不分配堆内存，也不做浮点运算。

1. **上报前**：驱动负责分割和跟踪触点、拦截明确的手掌，普通手指仍走原有流程。只有在当前或近期掌触附近出现**尚未上报、身份不确定**的触点时，才为它单独创建一个 `Candidate`。
2. **每次扫描**：传入触点质量、位置、时间戳和当前输入目标标识。标识应包含屏幕方向，一旦改变，候选触点就会被取消。只有因历史掌迹进入复核、当前已无手掌时，才用 `Palm::history()` 跳过手掌位移比较。当前有手掌但无法匹配轨迹时，用 `Palm::unresolved()`。
3. **处理结果**：库本身不发送事件。`hold` 期间不上报，抬手也不补发。首次返回 `start_motion` 时，重新核验输入目标和权限，再从当前位置开始滑动；`motion` 表示延续该滑动。**整段手势不能转成点击。** 收到 `reject` 后，若已上报则取消一次，抬手前不得重新激活。
4. **实际接收后（可选）**：用 `RoutedStroke` 跟踪已接收的手指。触点和目标都要用能区分每次复用的标识。失去跟踪、目标失效或明确取消时，结束原来的手势。

跟踪中断、输入目标变化及取消事件的处理见[接入指南](docs/integration.md)。

## 换设备时如何校准

先统一横纵坐标的物理尺度。例如，新控制器每毫米上报的坐标单位翻倍，位移门槛也应翻倍，才对应同样的物理距离。再结合噪声和扫描频率调整连续样本数和复核时限。[OPD2515 参考配置](include/smartpalm/opd2515.hpp)只是一个示例，不是通用默认值。

验证时保持指尖轨迹不变，分别测试手掌静止和随动，分开统计误拦的滑动和意外产生的点击。如果控制器已经丢弃了可疑触点，需要在丢弃之前接入。

主机测试使用合成输入。起步很慢的滑动、掌旁轻点、两只手同时移动时的有效触摸，仍可能被拦截。库无法拆分已合并的掌指信号，也无法恢复固件已经滤掉的触点。

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

欢迎按[贡献说明](CONTRIBUTING.md)提供最小合成轨迹、坐标尺度、扫描频率和预期结果。请勿上传原始触摸记录、固件或设备标识。

<details>
<summary>早期测量与模拟复现</summary>

## 之前的卡顿是什么样的

![竖屏时橙线末端变平。下方两组模拟对比手指滑动和调整握姿时，两版驱动如何识别触摸。](docs/figures/near-palm-swipe-zh.png)

**a · 早期实机测试。** 竖屏时手指一直在滑，指针却有 1.525 秒没动。横竖屏用的是同一版驱动。

**b–c · 模拟对照。** SmartPalm 原型从第 3 次采样起识别出了滑动，PadGuard 没有识别出来。调整握姿时，两版都没有误触发滑动。

## 滑动中断的模拟复现

**模拟示意，非实机记录。** 顺着蓝线看到螺旋右侧，手指轨迹在这里停止，但最强触摸信号还在沿外圈移动。

![模拟复现：蓝色手指轨迹止于 4.36 秒，最后 36 个峰值采样点标为红色，延续到 5.94 秒。](docs/figures/swipe-gap-synthetic.png)

图中预设了 135 个峰值采样点。蓝线在第 99 点（4.36 秒）停止，余下 36 点标红，延续至 5.94 秒。只对左图的灰线和红线做了平滑处理，便于看清走向。最强信号也可能来自手掌，所以**红色表示疑似误滤，不能算作 36 次误判**。断点由绘图脚本设定，不是本库的运行结果。

**驱动对照结果。** 另一个[合成转向测试](ports/opd2515#results)中，2.1 暂缓一次上报，下一次复核失败就取消了触点。140 次扫描中，只有前 8 次保留原手指 ID。2.2 的触控板路径保留了全部 140 次。接触面大小不变时，两版都是 140/140。

</details>

## 项目来源

[Frederic711](https://github.com/Frederic711) 从 [OPPO Pad Mini macOS 移植项目](https://github.com/GuangYiDing/OPPO-Pad-Mini-macOS-Release)的定制触摸驱动中提取并改写了这部分判定逻辑。通用接口和板级驱动是两套实现，2.1 和 2.2 指驱动原型，不是通用库版本号。上游贡献者与来源见 [NOTICE](NOTICE)。
