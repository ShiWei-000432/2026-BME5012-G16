# 看图理解主动视觉搜索

[返回项目首页](../README.md) · [操作与排障](../Mode-A/README.md) · [实验视频](../Mode-A/Mode-A.mp4) · [原始记录](../Mode-A/telemetry.csv)

## 1. 接线时，先分清哪块板在发送

![模块接线图，STM32 的 PD8 发往 XIAO D4，PD9 接收 XIAO D5，公共地连接两板](figures/wiring.svg)

**怎么读这张图？** 箭头表示信号流向，线条颜色只用于区分功能。图中的方框按功能排列，不代表排针的物理位置。下表按接口逐一核对。

| 信号 | 两端连接 | 可以从哪里查证 |
|---|---|---|
| 摄像头配置时钟 | STM32 PB8 → OV7725 SIOC | 原装置接线记录 |
| 摄像头配置数据 | STM32 PB9 ↔ OV7725 SIOD | 原装置接线记录 |
| 图像、匹配分数与角度 | STM32 PD8（TX）→ XIAO D4（GPIO5，RX） | [主控 USART3](../Mode-A/v463/stm32/serial3.h) |
| 搜索、停止与心跳 | XIAO D5（GPIO6，TX）→ STM32 PD9（RX） | [无线板串口初始化](../Mode-A/v462/radio/web.h) |
| 信号参考地 | STM32 GND ↔ XIAO GND | 连接两板的第三根线 |
| 水平转动 | STM32 PA0 → SG90 信号脚 | [定时器控制入口](../Mode-A/v463/stm32/stream.c) |

本项目把 XIAO 的串口映射到 D4、D5。看到 D6、D7 空着时，先看程序用的是哪组引脚。摄像头的 D4、D5 是另一组并行数据线，不能混接。

### 供电和图纸范围

- 结项测试时，STM32 和 XIAO 各自通过 USB 供电。板间只保留表中的两根串口线和一根地线。断电后再换线。
- 两块板之间没有 5V 跨接线。不要把 5V 接入 3V3。XIAO 若改用外部 5V 输入，厂家要求串联隔离二极管，参见 [Seeed 电源引脚说明](https://wiki.seeedstudio.com/xiao_esp32s3_getting_started/#power-pins)。本项目没有验证底板能否同时承担舵机和无线板的峰值负载。
- 这张图用于检查已装好的样机。摄像头数据、同步、时钟及各模块完整电源路径没有逐针核验，图中仅标出功能。不能据此直接制板或推断其他底板的引脚。
- 查芯片与板内电路时，可对照 [Seeed XIAO ESP32S3 v1.1 原理图 PDF](https://files.seeedstudio.com/wiki/SeeedStudio-XIAO-ESP32S3/res/XIAO_ESP32S3_SCH_v1.1.pdf) 和 [STM32H750 参考手册 RM0433](https://www.st.com/resource/en/reference_manual/rm0433-stm32h743-753-and-stm32h750-value-line-advanced-arm-based-32-bit-mcus-stmicroelectronics.pdf)。前者只覆盖 XIAO，后者介绍芯片外设，不包含本机底板布线。

## 2. 从手机按键到舵机转动

![软件架构图，上方为双向通信，下方为摄像头、图像校正、决策与控制形成的循环](figures/architecture.svg)

以手机按下「记忆引导」和「搜索并跟踪」为例。

1. [手机页面](../Mode-A/v462/radio/page.h)向无线板发出请求。[指令处理](../Mode-A/v462/radio/command.h)检查请求来源与画面是否新鲜，避免执行过期操作。
2. STM32 收到策略编号 3，读取 OV7725 的图像。[逐行校正](../Mode-A/v463/stm32/quality.h)比较两种颜色字节顺序，再缩小图像。[异常帧检查](../Mode-A/v463/stm32/guard.h)阻止严重坏帧参与学习和跟踪。
3. [特征匹配](../Mode-A/v463/stm32/core.h)在画面中寻找和示范杯子相似的区域。[控制逻辑](../Mode-A/v463/stm32/control.h)决定继续确认、追踪还是重新搜索。
4. [搜索入口](../Mode-A/v463/stm32/stream.c)更新舵机目标角度。下一帧能看到杯子有没有接近画面中心。XIAO 把新画面和状态送回手机。

## 3. 设备为什么有时停一下，有时开始扫？

```mermaid
flowchart TD
    A[学习杯子并开始搜索] --> B[按策略选择方向]
    B --> C{目标连续两帧通过确认？}
    C -->|通过| D[跟踪目标]
    C -->|未通过| E{搜索次数用完？}
    E -->|否| B
    E -->|是| F[停止搜索]
    D --> G{有效画面仍能匹配？}
    G -->|能| H[偏离时微调，居中时保持]
    H --> D
    G -->|暂时不能| I{连续三次未匹配？}
    I -->|否| D
    I -->|是| B
```

图中只画有效图像的主要路径。严重彩条帧会单独处理，连续六次异常会退出自主搜索。点击停止、无线控制超时也可以中断运动。每轮最多 15 步，最多三轮。

## 4. 用一次实测读懂控制结果

![根据目标角度指令绘制的阶梯曲线，先从 90 度到 102 度，再进入大范围扫描](figures/tracking.svg)

图的横轴以首次学习为零点，视频从学习前约两秒开始。纵轴使用 CSV 中的目标角度 goal_deg。图中每个台阶都来自一条记录，程序没有测量舵机轴的真实角度。

| 记录帧号 | 发生了什么 | 证据 |
|---|---|---|
| 10907～10909 | 杯子向一侧移动，主控开始纠偏 | 指令从 90° 经 93°、99° 调到 102° |
| 10911～10930 | 设备判断杯子已经居中 | 连续 20 帧状态为 7，跨度约 6.14 秒 |
| 10932～10934 | 反向移动后匹配失败 | 得分为 52、51、55，状态从 8 变为 9 |
| 10935～10961 | 舵机继续寻找，最后人工回中 | 反复扫描，未稳定锁定，结束目标为 90° |

这里验证了目标跟随和重搜触发。反向移动后的重锁仍不稳定。图表可以用 [render_figures.py](render_figures.py) 从结项 CSV 重新生成，运行时只需要 Python 3 标准库。

## 参考项目

文档组织参考了 [ESP-Drone](https://github.com/espressif/esp-drone) 对硬件资料和使用说明的分层，以及 [Adafruit Feather ESP32-S3 PCB](https://github.com/adafruit/Adafruit-Feather-ESP32-S3-PCB) 对引脚资料和电路文件的分开呈现。本文图纸依据本项目的接线、程序和测量记录绘制，其他开发板的引脚定义不适用于本机。
