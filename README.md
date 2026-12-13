# RoundClock · ESP32-S3 圆形桌面终端

一块 **360×360 圆屏** 的桌面小终端。表盘、应用中心、十来个小应用，全部界面**自己画**——
不依赖 LVGL，直接往 RGB565 帧缓冲里写像素再推屏，所以整块屏的每一个弧线、每一圈刻度、
每一个像素的字距都是可控的。

| 模拟表盘 | 数字表盘 | 音乐 |
|---|---|---|
| ![](docs/screenshots/01-analog.png) | ![](docs/screenshots/02-digital.png) | ![](docs/screenshots/03-music.png) |

| 航班雷达 | 番茄钟 | 小智语音（连续对话中） |
|---|---|---|
| ![](docs/screenshots/04-radar.png) | ![](docs/screenshots/05-pomodoro.png) | ![](docs/screenshots/08-xiaozhi.png) |

| 团子主页（画面 1.1 倍铺开） | 街机目录（240 方屏 + 四周虚拟键） |
|---|---|
| ![](docs/screenshots/09-dango-home.png) | ![](docs/screenshots/10-dango-arcade.png) |

> 截图来自真机帧缓冲回读（`SHOT` 命令 → USB-CDC 传回 → PNG），不是设计稿。

---

## 硬件

| 项 | 规格 |
|---|---|
| 主控 | ESP32-S3 · 8 MB PSRAM(OPI) · 16 MB Flash |
| 屏幕 | 1.85" 360×360 **ST77916**，QSPI（SCK40 / D0-46 / D1-45 / D2-42 / D3-41 / CS21 / RST3 / BL5） |
| 触摸 | **CST816S**（0x15，SDA11 / SCL10 / INT4） |
| 音频 | **ES8311** 播放 codec（0x18）+ **ES7210** 麦克风 ADC（0x40）+ I2S（MCLK2 / BCK48 / LRCK38 / DOUT47 / DIN39）+ PA_EN=GPIO9 |
| 时钟 | **PCF85063** RTC（0x51）+ 备份电池 |
| 电量 | **BQ27220** 电量计（0x55） |
| 存储 | microSD（SD_MMC 4-bit：15/14/16/17/12/13） |
| 按键 | 仅 BOOT=GPIO0 可用（PWR 为硬件锁存，读不到） |

整机是"演示性优先"的设备：屏幕永远有内容、字号大、按键好按。

---

## 交互模型

三层，全靠手势，页面上没有返回键：

```
   表盘  ←──────→  应用中心  ←──────→  某个应用
   ↑                                        │
   └──────────── 任意应用上滑 = 回表盘 ─────┘
```

- **表盘**是一块页两种脸：模拟 / 数字，**二选一**，只显示选中的那一张。
  入口有两个（改的是同一个值）：**设置页 FACE 行**，或表盘上**点轴心（r ≤ 34）/ 上滑**快捷切换；
  选择写 NVS（`rcfg/face`），掉电保留。左右滑进应用中心。
- **应用中心**是 10 格正三角形（1+2+3+4）：设置坐顶点，往下两格三格四格。预留位画虚线环，
  点一下只提示「待扩充」。
- 任意应用内**上滑回表盘**，其余方向回应用中心。
- **页面上不画返回键**：左右滑（或下滑）就是返回上一层，标题栏左侧不再有 `<`。
- 子页（曲库、城市、录音列表、选词书、期限、小智绑定）**滑一下只关自己这一层**，不会连跳两层。
- **设置页**任意方向滑动退出，回到进来时那一页；**配网页**列表态左右滑回设置，
  键盘态任意滑动取消输入回列表（上下滑仍留给列表滚动）。
- **任意页上半屏下拉**呼出设置（亮度 / 音量 / Wi-Fi）；宠物页、设置页、配网页不响应，
  两个列表态（曲库浮层、Wi-Fi 扫描）把上下滑留给列表本身。
- 触摸全部自己做：100 Hz 读 CST816S 原始寄存器，抬手时算位移——
  **≥26 px 判滑动 / ≤18 px 且 ≤600 ms 判点击**。功能键一律 `fillCircle`，圆角矩形会和屏幕弧线打架。

---

## 功能

**① 表盘** — 模拟版是罗马刻度 + 三针 + AERO 花体标识，日期/星期用两个**立体倒角窗**（仿 Lange Datograph
布局），窗口字体是单独生成的 4-bit AA 字库；数字版是 AA 大数字 + 外圈橙弧走秒 + 天气块。
底部副盘是弧形电量，6 格沿弧排布。

**② 音乐** — 三个音源共用一套播放器：**网络电台**（12 条 MP3 直链）、**TF 卡本地文件**（递归两层、上限
20 首）、**播客 RSS**（解析 `<enclosure>`，自动剥掉 podtrac / spotify 之类跟踪跳转）。曲库浮层支持分页。
屏幕最外圈的橙弧就是播放进度，**可以拖动**：按住环带（半径 148–180）拉着走，末端会跟一颗白色把手，
松手即跳转，副信息实时显示 `SEEK mm:ss / mm:ss`。拖动要 `setFilePos()`，而音频库要求
`AUDIO_LOCALFILE`，所以播客（网络 m4a 流）走的是**先缓存后本地**：第一次播某集时一边放一边
把整集存进 TF 卡的 `/POD/p<url哈希>.m4a`，环显示暗铜色并提示「缓存中 N% 完成后可拖」；
存完下次再点就命中本地文件，环变橙色，随意拖。缓存最多留 6 集，按写入时间淘汰旧的。

**③ 航班雷达** — 极坐标雷达 + 扫描扇区，数据来自 [adsb.lol](https://adsb.lol) 免密钥公开 API
（250 nm 内真实目标）。呼号标签自动避让，右侧放不下就翻到左侧。N/E/S/W 与标题都垫同背景底片，
扫描线扫过不会穿字。

**④ 小智语音** — 真正的 [xiaozhi-esp32](https://github.com/78/xiaozhi-esp32) 协议，
不是自己拼的：**16 kHz 上行 Opus / 24 kHz 下行 Opus**，双向 WebSocket + 文本帧 JSON。
说完自动断句、服务器回 STT 文本、TTS 音频边收边播，**播完自动接着听**——连续对话不用按键。
再点一下是插话。

**⑤ 录音机** — 首先是录音机：`/REC/RECxxxx.WAV`，16 kHz / 16 bit / 单声道，单段 60 秒上限。
点文件名进列表，上下滑翻页、左右滑返回；点条目只选中，底键播放 / 纪要 / 删除（删除点两次确认）。
「纪要」是可选的附加动作：云端转写后写进同编号的 `/REC/RECxxxx.TXT`，
阅读页分页查看，也能单独删纪要而保留录音。有纪要的条目带绿色小圆点。

**⑥ 番茄钟** — 15/25/45 三档。**外圈整条环就是倒计时**：满格起步、顺时针缩短到归零。四轮后自动长休息。

**⑦ 待办 / 备忘** — 说一句「明天下午三点开会」就能落一条待办，按本地日期排序，到期高亮。

**⑧ 背单词 / WorkBuddy 桌面伙伴** — 单词卡按词书分批，题干用 Georgia 衬线字；
右上角喇叭键控制发音（进新题自动读、点单词重播，需 Wi-Fi，开关存 NVS）。
**进度会续背**：当前词书、本轮队列、随机种子、走到第几题整包存 NVS（`rcfg/wd.prog`），
关机、重启、退出再进都从原题继续；只有换词书或点「再来」才从头开始。
宠物升级为 WorkBuddy Buddy：参考 anthropics/claude-desktop-buddy 的七态设计
（sleep / idle / busy / attention / celebrate / dizzy / heart），五种 ASCII 精灵，
会话/授权/token 状态由桌面桥接器逐行 JSON 推送；待授权时屏上直接 OK / NO，
响应时长与 token 累计（每 5 万一级）存 NVS。没有桥接器时 DEMO 模式自己循环演示。
旧版拓麻歌子宠物已封存为 `firmware/pet_v29_sealed.h`。

**⑨ 团子宠物（Dango）** — [digipet_-esp32](https://gitee.com/weixiaoyixiahaha/digipet_-esp32) 的
**源码级移植**，不是照着重画：上游 `ui/ app/ core/ events/ drivers/ games/` 原样收进
`firmware/src/dango/`（C 代码在 C++ 里用 `extern "C"` 包一层直接编），界面全部走上游自己的
`display_*` 绘图 API。本项目只提供一个垫片 `src/dango/gfx_shim.cpp`：上游按 240×240 画到
PSRAM 画布，垫片负责换算到 360 圆屏，并把上游 16×16 点阵字体（Unifont 子集，2164 字）接过来。

一块圆屏塞方形画面，两套摆法：

- **主页** 1.1 倍（264×264）居中 —— 页眉、房间、9 个功能图标、页脚一个不少；
- **其余页**（选蛋 / 状态 / 商店 / 街机 / 游戏）240×240 原尺寸居中，四周留白正好当虚拟键。

五颗虚拟键都是**四角全落在圆内的完整圆角块**，不是顺着弧线切出来的月牙（那种两头会缩成尖）。
键义照上游不动：**START = 暂停、B = 返回、A = 确认、左右 = 移动**，长按确认 = 上游的
「长按 OK 打开菜单」；点画面空白等于按 A。

内容全在：三颗蛋孵化、喂食 / 清洁 / 旅行 / 工作、64 种食物 + 37 种作物、职业系统、
**19 款小游戏**（贪吃、节奏、弹珠、赛车…）、天气联动。95 张精灵图 RLE 压到 266 KB 放 flash，
开机解压进 PSRAM（2.65 MB）。

**全量中文 + 独立存档分区**（v3.9）：847 条界面文案（含 19 款游戏的 HUD、结算、道具说明），
专名（地点 / 怪物 / 商品 / 事件 / 武器型号）保留英文。存档搬进独立的 **512KB `nvs_data`**
分区 —— 之前的 20KB nvs 装不下 1080 字节的宠物栏（要 136 个连续条目），
`nvs_set_blob` 一直静默失败，断电就回档。现在每 180 秒自动存一次，做任何操作也会立即存。

**Wi-Fi 自己换网 + 显示管线加固**（v3.11）：默认 20KB nvs 写满后
`esp_wifi_set_config()` 返回 `ESP_ERR_NVS_NOT_ENOUGH_SPACE`，Arduino 的 `WiFi.begin()`
见错就放弃 —— 而且不产生任何事件、`reason` 恒为 0，现象是"永远 CONNECTING、毫无线索"。
配置搬进 `nvs_data`，再加一个四阶段换网状态机：主网络连不上 45 秒就停 STA、扫描、
按密码簿顺序逐个试，连上哪个就升为主网络。屏幕随机横线的真因也在这里修掉了 ——
SPI DMA 描述符池只有 1 个（`MAX_TRANSFER_SIZE=2048`），大块传输第 2 段就 `NO_MEM`，
而面板驱动的返回值被丢弃，于是"返回成功但整块没刷新"。改成整屏一发（64 个描述符），
刷屏 45~61ms → 27ms。语音识别偏弱是麦克风增益只有 27% 满幅，30 → 36dB。
说明见 [`docs/release-notes-v3.11.md`](docs/release-notes-v3.11.md)。

**v3.12 候选版** 修复配置迁移、待办等数据重启后丢失、Wi-Fi 扫描重试和音频库编译问题。详见[升级说明和验收清单](docs/release-notes-v3.12.md)。

**账号同步（只读）** — WorkBuddy 官方没有给 ESP32 的设备配对 API，但本机已登录账号的
积分 / 连续天数 / 成长能量有只读通道。`tools/workbuddy_account_sync.py` 复用积分助手技能
读取当前账号快照，映射成设备 JSON 推送：屏上信息栏显示真实「积分 / 连续天数 / 能量」，
积分每 1000 升一级。`python tools/workbuddy_account_sync.py COM12` 同步一次，
`--dry-run` 只看不下发，`--loop --interval 300` 定时同步，`--file` 可离线调试。
不签到、不领奖、不派旅行，不打印任何凭据。

**WiFi 云端推送（推荐摆放用法）** — 设备不必插着电脑。`buddy-relay/` 是一个部署在
WorkBuddy 云的单端口 HTTP 中转（Python 标准库，数据落本地 JSON，按 token 隔离）：
桌面 `buddy-relay/agent.py --relay <链接> --sharecode <码> --token <密钥> --watch --account`
上报账号快照 + 审计日志里的待授权事件并取回设备决策；设备串口
`WBCLOUD <完整分享链接> <密钥>` 配一次，之后每 5s 经 WiFi 轮询 `/api/state`。
屏上七态随之变化：有待授权=待授权、有活跃会话=忙碌（显示「进行N」）、
活跃会话归零=完成（显示「完成N」并撒花）、离线=睡眠。触摸 OK/NO 回传决策，
agent 取回后打印；加 `--send-keys` 且 WorkBuddy 在前台时才会模拟 Enter/Esc，默认关闭。
审计日志没有任务开始/结束事件，「进行中」用最近 180s 有工具活动的不同会话数近似。
串口仍可用：`WBCLOUDSTAT` 查状态、`WBCLOUDNOW` 立即拉一次、`WBCLOUDOFF` 退回纯串口 DEMO。

**⑩ Wi-Fi 配网** — 完全在设备上完成：扫周边 → 点 SSID → 屏上 QWERTY 输入 → 写 NVS 重启。
不需要手机或电脑。密码簿记住最近 5 组。**密码簿里已有的网络，点行主体直接连**（不再要求
再点一次 JOIN 确认）；要改密码就点行尾那个「改」字进键盘。

**⑪ 设置** — 亮度 10–100、音量 0–21、Wi-Fi 入口、城市选择、表盘换脸。配置存 NVS，重启保留。
音量中间那颗喇叭键是**一键静音**：点一下归零、再点还原静音前的档位（没记到就回 12/21）。
音量写在 ES8311 的 DAC 上而不是播放库的软件音量，所以**小智语音同样受控**
（小智是直写 I2S PCM，绕过播放库）。

**锁屏** — BOOT 键开关。息屏后触摸全部忽略，避免口袋里误触。

---

## 快速开始

需要 **Arduino IDE 的 arduino-cli** + **esp32 core 3.0.7**（IDF 5.1）。
更高版本未验证，更低版本缺 `ledcAttach` / `quad_mode`。

```bash
cd firmware
build.bat            # 编译
flash.bat COM3       # 烧录（端口改成你的）
```

FQBN：

```
esp32:esp32:esp32s3:FlashSize=16M,PSRAM=opi,CDCOnBoot=cdc,CPUFreq=240,\
UploadSpeed=921600,PartitionScheme=app5M_fat7M_16MB
```

`app5M_fat7M_16MB` 是本工程用的分区（自定义分区文件在 `firmware/partitions/`）。**因为塞进了 Opus 编解码器，
app 分区必须 ≥ 4 MB**，旧的 `app3M_fat9M` 装不下。

**首次配网**：设置页首行 `WIFI` → 选 SSID → 输入密码 → `JOIN`。
彩云天气 token 可留空（会自动走免密钥的 Open-Meteo / MET Norway）。

构建时使用 ArduinoJson 7.4.2 和 ESP32-audioI2S 3.4.0。将 `firmware/partitions/boards.local.txt` 中的配置合并到 ESP32 Core 3.0.7 根目录的同名文件，将 `app5M_fat7M_16MB.csv` 复制到该 Core 的 `tools/partitions/`。

**音频库要打两个补丁**。从未修改过的 3.4.0 开始，在仓库根目录执行，按实际位置修改 Arduino 库目录。

```sh
ARDUINO_LIBRARIES="$HOME/Arduino/libraries"  # 内含 ESP32-audioI2S/src/
patch -d "$ARDUINO_LIBRARIES" -p1 < firmware/patches/ESP32-audioI2S-3.4.0-roundclock.patch
patch -d "$ARDUINO_LIBRARIES" -p1 < firmware/patches/ESP32-audioI2S-3.4.0-fullduplex.patch
```

第一个修 `zeroI2Sbuff()` 里破坏 GDMA 回收的 preload（不修会播放 0.3 秒后永久静音）；
第二个开 I²S 全双工并导出 RX/TX 句柄（小智和录音机都要用它直接读写 DMA）。

**Opus 源码已经 vendor 进来了**（`firmware/src/opus`，libopus 1.3.1 定点版裁剪），
Arduino 会递归编译 `src/`，不用额外装库。重新生成方式见
[`firmware/src/opus/README-LICENSE.txt`](firmware/src/opus/README-LICENSE.txt)。

---

## 架构要点

### 自绘帧缓冲，不用 LVGL

LVGL 在 360×360 圆屏上要额外处理圆形裁剪、自定义控件、字体子集，反而不如直接画。
整屏是一块 PSRAM 里的 `uint16_t[360*360]`（259 KB），所有图元都作用在它上面，最后整块推给 QSPI 屏。

字库全部是**离线生成的位图**：

- `FONT12 / FONT16 / FONT24` — 1-bit 点阵。FONT16 是 GB2312 全表，FONT24 只有约 170 字的小字表
- `font_aero.h` — 花体标识（88×22 4-bit AA）
- `font_dial.h` — 表盘窗字体（Century Schoolbook Bold 风格，4-bit AA，字母横向压缩 12%）
- `FONT_BIG_AA` — 44×64 4-bit AA 大数字

生成器在 `firmware/tools/`（PIL + 系统 TTF，改参数重新生成即可）。

### 音频、网络、触摸都是独立任务

`ESP32-audioI2S` 的 `loop()` 一旦放主循环，一点播放整屏就卡死。现在：

| 任务 | 核 | 优先级 | 干什么 |
|---|---|---|---|
| `audioTask` | 0 | 1 | `Audio` 对象的 `new` / `loop()`，三音源共用命令队列 |
| `netTask` | 1 | 1 | 所有 HTTPS：天气、雷达、百炼、绑定、Qwen |
| `xzchat` | 1 | 2 | 小智会话：WS 收包 + Opus 编解码 + 边收边播 |
| `micTask` | 1 | 2 | 100 Hz 采音，3 点均值降采样 48k → 16k |
| `touchTask` | 1 | 3 | 100 Hz 读触摸 |
| 主循环 | 1 | — | 只做绘制、手势分发、串口命令 |

### I²S 是全双工共享的

ES8311（播放）和 ES7210（录音）挂在同一组 BCLK/LRCK 上，所以**采样率被播放侧锁死在 48 kHz**。
录音时按 48k 收、3 点降采样到 16k；小智下行 24k 则线插值上采样回 48k。
**TX/RX 都是 16 bit 立体声**，写单声道会让音调掉八度——必须左右各写一份。

### I²C 总线必须加锁

触摸任务跑 100 Hz，主循环同时在读 RTC、电量计、codec —— Arduino 的 `Wire` **不是线程安全的**。
`I2C_Lock() / I2C_Unlock()` 把四类从设备全部串行化。

### 内存是硬约束，不是优化项

8 MB PSRAM 很宽裕，但**内部 RAM 只有 512 KB，减掉 Wi-Fi/BT 协议栈后能用的不到 150 KB**。
小智会话要同时占：TLS 两块 16 KB 连续堆 + ES7210 RX 的 DMA 环 + 帧缓冲之外的绘制缓冲。
一开始三张曲库表（3×40×448 B = 52.5 KB）在 `.bss` 里，一开语音就把内部 RAM 挤爆，
LCD 直接 `spi transmit (queue) color failed` 卡屏。现在它们改 `ps_malloc` 上 PSRAM，
**内部静态内存 131 KB → 77 KB**，会话中仍有 80 KB 余量。

---

## 踩过的坑（都写在 `firmware/README.md` 里）

这个项目真正的成本在排障，挑几个：

- **`i2s_channel_preload_data(2 字节)` 会破坏 IDF 5.1 的 GDMA 回收** —— 表现是播放 0.3 秒后
  永久静音，40~57 KB 之后每次 `i2s_channel_write` 都 TIMEOUT。删掉 preload 就好了。
- **Wi-Fi 每 15 秒重连一次会打断 4-way handshake** —— 设备永远卡在 `204 HANDSHAKE_TIMEOUT`，
  看起来像密码错。改成 30 秒 + 彻底重置 STA 才通。
- **任务栈放 PSRAM 会随机重启** —— 只要任务里碰 NVS / flash（`Preferences`、`nvs_get_*`、OTA 分区读），
  就会在 `spi_flash_disable_interrupts_caches` 里断言 `esp_task_stack_is_sane_cache_disabled`。
  解法是**会话开始前把配置在主循环里预缓存好**，任务里一个字节的 flash 都不读。
- **mbedtls 要两块 16 KB 的连续内部堆** —— 开机时天气/ADSB 的 TLS 还没退，小智握手就报
  `SSL - Memory allocation failed`。加 4 次带退避的重试。
- **1-bit 点阵字库中英混排必然重叠** —— ASCII 字形画布 16 px 但步进只有 10 px，中文满 16 px，
  数字后面直接撞进汉字格子。数字和中文必须分段画。
- **`roundRect()` 的四角弧角度错一个象限，弧线会斜穿进胶囊内部** —— 实机上像四个角被啃掉。
- **RTC 寄存器偏移不能照抄手册** —— 这颗 PCF85063 实测是 `0x04=秒 / 0x05=分 / 0x06=时 / 0x07=日 /
  0x08=星期 / 0x09=月 / 0x0A=年`，写手册地址会落进 RAM 区、不走时。
- **ESP32-S3 只有 BLE，没有经典蓝牙** —— 蓝牙耳机 / A2DP 做不到，别在这上面花时间。

更多见 [`firmware/README.md`](firmware/README.md)（版本演进 + 逐条排障记录）和
[`DESIGN.md`](DESIGN.md)（数据源选型与论证）。

---

## 目录

```
firmware/
  main.cpp            界面 / 页面状态机 / 手势 / 串口命令
  gfx.cpp .h          图元（圆、弧、圆角矩形、AA 文字、表盘窗、立体倒角）
  audio_player.h      三音源播放器 + 看护状态机 + I2S 直写 PCM
  mic_recorder.h      ES7210 采音（一次性录音 / 流式两用）
  recorder.h          TF 卡 WAV 录音机
  xiaozhi_client.h    小智 WebSocket 会话（Opus 双向 + 连续对话）
  xiaozhi_binding.h   设备绑定（OTA 接口 + eFuse HMAC）
  ai_cloud.h          百炼 ASR / Qwen / 待办提取 / 凭据
  secure_http.h       受限长度 HTTPS 响应读取 + 系统 CA 库
  Display_ST77916.*   QSPI 屏驱动
  Touch_CST816.*      触摸驱动
  es8311.* / es7210.* 播放 codec / 麦克风 ADC
  I2C_Driver.*        总线互斥
  provision.h         配网（AP + 网页 / 屏上键盘）
  runtime_config.h    NVS 配置 + 串口命令
  config.h            编译期默认值（Wi-Fi / token / 百炼 key 均留空）
  font_*.h            位图字库
  src/opus/           vendored libopus 1.3.1 定点版（编 + 解）
  tools/              字库生成器、抓帧、串口探针、离线预览、opus vendor 脚本
  patches/            第三方库补丁（顺序：roundclock → fullduplex）
docs/screenshots/     真机截图
round-clock-prototype.html   早期 HTML 原型（交互式设计稿）
```

---

## 串口命令

插上 USB-CDC 即可，115200，一行一条：

```
STATUS / MEM / SHOT        系统状态 / 堆分布 / 回传整帧
PAGE n                     直接跳页（调试用）
BAILIAN <key>              存百炼 API Key 到 NVS
QWEN <文本>                纯文本问答（不走语音）
XZCHAT / XZCLOSE / XZINFO  开 / 关 / 查小智会话
XZBIND                     触发设备绑定
MICTEST <秒>               采音自测，报样本数 / peak / rms
RECREC <秒> / RECPLAY      录音自测 / 回放第一段
RECLIST / RECDEL <n>       列录音（[M]=有纪要）/ 删录音
RECMREAD <n> / RECMDEL <n> 从卡读纪要并打开阅读页 / 只删纪要
AUD / SRC n / PLAY / STOP  音频状态 / 切音源 / 播 / 停
PODCACHE                   播客缓存状态（已存字节 / 总长 / 进度）
WIFI <ssid> <pass>         配网
SWIPE x1 y1 x2 y2          注入一次滑动手势（验收下拉、翻页用）
APPBOOT / DGSCREEN n       启动宠物页 / 直接切到上游屏幕 n（0=主页 14=街机 16=选蛋）
DGPAD <0-4> [long]         发一次虚拟键（0 暂停 1 退出 2 左 3 右 4 确认），long=长按
DGINFO                     宠物当前屏幕 / 能否跳转 / 缓存进度
```

`tools/serial_probe.py` 支持 `WAIT:n` 延时，一条连接发一串命令——
反复开关串口会触发 USB-CDC 复位，这是必踩的坑。

---

## 已知限制

- Wi-Fi 只能 **2.4 GHz**。
- 蓝牙耳机不可用（ESP32-S3 只有 BLE，无经典蓝牙 A2DP）。
- 无 OTA，只能 USB 烧录。
- 播客只取 RSS 前若干集的第一个 enclosure，不支持分集分页。
- 播客缓存在后台慢慢存（实测 ~60 KB/s，一集 100 MB 要半小时），存完才能拖进度；
  想"秒拖"得改播放库走 HTTP Range，那是另一个量级的活。
- 宠物（团子）的社交、房间装饰、天气页、AI 日记未实装（前者要服务端，其余要额外素材）。
- 界面文字仅中文 + ASCII（字库是按需生成的子集，FONT24 缺字不报错、直接画空白）。
- 小智的语音识别效果依赖网络与环境噪声，安静环境下更稳；嘈杂环境需要调 VAD 阈值。
- 云端功能（百炼 ASR / Qwen、小智）都需要自备 API Key 与网络，仓库里不含任何密钥。

---

## License

MIT，见 [LICENSE](LICENSE)。

第三方组件版权归各自作者：`ESP32-audioI2S`（MIT）、`libopus`（BSD 3-Clause，
见 `firmware/src/opus/README-LICENSE.txt`）、乐鑫 `esp_lcd_st77916` 参考实现等。
航班数据来自 adsb.lol，天气数据来自彩云 / Open-Meteo / MET Norway，
电台与播客流版权归各电台与制作方。
