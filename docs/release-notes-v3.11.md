# v3.11 发布说明

这一版不加工能，修的是**三个"看着像坏了、其实是链路在丢东西"的故障**：

- Wi-Fi 存了连不上，界面永远 `CONNECTING..`，用户只能猜；
- 屏幕随机出现**多条横线**，重绘越勤越明显；
- 语音识别"坏了"，实际是麦克风增益只有 27% 满幅。

外加中文长文本的排版从"每行居中"改成左对齐。

> 说明：中间还有一个未发布的 v3.10（宠物主页四角圆角 + 状态四格改深色卡片），
> 代码注释里保留原编号，一并发在这里。

---

## 一、Wi-Fi：连不上时自己换网

### 症状

设置里存着一个网络（`Xiaomi_3600`），但周围根本没有这个 AP。设置页永远显示
`CONNECTING..`，`STATUS` 里能看到一连串 `reason=201`（`NO_AP_FOUND`）刷了 100 多次。
**从界面完全看不出是"找不到这个网络"还是"正在握手"** —— 长得一模一样。

更糟的是：密码簿里明明存着别的网络，却一个都不会去试。

### 根因一：写配置根本没写进去

```
[NET] esp_wifi_set_config -> ESP_ERR_NVS_NOT_ENOUGH_SPACE
```

默认 `nvs` 分区只有 **20KB / 630 条目**，Wi-Fi 驱动、蓝牙、各种驱动都往里写。
塞满之后 `esp_wifi_set_config()` 返回 NVS 满，**Arduino 的 `WiFi.begin()` 见错就放弃**。

而它放弃得干干净净：不产生 disconnect 事件，`disconnect reason` 一直是 **0**，
日志里一句错误都没有。现象就是"永远连不上，而且没有任何线索"。

改法与 v3.9 的宠物存档同一个思路 —— **配置搬到 512KB 的 `nvs_data`**：

```cpp
nvs_flash_init_partition("nvs_data");
gPrefs.begin("rcfg", false, "nvs_data");
```

并新增 `cfgMigrateLegacy()`：把默认 `nvs` 里那份旧的 `rcfg` 逐键搬过来
（跳过长度 0 的），搬完 `nvs_erase_all()` 清掉旧命名空间，把 20KB 还给系统。

### 根因二：只有一个网络，失败就干等

`wifiRetryGap()` 现在按原因区分节奏，不再每 30 秒无脑重连：

| 失败原因 | 重试间隔 |
|---|---|
| 一般断线 | 30 s |
| `NO_AP_FOUND` | 60 s |
| `AUTH_FAIL` / 握手超时 | 180 s（没改密码前重连没意义） |

并新增 **`wifiFallbackTick()` 四阶段状态机**：主网络连不上 45 秒后，

```
阶段 0 空闲
  → 阶段 1 断开 STA，等驱动真的回到 IDLE
  → 阶段 2 异步扫描（最多个 10 秒，3 次失败放弃）
  → 阶段 3 按密码簿顺序逐个尝试，每个给 12 秒
```

**阶段 1 是必须的**：STA 还在 `connecting` 时 `scanNetworks()` 一律返回 `-2`，
而 `disconnect()` 是异步的 —— 紧接着扫必然失败。第一次就是在这里挂的。

候选 = **密码簿 ∩ 本次扫得到**，按"最近用过的在前"排序（不是按信号强度：
用户可能就是想连那个）。连上哪个就把哪个升为主网络并写回密码簿，换个地方不用再配。

全部候选都失败 → 冷却 5 分钟。期间照常重试主网络。

### 顺带：失败原因说人话

设置页 WIFI 行不再只有 `CONNECTING..`：

| 状态 | 显示 | 颜色 |
|---|---|---|
| 找不到 AP | `NO AP FOUND` | 橙 |
| 密码错 | `BAD PASSWORD` | 红 |
| 扫描中 | `SCANNING..` | 灰 |

### 串口：`WIFISET` 支持带空格的 SSID

```
WIFISET Xiaomi 13 Ultra|88212335     ← 推荐，`|` 分隔
WIFISET MySSID mypass                ← 兼容，SSID 不含空格时
WIFISET OpenNet                      ← 开放网络
```

写死从 SSID 里第一个空格切开是错的 —— 手机热点常叫 `Xiaomi 13 Ultra`。

还有一个坑：**已连接时 `set_config()` 不会拆掉旧链路**，会出现"配置写的是 A、
实际还连着 B"的假连接。所以命令里先 `disconnect(false,false)` 断一次再硬连；
断开后 `esp_wifi_connect()` 可能返回 `ESP_ERR_WIFI_STATE`（驱动还在退出上一次
connecting），内部重试 5 次 × 150ms。

---

## 二、屏幕横线 / 彩虹花屏

### 症状

画面随机出现**一条到几条横向色带**（内容是旧的、错位的），有时整屏泛彩虹条，
播放音频时最容易看见（重绘最频繁）。

### 根因：SPI DMA 描述符池只有 1 个

`ESP_PANEL_HOST_SPI_MAX_TRANSFER_SIZE` 决定了 `spi_bus` 的描述符池大小
= `ceil(值 / 4092)`。原来设的是 **2048** → **1 个描述符**。

于是每条故障链是这样接起来的：

1. 一块 45 行 = 32400 B，要分 16 段传，**每段要 1 个描述符，第 2 段就取不到**
   → `spi_device_queue_trans` 返回 `ESP_ERR_NO_MEM`；
2. `tx_color` 里 `num_trans_inflight` 要涨到 `trans_queue_depth`（当时是 10）才回收，
   而描述符只有 1~8 个 —— **等不到 10 就已经没描述符了**；
3. 中途失败的那块**不触发** `on_color_trans_done`（当时是 `NULL`），等待超时，
   下一块继续踩同一个坑。

而 `esp_lcd_panel_draw_bitmap()` **把面板驱动的返回值丢了**，所以函数返回 `ESP_OK`、
屏幕却整块没刷新 —— 你看到的就是一条旧内容的横带。

### 改法

| 参数 | 原值 | 现值 |
|---|---|---|
| `ESP_PANEL_HOST_SPI_MAX_TRANSFER_SIZE` | 2048（1 个描述符） | `360*360*2`（**64 个**） |
| `ESP_PANEL_LCD_SPI_TRANS_QUEUE_SZ` | 10 | **1** |
| `on_color_trans_done` | `NULL` | **二值信号量回调** |

**整屏一次发**：一块 = 259200 B = 64 个描述符、1 个 SPI 事务。
顺带把每帧 36 块的固定开销（每块 ~1ms）压掉：

```
v3.10  分 36 块送屏：45~61 ms/帧
v3.11  整屏一发      ：~27 ms/帧
```

`flushScreen()` 加锁串行（主循环 render / 云同步落盘后重绘会并发），
并把 `≥45ms` 的慢帧打出来 —— 录音时若频繁出现，就是麦克风 DMA 溢出的线索。

### 另一个坑：**别往 5MHz 那个 io 发刷屏数据**

`QSPI_Init()` 里先建了一个 **5MHz** 的 `io_handle` 用于读 ID / 配参数，
真正刷屏的是驱动内部**重新建好的 80MHz `panel_handle`**。

中间有一版试图用 `s_io`（那个 5MHz 的）发帧缓冲，**每次都是整屏彩虹条** ——
时序不满足 ST77916 的要求，数据被当成命令解析了。现在 `s_io` 只作"面板已就绪"标志，
刷屏**只走 `panel_handle`**。

---

## 三、语音识别"坏了"：其实是增益只有 27%

反馈是"备忘、录音、待办里的语音识别都坏了"。实测链路是通的：

```
[MIC] 93056 samples peak=8805 dcAvg=39
[ASR] task-started -> task-finished
```

`peak=8805` 是满幅（32767）的 **27%** —— ES7210 的 30dB 增益对这个麦克风偏低，
ASR 拿到的是偏小的信号，安静环境下断句阈值一卡就"什么都没听到"。

改为 **36dB**（4 处 `micBegin()` 默认值与调用点），并给每次录音加一行电平日志：

```
[MIC] <samples> peak=<峰值> dcAvg=<直流偏置> (gain 36dB; peak>30000 = 削波)
```

`peak` 长期贴着 30000 → 增益调回；`dcAvg` 明显不为 0 → 麦克风偏置异常。

---

## 四、中文长文本：左对齐 + 标点避头

小智页的"你说 / 小智说"原来**每行居中**。长句每行长度不同，左右边缘参差，
读起来像手写便条；断行还常把 1~2 个字挤到最后一行，看着像排版坏了。

新增 `drawWrapTextEx(..., align)`：

- `align=0` 左对齐（x = 左起点），`align=1` 居中（x = 行中心）；
- 按**整字符**累加像素宽，UTF-8 不会被切成半个字；
- **避头点**：断行时若正好轮到 `，。？！、；：）】》` 等，允许它超出 `maxW`
  挤在本行末尾 —— 比让 `？` 单独占一行好看得多；
- 正文起点跟着"你说"的行数走（中间留 6px）。原来固定在 y=152，
  "你说"两行时最后一行正好压在回复第一行上。

---

## 升级注意

**这一版没有改分区表**，可以直接 `arduino-cli upload` 刷 app：

```bash
arduino-cli compile --fqbn "esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,CPUFreq=240,UploadSpeed=921600,PartitionScheme=app5M_fat7M_16MB" .
arduino-cli upload  -p COM12 --fqbn "..." --input-dir .
```

从 v3.9 及更早升上来，首次启动会做一次**配置迁移**：

1. `nvs_flash_init_partition("nvs_data")`；
2. 默认 `nvs` 里的 `rcfg`（SSID / 密码簿 / 亮度…）逐键搬进 `nvs_data`；
3. 搬完 `nvs_erase_all()` 清掉旧命名空间。

日志里会看到 `[CFG] migrated ...` 与 `[CFG] cleared legacy rcfg`。
之后设置页改任何一项都会写进新分区，重启不再回滚。

**如果 Wi-Fi 还是连不上**：串口敲 `STATUS` 看 `reason=`
（`201` = 周围没有这个 AP；`15/204` = 密码错；`0` 且一直 CONNECTING = 配置没写进去），
再用 `WIFISET <ssid>|<pass>` 重配一次。

---

## 体积

| 项目 | 数值 |
|---|---|
| 固件 | 3,404,569 B（app 分区 64%，上限 5,242,880） |
| 静态 RAM | 103.5 KB（31%） |
| 帧率 | 整屏刷 27ms（原 36 块 45~61ms） |

## 已知限制

- 换网扫描时要停约 1~3 秒的 STA（异步扫描，主循环不卡，但网络 IO 会重试）
- 小智首次进入的"闪退"未复现，需要具体操作路径
- 英文模式下屏幕按键（暂停/退出/确定）仍是中文
- 19 款小游戏 HUD 只验证了 4 款
