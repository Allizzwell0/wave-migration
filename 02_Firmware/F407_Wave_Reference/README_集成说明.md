# F407 五点波浪采集｜台架工程 R4

Windows 用户从仓库根目录打开 VS Code 编译采集固件和独立的 PB9 红灯测试，再使用 STM32CubeProgrammer 烧录。GUI 设置、备份、校验、复位与 CLI 任务见 [VS Code + CubeProgrammer 操作指南](../../README.md)。

**首次：使用 IIC1 的 PB14/SCL、PB15/SDA，一只传感器，SWD 读内存。** 默认不会驱动串口、CAN、SD、RGB 或其余 IIC 口。随后可切到五点、USART1 或 CAN1。最新依据是 `docs/board_resources.txt`（新版 WPS 正文），详见 `docs/F407_Board_Bringup.md`、`docs/F407_Pin_Map.csv`。五点配置中 IIC6 保留作冷备用。

## 1　构建

需要 GNU Make、Python 3、带 newlib（`nano.specs`、`nosys.specs`）的 `arm-none-eabi-gcc` 及同前缀的 binutils。Ubuntu 可装 `gcc-arm-none-eabi binutils-arm-none-eabi libnewlib-arm-none-eabi`。本包带所需 **STM32CubeF4 v1.28.1 最小 HAL/CMSIS、官方启动文件和许可证**，不需联网抓 SDK；也可令 `CUBE_F4` 指向完整同版本 SDK 根目录。不要把 `tests/stubs/` 或 `tests/link_stubs/` 加进目标工程。以下命令在本 README 所在目录执行：

```sh
make ACTIVE=1 LINK=0
make ACTIVE=1 SOCKET=4 LINK=1    # 单探头接 IIC4，测点 ID 1，经 USART1 发送
make ACTIVE=6 LINK=1             # 自动探测全部六个插座，测点 ID 与物理口号一致
make ACTIVE=5 LINK=1
make ACTIVE=5 LINK=2 NODE=1
# 仅在实测时序有裕量后改为每轮 50 ms
make ACTIVE=5 LINK=2 NODE=1 PERIOD_US=50000
```

`LINK=0/1/2` 依次为仅 SWD、USART1 发送、CAN1 发送；`WAVE_NODE` 构建参数名为 `NODE`，取 1–127；默认 1。默认 `PERIOD_US=100000`。首个命令生成 `build/n1-l0-id1-p100000/wave.elf` 及同目录的 `wave.hex`、`wave.bin`、`wave.map`。每种配置独立目录。CubeProgrammer GUI 优先打开 HEX；BIN 的下载地址必须是 **0x08000000**。`make flash` 调用 CubeProgrammer CLI 编译、通过 ST-LINK/SWD 写入、校验并复位；`make flash-preview` 只编译和打印命令。`make cube-check` 检查 CLI 路径，`make test-programmer` 运行无需硬件的脚本回归测试。可用环境变量 `CUBE_PROGRAMMER` 指向 CLI 可执行文件；Windows 用 `mingw32-make`，其他平台将 CLI 加入 PATH 或指定路径。链接起点为 **0x08000000**，主 SRAM 128 KiB，不用 CCM。目标若有供应商 bootloader，需先确认应用偏移、向量表、备份与启动方式，不要直接覆盖。

现有 CubeIDE 工程也可仅集成 `src/` 并参考 `target/`：TIM2 用作 32 位 1 MHz 时基，SysTick 供 HAL。不要与原工程的 `main()`、`SysTick_Handler()` 或占用 TIM2 的 HAL 时基重复定义。板级上电初始条件、GPIO 上拉、SWD 接线和传感器型号须从实物核对。

### 六路自动巡检

主机可直接从同一 USART1 输出相对动压、参考浸深和带限波高；提供水池参数及接线坐标后可拟合五点局部波面。操作步骤见[深度、预测与阵列波面](docs/Depth_Waves.md)。

`ACTIVE=6 LINK=1` 生成 `build/n6-l1-id1-p100000/wave.hex`。上电后依次在六路独立的软件 I²C 总线上访问 MS5837-30BA 的地址 `0x76`，读取并校验各自的 PROM。每个 100 ms 采样周期经 USART1 发出一个 179 字节的二进制帧，其中包含按 IIC1–IIC6 排列的六条记录。各口独立采样，空口或异常口仍占用自己的编号，每秒左右重新探测一次。换口后测点 ID 随物理接口变化。原有单点和五点配置保留原测点映射和故障处理。

用本目录的 `python3 host/wave_capture.py uart raw.bin > readings.csv` 解码。六路模式下，`sensor_id` 即物理口号，`valid=1` 时使用 `pressure_Pa`（绝压）与 `temperature_mC`（毫摄氏度）。总线错误位为 `0x08`，PROM 校验错误位为 `0x10`，失效记录的 CSV 测量字段留空。旧版解码器最多接受五条记录，接收六路帧时需使用本次更新的解码器。绘图命令为 `python3 host/plot_capture.py readings.csv pressure-temperature.png`，需要 Matplotlib。

## 2　代码、测点与时基

| 路径 | 用途 |
|---|---|
| `src/board_iic.def`、`src/f407_wave_board.*` | 新版 WPS 六对管脚；只为启用的插座打开 GPIO 时钟，释放后配置成开漏；初始化前校验空间 ID、插座范围和重复分配 |
| `target/main.c` | `{空间ID,物理口}`，默认 1→1 或 1–5→1–5；接线换口只改第二个数。维护 64 位本地轮次时间，记录忙/跳轮，不追赶式连发 |
| `target/bench_clock.c` | 8 MHz HSE→168 MHz，PCLK1=42 MHz，PCLK2=84 MHz，TIM2 基频=84 MHz、PSC=83；失败停采并留 SWD 状态 |
| `src/soft_i2c.*`、`src/wave_acq.*`、`src/ms5837_30ba_math.*` | 固定 7 位地址 0x76；每支独立读 PROM、CRC4；逐点启动 D1/D2，OSR8192 各等 19 ms，再读 ADC。基于 30BA 的补偿沿用原数值测试 |
| `src/wave_wire.*`、`target/bench_link.c` | R3 二进制包；非阻塞 USART1 TX 或经典 CAN1 分片；IIC 时序不在传输中等待应答。发送只保留一个待发整包，没有无人值守重传协议 |
| `host/wave_capture.py` | 离线解析串口字节文件或 `candump -L` 文本，校验 CRC，输出逐测点 CSV；坏轮/无效样本不冒充新压力 |
| `host/cube_programmer.py` | 查找 CubeProgrammer CLI、检测 SWD、备份主 Flash、下载/校验/复位，支持无需硬件的命令预览 |
| `vendor_cube/`、`vendor_sources.txt` | 原厂最小依赖，列出上游提交、各文件 Git blob 校验值和许可证；ARM 编译器需自行安装 |

第一次在 SWD 观察 `bench_debug.state`（1：调度已运行，不代表探头一定正常），`bench_debug.sample[0]` 的 `status/d1/d2/pa/milli_c`、`bench_debug.seq` 及 `board.wave.channel[0].prom`。状态为负表示启动失败：−1 HAL；−101 至 −105 对应 HSE/PLL、时钟切换、频率核对、定时器、计数递增检查；−200 是所选上行初始化，−300 是板级通道配置。`bench_debug.link_busy` 记录发送队列已占用而丢弃的整包；`bench_link_faults` 记录 CAN 发送错误或超时。先确认两项有效位都为 1 且无错误位，再使用绝压与温度。

两个转换时间戳是该通道命令事务完成相对本轮起点的偏移，**不是**传感器转换中点。32 位微秒计时在主循环内延展至 64 位；前提是两次轮询间隔小于一次完整回绕（约 71.6 min）。复位会从头计时，未实现板间同步，`UNSYNCED` 保留。软件时序和最坏延迟必须在板上量；单点和五点配置更换故障探头后需重新初始化；六路巡检配置会重新探测故障口。

## 3　收数和验收

- **串口。** USART1_TX=PA9，115200/8N1。板上确认是 3.3 V 逻辑后，连接板 TX→USB–UART RX 并共地，板单独供电；不接适配器 VCC。接收的是二进制包，不是终端可读字符串。Linux 示例：`stty -F /dev/ttyUSB0 115200 raw -echo -crtscts`；`timeout 30s cat /dev/ttyUSB0 > raw.bin`；随后 `python3 host/wave_capture.py uart raw.bin > readings.csv`。
- **CAN。** CAN1_RX/TX=PA11/PA12，板载 TJA1050，需确认 5 V、S 脚、终端、地参考以及两个 H/L 座的拓扑。对端使用经典 CAN、500 kbit/s、正常 ACK 模式。配置好 SocketCAN 后用 `candump -L can0 > can.log`，再 `python3 host/wave_capture.py can can.log > readings.csv`。节点 1 的标准 ID 是 0x501；不是 CAN FD，不同时开启 USB FS。
- **报文。** R3 小端头 20 B＋记录数 1 B＋每点 26 B＋CRC-16/CCITT-FALSE 2 B。每点含空间 ID、状态、D1/D2 时间偏移、原始 D1/D2、Pa、毫摄氏度。五点整包 153 B，单点 49 B。CAN 每个数据帧开头 2 B：`seq & 0xff`、`index | (last?0x80:0)`，后接 1–6 B，最后一帧使用实际 DLC。接收端按节点分组、要求按序、在 250 ms 内重组并检查全包 CRC 与完整序号；无效不交付。发送端一次只挂一个邮箱，逐片看 TXOK，单片挂起超过 10 ms 会丢整包。正式多舱系统还须评估拥塞、轮询/调度、错误恢复和时钟同步。
- **软件验证。** `sh tests/run_tests.sh`（GNU 宿主 C 编译器＋UBSan＋Python3）；可选 `python3 tests/arm_syntax.py`（libclang 19，使用 Cortex-M4F 目标和真实 ST HAL/CMSIS，前端类型/语法检查）。结果见 `tests/host_results.txt` 与 `tests/target_syntax_results.txt`。Windows 本机已用 ARM GNU 对单点、五点串口、五点 CAN 及 LED 测试完成链接，生成 ELF 和 HEX。实板烧录、电流和采样性能待测。主机模拟的 45 ms 不是实板达到 20 Hz 的证据。

无需硬件的主控自检：`examples/` 附有同一轮五点的合成串口字节、CAN 记录与预期 CSV，S3 故意无效。两种承载应该给出完全相同的五行记录。这些示例不是深度计实测数据。
