这些数据由 C 测试程序生成，不是实板/水池采样。示例：节点 42，五点中 S3 模拟通信失败（保留位置，压力为空）。可在新电脑离线验证主控解码，两个命令的 CSV 应与 expected.csv 相同：

```sh
python3 host/wave_capture.py uart examples/synthetic_five_uart.bin > uart.csv
python3 host/wave_capture.py can examples/synthetic_five_can.log > can.csv
```
