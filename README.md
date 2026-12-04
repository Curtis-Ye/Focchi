# Focchi

![alt text](Focchi：让电机起舞.png)
基于 **STM32F103CB** 的 FOC（磁场定向控制）无刷电机驱动固件。

控制算法用 **Q15 定点**实现（1024 点正弦表 + 线性插值），Cortex-M3 无 FPU，定点化可避免软件浮点在中断里的开销。PID、测速、角度换算仍是 float，只在最内层的坐标变换上用定点。

当前已经跑到**速度闭环**：AS5600 提供机械角，TIM3 中断里做电角度换算与反 Park / 反 Clark 变换，TIM2 中断里跑速度环 PID 输出 Uq。

---

## 硬件

| 项目 | 型号 / 参数 |
|---|---|
| MCU | STM32F103CBT6，LQFP48，128 KB Flash / 20 KB RAM，Cortex-M3 |
| 系统时钟 | HSE 8 MHz 晶振 → PLL ×9 → **72 MHz** |
| 功率驱动 | **DRV8313** 三相驱动（数据手册见 [`drv8313.pdf`](drv8313.pdf)） |
| 位置反馈 | **AS5600** 磁性编码器，I2C1，12 位角度（0~4095） |
| 电机 | **7 极对**（见 `FOC.h` 的 `POLE_PAIRS`） |

## 引脚分配

| 引脚 | 功能 | 模式 | 状态 |
|---|---|---|---|
| PA8 | TIM1_CH1 | 复用推挽 | PWM — A 相 |
| PA9 | TIM1_CH2 | 复用推挽 | PWM — B 相 |
| PA10 | TIM1_CH3 | 复用推挽 | PWM — C 相 |
| PA1 | GPIO 输出 | 推挽，上电写**高** | 用途待明确（见下方说明） |
| PA15 | GPIO 输出 | 推挽，上电写**高** | 用途待明确（见下方说明） |
| PA2 / PA3 | USART2 TX / RX | 复用推挽 / 浮空输入 | 115200 8N1，开了 RX 中断 |
| PA4 / PA5 | GPIO 输入 | 上拉 | 预留（按键 / 限位开关？） |
| PA11 / PA12 | USB_DM / USB_DP | 复用 | USB FS 已初始化，无设备类 |
| PA13 / PA14 | SWDIO / SWCLK | 调试口 | SWD |
| PB0 / PB1 | ADC1_IN8 / IN9 | 模拟输入 | 采样通道已配，ADC 未启动 |
| PB6 / PB7 | I2C1 SCL / SDA | 复用开漏 | AS5600，100 kHz |
| PB8 / PB9 | CAN_RX / CAN_TX | 输入 / 复用推挽 | 750 kbit/s，AFIO 重映到 PB8/PB9 |
| PB10 / PB11 | I2C2 SCL / SDA | 复用开漏 | 预留 |
| PB13 | GPIO 输出 | 推挽，上电写**低** | 预留 |
| PD0 / PD1 | OSC_IN / OSC_OUT | 8 MHz 外部晶振 | HSE |

> PA1 / PA15 在 `gpio.c` 里被初始化为**高电平**推挽输出，`.ioc` 中没有标注用途。按 DRV8313 的典型方案通常是使能（EN）与休眠（nSLEEP）控制，请以实际原理图为准。
>
> CAN1 默认引脚是 PA11/PA12，`can.c` 里调用了 `__HAL_AFIO_REMAP_CAN1_2()` 把它挪到 PB8/PB9，从而把 PA11/PA12 让给 USB。

## 定时器与外设配置

| 外设 | 关键配置 | 结果 / 用途 |
|---|---|---|
| **TIM1** | PSC = 0，ARR = 1799，PWM 模式 1，CH1/CH2/CH3 | 72 MHz / 1800 = **40 kHz** 三相 PWM；**死区 = 0、刹车关闭** |
| **TIM2** | PSC = 71，ARR = 124 | 1 MHz 计数 → **8 kHz** 中断，跑速度环 / 位置环 |
| **TIM3** | PSC = 71，ARR = 99 | **10 kHz** 中断，跑 FOC 更新 |
| I2C1 | 标准模式 100 kHz | AS5600（7 位地址 `0x36`） |
| I2C2 | 标准模式 100 kHz | 已初始化，未使用 |
| USART2 | 异步 115200 8N1，开 RX 中断 | 上位机 / 调试（协议待定） |
| CAN1 | PSC = 16，SJW / BS1 / BS2 各 1 TQ，APB1 36 MHz | **750 kbit/s**（CubeMX 计算值 749 999） |
| ADC1 | ADCCLK = 12 MHz（PCLK2 / 6），IN8，1.5 周期采样，DMA1_CH1 循环 | 已配置，**全工程没有 `HAL_ADC_Start_*`** |
| USB | 48 MHz（PLL / 1.5），FS Device，8 端点 | 已初始化，无设备类 |
| SysTick | 1 kHz | 维护 `HAL_GetTick()`，`delayms()` 基于它 |

TIM1 属于高级控制定时器，**必须启动 PWM 输出才会置位 MOE**，否则引脚保持无效电平 —— 这一点在 `main.c` 里有对应注释。

## 目录结构

```
myFOC/
├── README.md
├── LICENSE                     MIT
├── .gitignore
├── drv8313.pdf                 DRV8313 数据手册
├── myFOC.xmind                 设计思路思维导图
├── sin-table.txt               Q15 正弦表生成结果（1025 项），粘贴到 FOC.c 的 sin_tab[]
├── extract_pdf.py              一次性脚本：从 drv8313.pdf 抽文字（输出未提交）
├── Focchi：让电机起舞.png
├── Focchi蓝白电机舞动徽章.png
├── Drivers/                    ⚠ 根目录残留的 HAL/CMSIS 副本，工程未引用（见「注意事项」）
└── code/                       CubeMX 工程根目录（.ioc 在这里）
    ├── myFOC.ioc               所有外设配置的源头，改配置从这里改
    ├── .mxproject              CubeMX 内部缓存
    ├── Core/
    │   ├── Inc/
    │   │   ├── main.h  init.h  control.h  FOC.h  PID.h  AS5600.h
    │   │   ├── filter.h  delay.h
    │   │   ├── adc.h  can.h  dma.h  gpio.h  i2c.h  tim.h  usart.h  usb.h
    │   │   ├── stm32f1xx_hal_conf.h  stm32f1xx_it.h
    │   │   └── Backup/         旧版头文件快照 *.h.bak
    │   └── Src/
    │       ├── main.c  init.c  control.c  FOC.c  PID.c  AS5600.c  filter.c  delay.c
    │       ├── adc.c  can.c  dma.c  gpio.c  i2c.c  tim.c  usart.c  usb.c
    │       ├── stm32f1xx_it.c  stm32f1xx_hal_msp.c  system_stm32f1xx.c
    │       └── Backup/         旧版源文件快照 *.c.bak
    ├── Drivers/                STM32F1xx HAL 驱动与 CMSIS（厂商代码，一般不需要改）
    └── MDK-ARM/                Keil MDK 工程
        ├── myFOC.uvprojx       Keil 工程文件
        ├── myFOC.uvoptx        调试器 / 断点 / 窗口布局
        ├── startup_stm32f103xb.s
        └── EventRecorderStub.scvd
```

> Keil 工程的相对路径（`../Core/...`、`../Drivers/...`）都以 `code/MDK-ARM/` 为基准，所以 **`.ioc` 与 `Core/`、`Drivers/` 必须留在 `code/` 下**，不要只把 `MDK-ARM` 单独挪走。

## 控制架构

```
AS5600 ──I2C1──► encoder_task()          主循环 while(1) 里不停读（阻塞式）
                     │ ① g_current_angle  机械角 0~360°
                     ▼
TIM3 中断 10 kHz ──► 电角度 = (g_current_angle - g_machine_angle_offset) × POLE_PAIRS
                     │ ② FOC_control(电角度, g_uq_out)
                     │    反 Park → 反 Clark → 占空比 → TIM1 CCR
                     ▼
TIM1 40 kHz ──► 三相 PWM（PA8 / PA9 / PA10）
                     ▲
                     │ ③ g_uq_out
TIM2 中断 8 kHz ────► current_mode == VELOCITY → get_velocity() + velocity_control(test_velocity, g_velocity)
                      current_mode == POSITION → position_control(10.0)   // 目标角度硬编码 10°
```

三个环节的频率差是设计要点：**FOC 内环最快（10 kHz）**、**速度环次之（8 kHz）**、**编码器采样最慢（主循环 I2C，受总线速率限制）**。TIM3 每次都用最新的机械角重算电角度，所以编码器采样慢不会让控制停摆，只会带一点相位滞后。

## 控制算法（`FOC.c`，Q15 定点）

1. `angle_reverse()` — 机械/电角度（度）→ 0~65535 的定点角度（一圈 = 65536）
2. `sin_q15()` / `cos_q15()` — 查 `sin_tab`（1024 点 + 1 个收尾点），再做 6 位线性插值（`angle & 0x3F`），余弦复用正弦查表加 90°（16384）
3. `park_inverse()` — 反 Park 变换，(Ud, Uq) → (Uα, Uβ)
4. `clark_inverse()` — 反 Clark 变换，(Uα, Uβ) → (Ua, Ub, Uc)
5. 占空比 = `(U + 32768) * ARR >> 16`，并限幅到 `[0, ARR]` 后写入 TIM1 的 CCR

占空比满量程直接取 `htim1.Init.Period`，避免和 `tim.c` 两处硬编码不一致。

代码注释里记了几个踩过的坑，改动时别踩回去：

- `park_inverse()` 的中间结果**必须用 `int32_t` 承接**。若用 `uint16_t`，负半周会回绕成大正数，再被 `sat_q15()` 钳到 +32767。
- `clark_inverse()` 里 `-1 / 2` 是整数除法（结果为 0，会整个丢掉 Uα 项），必须写成 `(int32_t)U_alpha / 2`；`>> 15` 的优先级低于 `+`，乘法项要加括号。
- Q15 正弦表的生成结果在 [`sin-table.txt`](sin-table.txt)，改表就重新生成整个数组粘回去。

## 上电时序（`main()`）

1. `HAL_Init()` → `SystemClock_Config()`（HSE 8 MHz → PLL ×9 = 72 MHz，Flash 2 等待周期，ADCCLK 12 MHz，USBCLK 48 MHz）
2. `Sys_init()` — 调用所有 `MX_*_Init()`（GPIO / DMA / CAN / I2C1 / TIM1 / USART2 / TIM3 / ADC1 / I2C2 / TIM2 / USB），再做 `position_control_init()` 与 `velocity_control_init()`
3. `HAL_TIM_PWM_Start()` × 3 —— 开 PWM 并置位 MOE
4. `encoder_zeroing()` —— **转子必须能自由转动**：延时 1 s 等电源稳定 → 向电角度 270° 通电 300 ms 把转子吸到固定位置 → 读 AS5600 存进 `g_machine_angle_offset` → `FOC_control(0, 0)` 撤掉力矩
5. 启动 TIM3 / TIM2 中断与 USART2 单字节接收中断
6. 主循环只跑 `encoder_task()`，不停刷新 `g_current_angle`

## 参数速查

| 位置 | 宏 / 变量 | 当前值 | 说明 |
|---|---|---|---|
| `FOC.h` | `POLE_PAIRS` | 7 | 极对数，换电机必须改 |
| `FOC.h` | `open_loop_Uq` | 6000 | 对齐用的 Uq（Q15），`encoder_zeroing()` 用 |
| `FOC.h` | `SIN_TAB_SIZE` / `_SHIFT` / `_FRAC_MASK` | 1024 / 6 / 0x3F | 表长与插值位数 |
| `FOC.h` | `FOC_CALL_FREQ` | 10000.0f | 只被开环残留函数使用 |
| `control.c` | `UQ_MAX` | 30000.0f | Uq 上限，把峰值占空比压在 96% 以下 |
| `control.c` | `VEL_UQ_MAX` | 12000.0f | 速度环输出限幅（调试期的保守值） |
| `control.c` | `VEL_SAMPLE_DT` | 0.0002f | 测速采样周期，见「注意事项」第 1 条 |
| `control.c` | `pos_pid` | Kp 250 / Ki 1 / Kd 800，限幅 ±30000，积分限幅 1000 | 位置环 |
| `control.c` | `vel_pid` | Kp 8 / Ki 0.3 / Kd 0，限幅 ±12000，积分限幅 20000 | 速度环（PI） |
| `control.c` | `uq_sign` | 1 | 力矩方向，改成 -1 等价电角度整体 +180° |
| `filter.c` | `low_pass_filter(3, 10, ·)` | α = 0.3 | 速度一阶低通 |
| `main.c` | `current_mode` | `VELOCITY` | `POSITION` / `VELOCITY` |
| `main.c` | `test_velocity` | 0.0f | 速度环目标值（度/s），调试器里改 |

> PID 的 Kp/Ki/Kd 是以**实际调用周期**为前提调的。改 `tim.c` 里 TIM2 的 ARR/PSC 就等于改了速度环周期，参数必须重调。

## 编译与烧录

**前置条件**

1. **Keil MDK-ARM 5（µVision）**。工程由 CubeMX 按 `MDK-ARM V5.32` 生成，CubeMX 版本 6.18.1，固件包 `STM32Cube FW_F1 V1.8.7`。
2. **`Keil.STM32F1xx_DFP.2.4.1` 器件包**（工程里写死了这个版本）。没装的话打开工程会提示缺 Device，在 Pack Installer 里搜索 `STM32F1` 安装即可。
3. **ARM Compiler 5**。工程里 `uAC6 = 0`，即使用 AC5（armcc）。**Keil MDK 5.37 以后默认不再附带 AC5**，如果编译报找不到编译器，需要单独安装 Arm Compiler 5，或在 `Project → Options for Target → Target` 里改成 `Use default compiler version 6`（切 AC6 可能需要处理少量编译选项差异）。

**步骤**

```
1. 打开 code/MDK-ARM/myFOC.uvprojx
2. Build (F7)
3. Download (F8)
```

- 编译选项里定义了 `USE_HAL_DRIVER, STM32F103xB`，已勾选生成 HEX（产物 `myFOC.hex`）。
- `uvoptx` 里的调试器选的是 **CMSIS-DAP**（`BIN\CMSIS_AGDI.dll`）。工程**不提供** `.dbgconf`，换调试器（ST-Link / J-Link）需要在 `Options for Target → Debug` 里自己选。
- `code/MDK-ARM/myFOC/`（`.o` / `.axf` / `.hex` / `.map` 等编译产物）、`code/MDK-ARM/RTE/`、`myFOC.sct`、`EventRecorderStub.scvd` 和 `*.uvguix.*` 都由 Keil 首次编译时自动生成，已加入 `.gitignore`，不需要也不应该提交。
- 若把根目录那份冗余的 `Drivers/` 删掉，Keil 工程不受影响（它引用的是 `code/Drivers/`）。

## 调试要点

不用串口也能把环路调起来：把下面这些全局量丢进 Keil 的 Watch / Logic Analyzer 窗口即可。

| 变量 | 含义 |
|---|---|
| `g_current_angle` | AS5600 读到的机械角（0~360°） |
| `g_elec_angle` | 换算后的电角度（0~360°） |
| `g_velocity` | 测速结果（度/s，已低通） |
| `delta_angle` | 单个测速周期的角度差（度），直接反映编码器噪声 |
| `pid_error` / `pid_output` | PID 输入误差 / 原始输出 |
| `g_uq_out` | 最终送给 `FOC_control()` 的 Uq（已乘 `uq_sign`） |
| `uq_sign` | 可实时改的力矩方向符号 |
| `test_velocity` | 可实时改的速度目标 |
| `g_angle_updates` / `g_angle_errors` | 编码器采样成功 / 失败计数，判断数据新鲜度 |
| `AS5600_FailCount` / `ConsecFail` / `RecoverCount` | I2C 故障统计 |
| `AS5600_Status` / `Agc` / `Magnitude` | 磁场诊断（`Status` 期望 0x20；角度异常时先看这三个） |
| `AS5600_LastSR1` / `LastSR2` | 总线原始寄存器快照，`ErrorCode` 看不到 BERR/ARLO/OVR |

`AS5600.c` 里内置了失败重试与**总线自恢复**：连续 3 次读失败后 `HAL_I2C_DeInit()` → 用 GPIO 手动打 9 个 SCL 脉冲解锁总线 → 重新 `MX_I2C1_Init()`。调 `AS5600_I2C_Recover()` 也可以在调试器里手动触发。

## 当前状态

- ✅ **速度闭环可用**：TIM2 8 kHz 里 `get_velocity()` → `velocity_control(test_velocity, g_velocity)` → `g_uq_out`，TIM3 10 kHz 里据此输出。
- ⚠️ **位置环代码完整但未验证**：`position_control()` 已实现（含 0/360° 环绕误差归一化），但 TIM2 里的目标角度写死成 `10.0`。
- ⚠️ **力矩方向需要现场确认**：`uq_sign` 的注释记录了"速度环曾变成正反馈、手拨一下就自持加速"的现象。上电前先确认 `uq_sign` 方向正确、`VEL_UQ_MAX` 保持保守值。
- ⚠️ **没有电流环**：`g_uq_out` 是电压矢量幅值而不是电流指令，母线电压波动或转速升高时力矩会下降（典型 V/F 特性）。

已经写好但**还没接进控制环**的部分：

- `adc.c` — ADC1 单通道 + DMA 已配置，但全工程没有 `HAL_ADC_Start_*`
- `can.c` / `usb.c` / `i2c.c`(I2C2) — 外设初始化到位，无协议、无设备类、无用途
- `usart.c` — 只有单字节接收中断的启动，没有 `HAL_UART_RxCpltCallback`（旧版在 `Backup/usart.c.bak` 里），收完第一个字节就停了
- `AS5600_ReadDiagnostics()` — 已实现，未调用

待办：

- [ ] 电流采样：当前 ADC 只配了 IN8 单通道、软件触发，做电流环前需要补采样电路（双电阻 / 三电阻 / 霍尔）、多通道扫描配置与定时器触发
- [ ] 接入 AS5600 闭环的验证：确认 `g_machine_angle_offset` 标定可靠、`uq_sign` 方向正确后开放 `VEL_UQ_MAX`
- [ ] 速度环加 Ki 消稳态误差（现在是 Kp 8 / Ki 0.3，仍在保守调试区间）
- [ ] 位置环去掉硬编码的 `10.0` 目标角度，改为可设
- [ ] 统一 `VEL_SAMPLE_DT` 与 TIM2 实际 8 kHz 采样周期（见下）
- [ ] 补串口上位机协议（收数 + 设速度 / 切模式），并把 `test_velocity` 改成可外部写入
- [ ] 清理未使用的常量与变量：`CTRL_FREQ_HZ`、`VEL_DIV`、`VEL_LPF_ALPHA`、`velocity_updated`、`usart_data`、`rx_complete`
- [ ] 清理开环残留：`FOC_OpenLoop_Update()`、`foc_calibrate_phase()`、`phase_sequence` 已不再被调用
- [ ] 明确 PA1 / PA15 与预留脚 PA4 / PA5 / PB13 的用途并补进本文档
- [ ] CAN / USART2 的通信协议
- [ ] 补死区时间与刹车 / 过流保护（当前 TIM1 死区为 0、`BreakState` 关闭，只适合 DRV8313 这类内置死区与保护的集成驱动）

> 改外设配置请用 STM32CubeMX 打开 `code/myFOC.ioc` 重新生成，不要手改 `code/Core` 里 CubeMX 托管的部分（`/* USER CODE BEGIN */` 与 `/* USER CODE END */` 之间的代码会被保留）。

## 注意事项

1. **测速采样周期与实际调用频率不一致**：`get_velocity()` 里 `v_raw = d / VEL_SAMPLE_DT`，`VEL_SAMPLE_DT = 0.0002f`（5 kHz），但 TIM2 实际以 **8 kHz** 调用它。这会让速度读数只有真值的约 **0.625 倍**（5/8），速度环参数是在这个换算关系下标定的 —— 改 `VEL_SAMPLE_DT` 必须同步重调速度环。`control.c` 顶部关于 `CTRL_FREQ_HZ 200` 和 `VEL_DIV 10` 的注释是早期设计残留，对应的分频测速逻辑并没有实现。
2. **开环与闭环共存**：`FOC.c` 里仍留着 `open_loop_elec_angle` / `FOC_OpenLoop_Update()` / `foc_calibrate_phase()`，它们不再被 `main()` 调用，但会被编进固件。
3. **主循环是阻塞式 I2C**：`encoder_task()` 在 `while(1)` 里同步读 AS5600，一次成功读取约 0.5 ms（100 kHz 下 2 字节），失败时最坏再叠 3 ms 超时（`AS5600_TIMEOUT_MS`，另加 HAL 内部最多 25 ms 的 BUSY 等待）。这也是电角度更新会有抖动的根源。
4. **`Backup/` 下是旧版快照**（`*.c.bak` / `*.h.bak`），不参与编译，但会干扰全文搜索 —— 查代码时注意别搜到 `.bak` 里。
5. **根目录的 `Drivers/` 是冗余副本**：Keil 的包含路径是相对 `code/MDK-ARM/` 的 `../Drivers/...`，指向 `code/Drivers/`；根目录那份没有被任何工程文件引用，确认后可删除。
6. `extract_pdf.py` 是一次性脚本，里面写死了绝对路径（`D:\硕士生涯\...`），换机器跑不了，用完可以直接删。

## 许可证

本项目采用 **MIT License**，见 [`LICENSE`](LICENSE)。

`code/Drivers/` 下是 STMicroelectronics 与 ARM 的第三方代码，各自遵循其目录内的 `LICENSE.txt`：

- `STM32F1xx_HAL_Driver/` — ST 的 BSD-3-Clause
- `CMSIS/` — ARM 的 Apache-2.0

![alt text](Focchi蓝白电机舞动徽章.png)
