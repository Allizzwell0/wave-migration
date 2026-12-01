# 2026-12-01 · STM32F407 深度计串口台架测试

## IIC4 单探头实测

一支探头接在 IIC4（PC4/SCL、PC5/SDA）。单点固件将它编码为测点 1，经 USART1_TX（PA9）发送，主机通过 CH340 的 `/dev/ttyUSB0` 以 115200 8N1 实收。压力使用 MS5837-30BA 的 PROM 系数与温度补偿计算，以绝对压力记录。

| 项目 | 实测结果 |
| --- | --- |
| 串口接收 | 15.031 s，7399 字节，151 个完整的 49 字节帧 |
| 完整性 | 序号 1673–1823 连续，151/151 帧 CRC 正确，151/151 个样本有效 |
| 采样时间 | 板端相邻时间戳间隔 99,998–100,002 µs，平均频率 10.000 Hz |
| 绝对压力 | 102.738–102.869 kPa，平均 102.792 kPa |
| 温度 | 26.677–27.618 °C，平均 27.210 °C |

![IIC4 单探头的绝对压力和温度随板端相对时间的变化](iic4-single/pressure-temperature.png)

图中各点均为有效采样，横轴从首帧开始计时。此次记录没有同步水面参考压力或独立标定深度。

[原始串口字节](iic4-single/uart.bin) · [逐帧 CSV](iic4-single/readings.csv) · [实测单探头固件](iic4-single/firmware.hex)

烧录前用 PB9 红灯程序验证了 ST-Link/SWD、Flash 和程序启动。复位后经 SWD 读到 PB9 高约 1 s、低约 0.25 s，现场确认红灯正常。单探头固件下载后，直接读取的 12,316 字节 Flash 与本地 BIN 一致；上表统计使用 CH340 实际收到的字节。

## 六路自动巡检

构建参数为 `ACTIVE=6 LINK=1`。测点 1–6 对应 IIC1–IIC6。每个 179 字节帧均报告六口状态；健康端口给出绝压和温度，空口或异常口的 CSV 数据列留空。每秒左右重新探测故障口。

[六路 USART1 固件 HEX](all-iic/firmware.hex) · [构建与协议说明](../../README_集成说明.md)

2026-12-01 17:30（主机本地时间）将六路固件烧录到同一块板，Flash 回读的 12,540 字节与编译产物逐字节一致。重新打开 CH340 的 `/dev/ttyUSB0`，15.068 s 内实收 26,923 字节。开头 73 字节来自打开串口时正在发送的帧尾；随后 150 个完整帧全部通过 CRC，序号 232–381 连续。板端相邻轮次间隔 99,999–100,001 µs。

| 物理接口 | 帧内 ID | 有效样本 / 轮次 | 状态与测量 |
| --- | --- | --- | --- |
| IIC1、IIC2、IIC3 | 1、2、3 | 各 0 / 150 | `0x28`，总线读写失败 |
| IIC4 | 4 | 150 / 150 | `0x23`，绝压 102.716–102.852 kPa，温度 28.590–28.698 °C |
| IIC5、IIC6 | 5、6 | 各 0 / 150 | `0x28`，总线读写失败 |

![六路模式下有效的 IIC4 深度计压力与温度曲线](all-iic/pressure-temperature.png)

900 条接口记录中，IIC4 的平均绝压为 102.785 kPa，平均温度为 28.644 °C，其余五口的测量字段均为空。本次实物只在 IIC4 接了探头；故障隔离、重新连接后的自动恢复以及多路有效数据的编解码另有主机回归测试。

[六路原始串口字节](all-iic/uart.bin) · [六路逐口 CSV](all-iic/readings.csv) · [六路压力与温度图](all-iic/pressure-temperature.png)

## 复现单探头数据与图

在 `02_Firmware/F407_Wave_Reference` 下运行。解码器仅依赖 Python 标准库，绘图另需 Matplotlib。

```sh
run=results/2026-12-01/iic4-single
python3 host/wave_capture.py uart "$run/uart.bin" > /tmp/iic4-readings.csv
cmp /tmp/iic4-readings.csv "$run/readings.csv"
python3 host/plot_capture.py "$run/readings.csv" /tmp/iic4-pressure-temperature.png --title 'IIC4 sensor on USART1 · 10 Hz'
```

六路测试可用相同的解码、绘图命令，将输入目录改为 `results/2026-12-01/all-iic`。
