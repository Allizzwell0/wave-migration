# STM32F407VGT6 板卡 · VS Code 编译 + STM32CubeProgrammer 烧录

在主机上可以从 USART1 实时计算动压、相对水头和短时预测，配合水池参数与五点坐标估计波高和局部波面。可直接使用已烧录的六路固件。[运行与校准说明](02_Firmware/F407_Wave_Reference/docs/Depth_Waves.md) · [室温噪声与合成波验证](02_Firmware/F407_Wave_Reference/results/2026-12-02/README.md)

**六路深度计巡检**可在固件目录执行 `make ACTIVE=6 LINK=1`（Windows 使用 `mingw32-make`）。设备从 USART1_TX（PA9，115200 8N1）以 10 Hz 发送六个接口的采样结果。测点 ID 与 IIC1–IIC6 的物理口号一致。实板数据、压力与温度曲线及可直接烧录的 HEX 见[台架测试记录](02_Firmware/F407_Wave_Reference/results/2026-12-01/README.md)。

在本机用 VS Code 打开整个 `D:\wave` 文件夹，修改代码并编译，再用 **STM32CubeProgrammer** 打开生成的 HEX 烧录。CubeProgrammer 负责下载、校验和复位，C 源码仍由 Arm GCC 编译。第一次接板先使用独立红灯测试，空板即可核对供电、SWD 下载和程序启动。

## 1　编辑与编译

从 VS Code 的 **终端 → 运行任务…** 选择下表中的任务。两种固件各有自己的入口和输出目录，修改源码后先保存。编译可以离线完成。

| 用途 | 修改哪个文件 | 编译任务 | 供烧录的 HEX |
| --- | --- | --- | --- |
| 点亮板载红灯 | [test_led.c](02_Firmware/F407_Wave_Reference/tests/test_led.c) | **编译 LED 测试** | `build/test_led/test_led.hex` |
| 运行波浪采集 | [main.c](02_Firmware/F407_Wave_Reference/target/main.c) 和 [src](02_Firmware/F407_Wave_Reference/src/) | **编译采集固件**，或 **Ctrl+Shift+B** | `build/n1-l0-id1-p100000/wave.hex` |

表中的 `build` 位于 `02_Firmware/F407_Wave_Reference` 内。编译成功后终端会打印 HEX 完整路径；同目录生成 `.bin`、带调试符号的 `.elf` 和内存布局 `.map`。**优先选 HEX，它自带地址；选择 BIN 时必须填写 `0x08000000`。** 不要选择 `examples/` 中的采集数据 BIN，也不要选择其他配置目录中的旧固件。每次修改都先保存、重新编译，成功后在 CubeProgrammer 中重新选择/加载文件，避免下载界面缓存的旧内容。首次编译也会生成 HAL 配置头文件供编辑器使用。

## 2　第一次接 ST-LINK

按板背面的丝印接线。用支持 SWD 的 ST-LINK/V2 或 V3，将探针的 USB 口连接电脑。断电接好信号线，再按该版板卡已确认的额定规格独立供电。板上黄色电源座的丝印不足以确定允许的输入电压。[板背面实拍](04_Input_Original/board_back_ports_user.jpg) · [板卡接线说明](01_Design/F407_Board_Bringup.md)

| 板端丝印 | ST-LINK 端 | 用途 |
| --- | --- | --- |
| SWD | SWDIO | 调试数据，MCU PA13 |
| SWC | SWCLK | 调试时钟，MCU PA14 |
| G | GND | 共地 |
| 3V | VTref / T_VCC 电压参考输入 | 按探针引脚图确认此脚为**输入**。若探针仅有 3.3 V 电源输出，保持该输出悬空 |

四针接口未列 NRST。先采用 **Normal + Software reset**；只有另行确认并接好探针 NRST→MCU NRST，才使用 **Under Reset + Hardware reset**。SWD 烧录无需把 BOOT0 拉高；独立启动应保持 BOOT0=0，从用户 Flash 启动。本流程按板上已确认的 SWD 接口设计。

1. 安装 [STM32CubeProgrammer](https://www.st.com/en/development-tools/stm32cubeprog.html) 及随附 ST-LINK 驱动。打开软件，右侧选择 **ST-LINK**，刷新并选择探针序列号；多个探针时核对接的是哪块板。
2. Port 选 **SWD**，Frequency 先选 **1000 kHz**（或探针支持的较低档），Mode 选 **Normal**，Reset mode 选 **Software reset**，点击 **Connect**。核对目标电压、设备信息与板上 STM32F407VGT6 丝印相符，Flash 容量应为 **1 MiB / 1024 KiB**。Normal 连接会复位并暂停 CPU；不能用连接后停住的程序判断启动是否正常。
3. 若要保留原程序，在 **Memory & file edition → Device memory** 从 `0x08000000` 读取 **`0x100000` 字节（1,048,576 字节）**，再用 **Save As…** 保存为 BIN；检查文件大小，另存一份，并记录 Option bytes 页面及板卡信息。也可先断开 GUI，再运行第 4 节的 `backup`。备份仅覆盖主 Flash，选项字节和外部存储需另行记录；读保护导致读取失败时不要尝试取消读保护，F407 从 RDP Level 1 降到 Level 0 会擦除 Flash。
4. **首次写入前确认应用起点。** 本工程从 **0x08000000** 开始写入，下载会擦除镜像涉及的扇区，原来这些扇区内的数据会丢失。若要保留厂商 bootloader，先取得其应用起点和跳转约定，再适配链接脚本及向量表；单改烧录器地址不能完成适配。常规下载不需要 Full chip erase、外部加载器或修改 Option bytes。

界面名称可能随版本略有变化。设置依据：[ST 的 ST-LINK 连接说明](https://dev.st.com/stm32cube-docs/prog/2.23.0/en/docs/markup/STLink_Connection_page.html)、[内存读取与保存](https://dev.st.com/stm32cube-docs/prog/2.23.0/en/docs/markup/CubeProg_UserManual/Memory_file_edition.html)；读保护降级的擦除行为见 [RM0090 的 Read protection](https://www.st.com/resource/en/reference_manual/dm00031020-stm32f405-415-stm32f407-417-stm32f427-437-and-stm32f429-439-advanced-32bit-mcu-stmicroelectronics.pdf)。

## 3　用 CubeProgrammer 图形界面烧录：先 LED，再采集

1. VS Code 运行 **编译 LED 测试**，确认构建成功。CubeProgrammer 连接后进入 **Erasing & programming**，选择 `D:\wave\02_Firmware\F407_Wave_Reference\build\test_led\test_led.hex`。
2. 勾选 **Verify programming / Verify after programming**、**Run after programming**；保持 **Skip flash erase before programming** 未勾选。点击 **Start Programming**，等待下载和回读校验都成功。完成后断开软件连接，按板上复位键或重新上电，验证从 Flash 独立启动。[ST 下载与校验说明](https://dev.st.com/stm32cube-docs/prog/2.23.0/en/docs/markup/CubeProg_UserManual/Memory_programming_and_erasing.html)
3. 红色通道接 **PB9**。测试使用复位后的片内 16 MHz HSI，令 PB9 高约 1 秒、低约 0.25 秒，反复循环。**长亮短灭**表示高电平有效，**短亮长灭**表示低电平有效。要常亮，把 [test_led.c](02_Firmware/F407_Wave_Reference/tests/test_led.c) 顶部的 `led_mode` 从 `LED_BLINK` 改为对应的 `LED_HOLD_HIGH` 或 `LED_HOLD_LOW`，重新编译、重新加载 HEX 再烧录。LED 测试通过不代表外部 8 MHz 晶振或探头已通过测试。
4. LED 验收后运行 **编译采集固件**，改选 `build/n1-l0-id1-p100000/wave.hex`，重复下载、校验和独立复位。默认配置使用 IIC1 的 PB14/SCL、PB15/SDA，单探头、100 ms 周期。采集程序不驱动 RGB 灯；`LINK=0` 也不输出串口/CAN，不能只靠灯或串口判断它是否工作。

**采集观测。** CubeProgrammer 可读内存，但没有 VS Code 的 C 变量监视功能。要按符号观察默认固件，先在 CubeProgrammer **Disconnect** 并停止其他占用探针的会话，再按 **F5** 使用现有 OpenOCD/GDB 配置（安装见第 5 节）。本地 ELF 必须与已烧录 HEX 来自同一次构建。在“监视”加入 `bench_debug.state`、`bench_debug.seq`、`bench_debug.sample[0]`；继续运行一段时间再暂停观察。`state=1` 仅表示调度已启动，样本有效性要检查 `status`。调试暂停会影响采样时序。[采集与状态字段](02_Firmware/F407_Wave_Reference/README_集成说明.md)

## 4　PowerShell 命令与其他采集配置

也可在 VS Code 运行名称带 **（CubeProgrammer）** 的任务，或使用下面的 PowerShell 命令。它们调用 `STM32_Programmer_CLI`；`flash` 会先编译所选固件，再写入、校验并软件复位。执行前先在 GUI 中 Disconnect，并停止 F5 调试。每次只执行需要的一行；两条 `flash` 命令写入不同程序。

```powershell
cd D:\wave\02_Firmware\F407_Wave_Reference
mingw32-make -j4                       # 编译默认采集固件
mingw32-make -j4 APP=test_led          # 编译红灯测试
mingw32-make cube-check                # 只查找 CLI 安装位置，无设备访问
mingw32-make list-probes               # 列出接口（含 ST-LINK）
mingw32-make probe                     # 默认 Hot Plug，读向量表前 8 字节
mingw32-make backup                    # 备份 1 MiB 主 Flash，复位并重启目标
mingw32-make APP=test_led flash-preview # 编译并预览命令，无设备访问
mingw32-make APP=test_led flash        # 烧录并校验红灯测试
mingw32-make flash                     # 烧录并校验默认采集固件
```

非默认安装目录可在当前 PowerShell 指定 CLI 完整路径；含空格无需另外嵌套引号。该环境变量传给同一终端启动的 make。VS Code 任务需继承同一变量（从该终端重新启动 VS Code），或将 CLI 的 `bin` 目录加入 PATH 并重启 VS Code。

```powershell
$env:CUBE_PROGRAMMER = 'D:\ST Tools\STM32CubeProgrammer\bin\STM32_Programmer_CLI.exe'
mingw32-make cube-check
```

可附加 `STLINK_SN=探针序列号` 选择探针、`SWD_FREQ=400` 降速。已接 NRST 时才附加 `CONNECT_MODE=UR`；脚本会配合使用硬件复位。`DRY_RUN=1` 可预览任意烧录/备份命令而不接触设备。CLI 命令依据 [ST UM2237](https://dev.st.com/stm32cube-docs/prog/2.23.0/en/docs/markup/CubeProg_Command_Lines.html)：HEX 使用 `-w 文件.hex -v -rst`，BIN 使用 `-w 文件.bin 0x08000000 -v -rst`。

`backup` 将读取结果先写入固件目录的 `backups/f407-日期-时间.partial.bin`；CLI 成功且大小为 **1,048,576 字节** 后才改名为 `.bin`，同时生成 SHA-256 文件。保留 `.partial.bin` 或命令失败均不可算备份成功。默认备份连接会复位并暂停 CPU，读取后软件复位重启；失败时目标可能仍暂停，需检查状态后手动复位。备份内容与 Option bytes 记录应另存。

五点串口和 CAN 配置各有独立产物目录。下面两行仅编译；GUI 分别选择 `build/n5-l1-id1-p100000/wave.hex`、`build/n5-l2-id1-p100000/wave.hex`。命令末尾加 `flash` 可直接烧录同一配置。F5 默认加载单探头 ELF，调试其他配置时需修改 [launch.json](.vscode/launch.json) 的 `program`。

```powershell
mingw32-make -j4 ACTIVE=5 LINK=1           # USART1 TX，115200 8N1
mingw32-make -j4 ACTIVE=5 LINK=2 NODE=1    # CAN1，500 kbit/s
```

## 5　本机工具与故障定位

本机编译工具为 **Arm GCC 14.2.1**（newlib 4.4.0，`.tools/arm-gcc`）、GNU Make 4.2.1（`mingw32-make.exe`）、Python 3.12 和 VS Code Microsoft C/C++ 扩展。仅编译不需要安装 CubeProgrammer；烧录需单独安装 ST 官方软件及驱动。已有 `.tools/openocd` 仅供可选 F5 调试。

另一台 Windows x64 电脑先准备 VS Code、C/C++ 扩展、可执行的 `mingw32-make --version` 和 `py -3 --version`。仓库根目录的安装脚本默认只安装编译器并校验下载包 SHA-256；需要代理可传 `-Proxy`。要使用 F5，再加 `-WithDebugger` 安装 OpenOCD。CubeProgrammer 请通过上述 ST 下载页安装。[Arm GCC 发行包](https://github.com/xpack-dev-tools/arm-none-eabi-gcc-xpack/releases/tag/v14.2.1-1.1) · [OpenOCD 发行包](https://github.com/xpack-dev-tools/openocd-xpack/releases/tag/v0.12.0-7)

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\setup-windows.ps1
# 可选：为 F5 源码调试补装 OpenOCD
powershell -NoProfile -ExecutionPolicy Bypass -File .\tools\setup-windows.ps1 -WithDebugger
```

| 看到的现象 | 检查位置 |
| --- | --- |
| VS Code 里找不到编译任务 | 用“文件 → 打开文件夹”打开含 `.vscode` 的仓库根目录。 |
| `CubeProgrammer CLI not found` | 运行 `cube-check`；核对安装目录、`CUBE_PROGRAMMER` 或 PATH。脚本自动查找 Windows 的标准 ST 安装目录，非默认目录需指定。 |
| 没有 ST-LINK / `No STM32 target found` | 先查 USB 数据线、[ST 官方驱动](https://www.st.com/en/development-tools/stsw-link009.html) 和是否被 GUI/F5 占用；再查供电、共地、VTref、SWDIO/SWCLK，降速重试。必要时用 CubeProgrammer 的 ST-LINK 升级功能。只有接好 NRST 后才切换 Under Reset。 |
| 下载或校验失败 | 保留错误日志，检查供电、接线、探针频率及文件路径；重新编译并重新加载文件。确认实际芯片容量和写保护状态，不通过取消读保护或全片擦除碰运气。 |
| 校验通过但看不到闪烁 | 确认选中 `test_led.hex`、Run after programming 已勾选，Disconnect 后复位或重上电，检查 BOOT0=0。观察 RGB 红色通道；可量 PB9 是否按 1 秒高、0.25 秒低翻转。 |
| 能烧录但 F5 失败 | 先 Disconnect；确认已安装可选 OpenOCD，且 ELF 与板上 HEX 一致。CubeProgrammer 不提供 GDB 服务。 |

**2026-11-18 软件验证。** LED、单点、五点串口、五点 CAN 均成功构建，Flash 内容分别为 1,612、11,352、11,976、12,632 字节。已逐字节核对各自 ELF 加载段、HEX 和 BIN 内容一致，首地址均为 `0x08000000`，初始栈和复位向量有效。11 项无需硬件的脚本测试通过，覆盖含空格路径、BIN 地址、校验/复位参数、备份长度、CLI 失败及纯预览；VS Code 任务 JSON 和安装脚本语法检查通过。采集构建仍有 ST HAL 的三处 `Banks` 未使用参数警告。

`cube-check` 在本机 PATH 和标准目录中尚未找到 CubeProgrammer CLI，故本次未实际调用 ST 程序或操作板卡。实际下载、回读校验、断电启动、亮灯与采集仍须接板验收。首次操作按“编译 LED → 备份 → 下载并校验 → 断开复位验灯 → 编译采集 → 下载并校验 → 观察状态”执行。
