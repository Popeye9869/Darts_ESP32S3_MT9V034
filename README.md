# Darts ESP32-S3 + MT9V034

ESP32-S3 N16R8 驱动逐飞「总钻风」MT9V034 全局快门摄像头的**实测固件与帧率测试结果**。

- MCU: ESP32-S3，16 MB Flash，8 MB Octal PSRAM
- SDK: ESP-IDF **v6.0.1**
- 采集: LCD_CAM DVP + GDMA，8-bit 灰度（GRAY8）
- 摄像头控制: I2C，`0x5C`
- Web: ESP32 STA 连接 BNGU，浏览器打开 `http://<ESP32 IP>/`

![Web](docs/images/web_ui.png)

## Web 

- 行噪声校正有问题。
- 注意降噪选项
- 视频流默认 4-bit 自适应量化 + 自动对比度 + 目标 60 fps；可在页面切换 8-bit、1/2/4/8 降采样。

详细说明、WebSocket 协议、WiFi 限制与复现步骤见 [Web 调试台文档](docs/ESP32S3_MT9V034_Web调试台.md)。

![横条纹修复前后](docs/images/row_noise_before_after.png)

![帧率曲线](docs/images/frame_rate_results.png)

## 实测结果

| 模式 | 输出 | 行 bin | 曝光行 | 实测 fps | DMA fps | 丢帧 |
|---|---|---:|---:|---:|---:|---:|
| full | 752×480 | ×1 | 400 | **68.616** | 68.333 | 0 |
| bin2 | 752×240 | ×2 | 200 | **136.107** | 136.333 | 0 |
| bin4 | 752×120 | ×4 | 100 | **267.822** | 268.001 | 0 |
| 752x60 | 752×60 | ×1 | 50 | **518.906** | 519.001 | 0 |
| 376x240 | 376×240 | ×1 | 200 | **160.369** | 160.334 | 0 |
| 188x120 | 188×120 | ×1 | 100 | **315.565** | 315.667 | 0 |
| 80x60 | 80×60 | ×1 | 50 | **611.407** | 611.334 | 0 |
| 80x30 | 80×30 | ×1 | 28 | **1150.883** | 1151.002 | 0 |
| 80x15 | 80×15 | ×1 | 15 | **2059.475** | 2059.337 | 0 |
| 80x8 | 80×8 | ×1 | 8 | **3260.838** | 3261.012 | 0 |
| 80x4 | 80×4 | ×1 | 4 | **4891.256** | 4891.080 | 0 |
| 80x2 | 80×2 | ×1 | 2 | **6521.697** | 6521.680 | 0 |
| 80x1 | 80×1 | ×1 | 2 | **7825.964** | 7826.023 | 0 |

- 60 s 连续运行：80×60 = 36,684 帧；80×1 = 469,560 帧；均 0 丢帧。

完整数据：[frame_rate_results.csv](docs/frame_rate_results.csv)、[longrun_results.csv](docs/longrun_results.csv)。

## 硬件接线

| 摄像头侧 | ESP32-S3 | 说明 |
|---|---|---|
| D0…D7 | GPIO11, 9, 8, 10, 12, 18, 17, 16 | 8-bit 数据总线 |
| VSY | GPIO6 | 帧有效 |
| HREF | GPIO7 | 行有效 / DE |
| PCLK | GPIO13 | 像素时钟 |
| SCL | GPIO2 | i2c SCL |
| SDA | GPIO1 | i2c SDA |
| STB | GPIO4 | 拉高则模块进入standby模式 |
| EXP | GPIO5 | 外部触发曝光 | 
| 3V3 / GND | 3V3 / GND | 3.3 V 供电 |


> 模块自带 24 MHz 时钟，不需要 ESP32 输出 XCLK；
> 模块RESET在内部上电时通过RC拉高，
> EXP用于外部触发曝光。 
> 上电后传感器默认输出 752×480@60 fps；固件通过 I2C 改窗口、消隐、曝光和 row bin。

## 快速开始

```powershell
idf.py -B build set-target esp32s3
idf.py -B build build
idf.py -B build -p COM34 flash
```

若烧录后停在下载模式，用下面命令让应用重新运行：

```powershell
esptool --chip esp32s3 -p COM34 --after watchdog-reset read-mac
```

串口 CLI（USB-Serial/JTAG，115200）：

```text
probe                 # I2C 探测
mode read             # 读当前配置
mode full             # 752x480, HBlank=61, VBlank=4
mode bin2 / bin4      # 752x240 / 752x120
mode 80x60            # 80x60 中心裁剪
capstart              # 启动 DVP
bench 3               # 3 秒统计
capstop
dump                  # 输出一帧原始灰度
```

自动跑完 13 个模式并写 CSV：

```powershell
& 'D:\Program Files\Python313\python.exe' tools\run_matrix.py --port COM34 --seconds 3
```

抓一帧并保存 PNG：

```powershell
& 'D:\Program Files\Python313\python.exe' tools\dump_frame.py --port COM34 `
    --pre "mode 80x60" --pre "capstart" --out docs\images\frame.png
```

## 文档

- [Web 调试台说明](docs/ESP32S3_MT9V034_Web调试台.md) — STA 连接、页面控制、WebSocket 协议、解耦架构、WiFi 限制。
- [实测报告（推荐先看）](docs/ESP32S3_MT9V034_实测报告.md) — 接线、寄存器、帧时间模型、完整结果、复现步骤。
- [原始方案文档](docs/ESP32S3_MT9V034_帧率测试方案.md) — 早期的 UART/XCLK 方案与理论推导；其 UART、XCLK 假设不适用于本模块的实际 I2C 接法。
- [帧率原始数据](docs/frame_rate_results.csv)、[60 s 稳定性数据](docs/longrun_results.csv)

## 目录

```text
main/                固件
  main.c             CLI、启动流程
  web_server.c       STA / HTTP / WebSocket / stream 发送
  web/index.html      单文件 Web 调试台
  camera_control.c/h 模式/采集/流参数的应用层
  mt9v034_i2c.c/h    I2C 寄存器读写
  mt9v034_mode.c/h   窗口/消隐/曝光/row bin 预设
  mt9v_capture.c/h   LCD_CAM DVP + GDMA + 3 个 stream slot
tools/               主机脚本
  run_matrix.py      自动帧率矩阵
  dump_frame.py      抓帧存 PNG
  ws_probe.py        WebSocket 流测试
  web_cdp_test.py    无头 Edge/CDP 页面验证
  plot_results.py    生成帧率曲线
docs/                报告、CSV、图片
```
