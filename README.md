# AVRCP Lab · 一次播放键的往返

用 C11 在电脑上模拟一次蓝牙音频按键操作。控制端发出按下和松开命令，目标端返回应答。逐字节观察事务标签、方向位和按键状态如何变化。

![PLAY 按下与松开各收发一帧，首字节、控制码和按键状态用不同颜色标出](assets/readme/frames.svg)

[运行示例](examples/tap.c) · [接口定义](include/avrcp_lab.h) · [测试向量](tests/test_avrcp.c)

## 不连接设备也能复现

在仓库根目录使用 C11 编译器。以下命令适用于类 Unix 终端，Windows 下也可以使用 CMake。

```sh
cc -std=c11 -Iinclude src/avrcp_lab.c examples/tap.c -o tap
./tap
```

```text
PRESS   00 11 0E 00 48 7C 44 00
ACCEPT  02 11 0E 09 48 7C 44 00
RELEASE 10 11 0E 00 48 7C C4 00
ACCEPT  12 11 0E 09 48 7C C4 00
```

看第一组的 `00 → 02`，应答设置了方向位，事务标签仍为 0。第二组用标签 1，播放键值从 `44` 变为 `C4`，最高位表示松开。示例中的应答由本地模拟目标端生成。

## 支持范围

| 接口 | 作用 |
| --- | --- |
| `rc_encode` / `rc_decode` | 对 8 字节单包进行编解码，检查标识符、方向和操作数 |
| `rc_send` | 为播放、暂停、下一首、上一首分配 4 位事务标签 |
| `rc_reply` | 模拟接受、拒绝、未实现三种结果 |
| `rc_receive` | 同时匹配标签、键值和按下或松开状态 |
| `rc_poll` | 在指定期限到达时结束等待，由调用方决定是否重试 |

每个会话同时只等一个应答。时间戳来自同一毫秒时钟，需按时间顺序调用并定期轮询。一个过期应答若跨过完整标签周期且与新事务完全相同，仅凭当前报文无法区分。

本项目只覆盖 AVCTP 单包和 AVRCP 的 AV/C Panel PASS THROUGH 子集。输入从 AVCTP 包头开始。蓝牙连接、配对、L2CAP、分片及 A2DP 音频传输均在范围之外。

## 构建与验证

使用 CMake 3.16 或更高版本和 C11 工具链。

```sh
cmake -S . -B build
cmake --build build --config Release
cd build
ctest -C Release --output-on-failure
```

测试覆盖 16 个事务标签、4 个键、2 种按键状态和 4 种帧类型，共 512 组往返。另用固定字节向量检查格式，并覆盖错误应答、截短报文、标签循环和时钟回绕。

## 参考资料

- [Bluetooth SIG · AVRCP 1.6.3 第 24.3 节](https://files.bluetooth.com/wp-content/uploads/dlm_uploads/2024/10/AVRCP_v1.6.3.pdf#page=123) 给出了播放按键的命令与应答示例。
- [Bluetooth SIG · AVCTP 1.4](https://www.bluetooth.com/specifications/specs/a-v-control-transport-protocol-1-4/) 定义传输头和事务标签。
- [Bluetooth SIG · Assigned Numbers](https://www.bluetooth.com/wp-content/uploads/Files/Specification/HTML/Assigned_Numbers/out/en/index-en.html) 列出 A/V Remote Control 的标识符。
- [ESP-IDF 的 AVRCP 按键定义](https://docs.espressif.com/projects/esp-idf/en/v3.3.4/api-reference/bluetooth/esp_avrc.html) 用于交叉核对键值。

本练习使用 AI 辅助开发与主机模拟验证。未连接真实设备，也未做蓝牙一致性认证。
