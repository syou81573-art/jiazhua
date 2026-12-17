# 0x2B主机工具

详见[命令与验收阶段](../docs/host_tools.md)。

```powershell
python tools/host_2b.py capture --port COM6 --seconds 10 --out captures/new_capture
python tools/acceptance.py --phase capture --port COM6 --out captures/new_A
python tools/acceptance.py --phase config --port COM6 --out captures/new_config
python tools/acceptance.py --phase control --port COM6 --out captures/new_control
python -m unittest discover -s tests -p test_host_2b.py -v
python -m unittest discover -s tests -p test_acceptance_0x2b.py -v
```

API：Client.open() → identity/caps/synchronize/read_config/write_config/read_sn/write_sn/action → close()。COM口单客户端独占；stop_and_wait()要求新的STOP确认心跳。

host_2b.py单独批测在空SN时跳过SN写；acceptance.py可用测试SN覆盖并要求恢复原NV基线。跳过、失败、未恢复均不计整机通过。报文、解析、统计和操作结果均落盘。
