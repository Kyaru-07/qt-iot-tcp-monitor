# qt-iot-tcp-monitor

Qt 6 课程设计 · 选题 16 号：**TCP 多设备通信监控平台**

一个基于 TCP 的本地多设备通信监控平台：多个模拟设备通过 TCP 接入并上报遥测与心跳，平台解析报文、维护设备在线状态、记录通信日志与告警，并向指定设备下发命令、等待应答。设备侧由仓库内的**独立模拟器程序**扮演，走真实 TCP 连接。

> 当前状态：**通信链路与界面数据流已打通**（2027-01-02）。协议编解码与校验、按行切帧、多设备 TCP 接入、设备状态管理、独立模拟器已完成；总览页（统计卡 + 设备表 + 最近告警）与通信日志页（实时追加、双栏详情、暂停/清空/过滤）已接入真实数据；顶栏可开始/停止监听并选择端口。1/1 检查点（连发 100 条不丢 + 半包拼接）与 1/2 界面联调已实测通过。命令闭环、心跳超时、持久化待实现，详见下方功能状态表。

## 课程信息

| 项目 | 内容 |
|---|---|
| 课程 | 2026 秋季学期《Qt 应用程序开发》 |
| 选题 | 16 号 TCP/UDP 多设备通信监控平台 |
| 目标交付 | 报告 + 源代码包 + Release 可执行程序 + 演示视频（DDL 2027-01-08） |
| 开发环境 | Qt 6.6.0 (MinGW 64-bit) · C++17 · CMake · Qt Creator 20.0.1 |

## 核心功能

状态图例：✅ 已完成 ｜ ⬜ 待实现

| 编号 | 功能 | 说明 | 状态 |
|---|---|---|---|
| F1 | 多设备接入 | `QTcpServer` 同时管理多个设备连接 | ✅ |
| F2 | 报文解析与校验 | 一行一条 JSON，缺字段/非法 JSON 有明确错误 | ✅ |
| F3 | 设备识别与状态管理 | 设备标识、在线/离线、最近通信时间 | ✅（内存态，总览设备表已展示） |
| F4 | 心跳与超时检测 | 心跳上报 + 超时判定离线 | ⬜ |
| F5 | 命令下发与应答 | 命令序号 seq、ack 匹配、重复应答去重、超时告警 | ⬜ |
| F6 | 通信日志 | 原始报文 / 解析结果双栏、暂停、清空、过滤 | ✅（接收方向；命令 ↓ 记录待 1/3 接入） |
| F7 | 数据持久化 | SQLite 存设备、消息、告警 | ⬜ |
| F8 | 历史与告警查询 | 条件查询、告警确认、CSV 导出 | ⬜ |
| F9 | 独立模拟器 | 可配设备 ID、上报周期、离线模式、命令应答 | ✅ |

## 运行环境与构建

环境要求：Qt 6.6.0 及以上（模块 Widgets / Network / Sql / Concurrent），CMake 3.21+，MinGW 64-bit 或 MSVC，C++17。

命令行构建（工程骨架就绪后可用）：

```powershell
cmake -S . -B build -G "MinGW Makefiles" -DCMAKE_PREFIX_PATH="C:/Qt/6.6.0/mingw_64"
cmake --build build -j
```

用 Qt Creator 打开仓库根目录的 `CMakeLists.txt` 即可直接构建运行（默认同时构建两个目标：界面程序 `IotTcpMonitor` 和控制台模拟器 `iot-simulator`）。

默认监听端口：`9000`（可在界面或配置中修改）。

模拟器（在 build 目录下运行，平台先启动监听）：

```powershell
.\iot-simulator.exe --host 127.0.0.1 --port 9000 --id dev --count 3 --interval 2000
```

常用参数：`--count` 设备数量（1–50）、`--interval` 上报周期毫秒（100–60000）、`--offline` 注册后断开（演示离线告警）、`--silent` 不再发报文（演示心跳超时）、`--no-ack` 命令不应答（演示 5 秒命令超时）、`--split` 每帧拆两段发送（演示半包拼接）、`--help` 查看全部选项。

## 目录结构

```
qt-iot-tcp-monitor/
├─ CMakeLists.txt          # 顶层构建（监控平台 + 模拟器两个目标）
├─ README.md
├─ .gitignore
├─ src/
│  ├─ main.cpp             # 程序入口
│  ├─ core/
│  │  └─ protocol.h/.cpp   # 协议编解码与校验
│  ├─ net/
│  │  ├─ tcpserver.h/.cpp  # TCP 监听、连接与接入
│  │  └─ lineframer.h/.cpp # 按行切帧（粘包/半包/超长帧）
│  ├─ device/
│  │  └─ devicemanager.h/.cpp   # 设备注册、在线状态、遥测/最近通信时间
│  ├─ model/
│  │  ├─ devicetablemodel.h/.cpp  # 总览设备表模型（QAbstractTableModel）
│  │  └─ messagelogmodel.h/.cpp   # 通信日志模型（上限 5000 条 + 过滤）
│  └─ ui/
│     ├─ mainwindow.h/.cpp/.ui   # 主窗口（顶栏/导航/页面装配）
│     ├─ overviewpage.h/.cpp/.ui # 总览页：统计卡 + 设备表 + 最近告警
│     ├─ logpage.h/.cpp/.ui      # 通信日志页：表格 + 双栏详情 + 暂停/清空/过滤
│     └─ iconfont.h/.cpp         # Codicons 图标字体封装（IconFont）
│  └─ assets/codicons/           # Codicons 图标字体 + 许可说明（见其中 README.md）
├─ simulator/
│  ├─ simulator_main.cpp   # 模拟器入口（解析命令行参数）
│  ├─ simulatordevice.h/.cpp     # 单台模拟设备（注册/遥测/心跳/应答/故障注入）
├─ docs/                   # 协议说明、设计笔记（ui-design.md 等）
├─ tests/                  # 测试脚本与报文样本（send_100.py 为 1/1 检查点）
└─ data/                   # 运行时数据库（不入库，待建）
```

规划中但尚未创建：`src/db/`（SQLite）、`src/ui/` 下的设备控制页与历史告警页（当前为占位页）、命令与告警模块。

## 图标库（Codicons）

界面图标使用 VS Code 的 **Codicons** 图标字体（`@vscode/codicons` 0.0.46-24，CC-BY-4.0；许可与出处见
`src/assets/codicons/README.md`）。每个图标另有一份 SVG 图片放在 `src/assets/codicons/icons/`，由
`src/codicons.qrc` 以 `:/icons/<图标名>.svg` 的形式编进 `IotTcpMonitor`（顶层 CMake 打开了 `CMAKE_AUTORCC`，
`codicons.qrc` 列在 `src/CMakeLists.txt` 的目标源里；图标渲染需要 Qt Svg 模块，已链接 `Qt6::Svg`）。
字体本身在 `:/codicons/codicon.ttf`，不需要拷贝 DLL/字体文件。

图标库已按本项目需要精简为 **62 个 SVG**（原来 746 个，其余已删除；清单见 `src/assets/codicons/README.md`）。

**在 Qt Designer 里用**：编辑列表项 / 按钮等控件的 `icon` 属性 → 点属性右侧的下拉箭头 → 选「选择资源…」
（Choose Resource…）→ 在资源树 `/icons` 下选 `dashboard.svg` 之类的图标。不要选「从主题设置图标」，
那是系统主题图标（QIcon::fromTheme），不是 Codicons。

> 注意：Qt Creator 20.0.1 内置 Designer 组件（Qt6DesignerComponents 6.11.1）在「编辑列表窗口部件」对话框里
> 选图标时会访问违例闪退。侧栏条目已改由 `mainwindow.cpp` 的 `setupNavigation()` 在代码里重建并设图标，
> 不要在 Designer 里给列表条目设 icon；其他控件的图标也建议在 `ui->setupUi(this)` 之后用
> `setIcon(QIcon(":/icons/xxx.svg"))` 设置。

**在代码里用**：

```cpp
item->setIcon(QIcon(QStringLiteral(":/icons/dashboard.svg")));   // 直接用 qrc 里的 SVG
// 需要按颜色/字号动态出图时用 IconFont（字体渲染）：
item->setIcon(IconFont::icon(QStringLiteral("dashboard"), QColor(0x4a, 0x55, 0x68), 18));
label->setFont(IconFont::font(20));
label->setText(IconFont::glyph(QStringLiteral("warning")));
```

图标名即 `codicon-xxx` 的 `xxx`，保留图标的对照表在 `src/assets/codicons/codicon.csv`（字体仍为完整版，
`IconFont::hasGlyph(name)` 可校验字形；但 `:/icons/*.svg` 只有精简后的 62 个）。
侧栏 4 个入口已使用 `dashboard` / `device-desktop` / `output` / `history`（`:/icons/…svg`）。

## 通信协议 v1（草案）

**传输约定**：TCP，UTF-8 编码，**一行一条 JSON 报文，以 `\n` 结尾**。接收方按行切帧，必须处理粘包与半包。单帧长度上限 64 KB（超限丢弃并记录错误）。

**字段定义**：

| 字段 | 类型 | 必填 | 说明 |
|---|---|---|---|
| `device_id` | string | 是 | 设备唯一标识，如 `dev-001` |
| `msg_type` | string | 是 | 报文类型，见下表 |
| `seq` | int | 是 | 报文序号，命令应答必须回填相同 `seq` |
| `timestamp` | int | 是 | 发送时间，Unix 毫秒 |
| `payload` | object | 是 | 与 `msg_type` 相关的数据，可为 `{}` |

**消息类型**：

| `msg_type` | 方向 | payload 示例 | 说明 |
|---|---|---|---|
| `register` | 设备 → 平台 | `{"name":"温湿度节点","firmware":"1.0","interval_ms":1000}` | 设备上线注册 |
| `telemetry` | 设备 → 平台 | `{"temperature":25.3,"humidity":48,"voltage":3.7}` | 周期遥测数据 |
| `heartbeat` | 设备 → 平台 | `{}` | 心跳，建议 2 s 一次 |
| `command` | 平台 → 设备 | `{"command":"read_data","params":{}}` | 远程命令 |
| `ack` | 设备 → 平台 | `{"result":"ok","data":{...}}` 或 `{"result":"error","error":"..."}` | 命令应答，`seq` 与命令一致 |
| `error` | 双向 | `{"code":1001,"message":"invalid json"}` | 协议或解析错误通知 |

**示例报文**（每行一条）：

```json
{"device_id":"dev-001","msg_type":"telemetry","seq":1,"timestamp":1767225600000,"payload":{"temperature":25.3,"humidity":48}}
{"device_id":"dev-001","msg_type":"heartbeat","seq":2,"timestamp":1767225602000,"payload":{}}
```

**平台侧规则**：

1. 非法 JSON、缺字段、类型错误、超长帧 → 记日志（含原因，不抛异常不崩溃）；能回 `error` 时回一条。
2. `command` 的 `seq` 由平台自增；设备在 `ack` 中回填同一 `seq`。
3. 命令超时默认 **5 s**（可配置）：超时未收到 `ack` 则产生一条告警。
4. 重复 `ack`（同一 `seq` 多次应答）忽略，不重复计数。
5. 心跳超时默认 **10 s**：超过未收到任何报文 → 设备置为离线并产生告警。
6. 模拟器必须能通过 `--offline` 演示断线，用于验证离线告警与自动恢复。

## 界面结构（规划）

| 页面 | 内容 |
|---|---|
| 总览 | 统计卡片（在线设备数 / 离线设备数 / 今日消息 / 未确认告警）、设备表、最近告警（已实现） |
| 设备详情与控制 | 选中设备详情 + 命令面板 + 应答回显 + 最近遥测（1/3 实现） |
| 通信日志 | 原始报文/解析结果双栏、暂停、清空、按设备/类型/关键词过滤（已实现，接收方向） |
| 历史与告警 | 按时间/设备查询历史、告警确认、CSV 导出（1/5 实现） |

> 若时间紧张，合并为三页（总览+控制、日志、历史+告警）。

## 开发计划（2026-12-30 → 2027-01-08）

| 日期 | 里程碑 |
|---|---|
| 12/30 | 仓库初始化、工程骨架、协议字段表 |
| 12/31 | 协议编解码 + 独立模拟器 |
| 01/01 | TCP 服务端接入、切帧、解析、设备管理 |
| 01/02 | 通信日志页 + 设备表模型 |
| 01/03 | 命令闭环（seq / ack / 超时告警） |
| 01/04 | 界面收口 + 异常处理演示 |
| 01/05 | SQLite 持久化 + CSV 导出 |
| 01/06 | 测试用例执行与截图归档 + 报告主体 |
| 01/07 | Release 打包、演示视频、报告定稿（全部交付物就绪） |
| 01/08 | 提交与应急缓冲 |

## 提交规范

- 提交信息格式：`<type>: <简要说明>`，type 取 `feat` / `fix` / `docs` / `chore`，说明写清“做了什么 + 为什么”。
- 每天至少一次提交，冲刺期累计 ≥15 次。
- 不提交 `build/`、`*.db`、可执行文件、IDE 个人配置；`data/` 仅在本地生成。
- 主分支为 `main`。

## 说明

- 设备侧由 `simulator/` 独立程序扮演，通过真实 TCP 与平台通信，不在界面里用随机数伪造数据。
- 开发中 AI 工具的使用（Prompt、代码审查与问题分析）记录在课程设计报告的“AI 使用记录”一节。
