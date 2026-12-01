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

已完成 Cortex-M4 固件链接和主机回归测试，覆盖六通道、故障恢复、六条记录的编解码和 CRC。上面的 151 帧来自 IIC4 单探头固件。六路配置的实板串口验收待接回设备。

## 复现单探头数据与图

在 `02_Firmware/F407_Wave_Reference` 下运行。解码器仅依赖 Python 标准库，绘图另需 Matplotlib。

```sh
run=results/2026-12-01/iic4-single
python3 host/wave_capture.py uart "$run/uart.bin" > /tmp/iic4-readings.csv
cmp /tmp/iic4-readings.csv "$run/readings.csv"
python3 host/plot_capture.py "$run/readings.csv" /tmp/iic4-pressure-temperature.png --title 'IIC4 sensor on USART1 · 10 Hz'
```
