<p align="center">
  <img src="assets/icon-rounded.png" alt="DanmaX Logo" width="128" height="128" />
</p>

<h1 align="center">DanmaX</h1>

<p align="center">
  <strong>Windows 桌面本地视频弹幕覆盖工具</strong><br>
  基于 C++20 与 Qt 6.11 Quick 构建，在本地播放器或桌面之上叠加透明、鼠标点击穿透的实时弹幕
</p>

<p align="center">
  <a href="https://github.com/2CHariko/DanmaX/releases"><img src="https://img.shields.io/badge/Release-v0.2.4-blue.svg?style=flat-square" alt="Release: v0.2.4" /></a>
  <img src="https://img.shields.io/badge/Language-C%2B%2B20-blue.svg?style=flat-square" alt="C++20" />
  <img src="https://img.shields.io/badge/GUI-Qt%206.11%20Quick-41CD52.svg?style=flat-square" alt="Qt 6.11" />
  <img src="https://img.shields.io/badge/Platform-Windows%20x64-0078D6.svg?style=flat-square" alt="Windows x64" />
  <img src="https://img.shields.io/badge/Style-Qt_FluentWinUI3-005FB8.svg?style=flat-square" alt="Qt FluentWinUI3" />
  <img src="https://img.shields.io/badge/Package-Static%20Single--EXE-orange.svg?style=flat-square" alt="Static EXE" />
  <a href="LICENSE"><img src="https://img.shields.io/badge/License-GPL--3.0-blue.svg?style=flat-square" alt="License: GPL-3.0" /></a>
</p>

---

## 简介与核心特点

在本地播放器中观看收藏的动画、剧集或电影时，传统播放器通常没有原生弹幕支持。**DanmaX** 为 Windows 10 / 11 x64 提供独立的桌面弹幕覆盖层与配套控制面板，帮助你免重压制、免给播放器装插件即可体验本地与在线弹幕：

- **视频同步任务**：通过应用启动 **PotPlayer x64**（`/new` 独立实例）或 **VLC 3.x x64**，同步播放、暂停与进度位置；结束任务或退出应用时仅请求关闭本次由 DanmaX 启动的受控实例，不影响你原有的其他播放器窗口。
- **独立弹幕任务**：打开本地 Bilibili XML 后，可切换到在线分集或缓存。独立时钟支持暂停和进度拖动，时间轴偏移仅用于视频同步任务。
- **鼠标点击穿透**：弹幕覆盖层使用 Windows 扩展窗口样式（`WS_EX_TRANSPARENT` 与 `WS_EX_NOACTIVATE`），常规点击、双击与滚轮操作会透传给底层播放器。
- **Windows 11 原生界面**：控制面板基于 Qt 官方 `FluentWinUI3` 与 `QWindowKit` 实现，支持系统深浅色切换、Mica 背景、Windows 11 贴靠布局（Snap Layouts）与官方 Fluent SVG 图标。
- **绿色便携单文件**：默认静态便携版将运行时编入单个可执行文件，配置、日志与缓存均写在同级目录，不依赖额外安装的运行库。

> [!NOTE]
> 默认便携发布版（`v0.2.4`）聚焦 **PotPlayer / VLC 外挂联动**与**独立弹幕播放**。仓库同时提供面向开发验证的 **内置 libVLC 观看页（开发版预览）**，详见 [内置播放页接入](docs/playback/libvlc-integration.md) 与 [播放底栏与内置观看布局](docs/playback/playback-presentation.md)。

---

## 实机界面一览

### 1. 首页追番周历、热门高分与全局搜索

打开 DanmaX 即可查看追番周历、热门高分与最近缓存封面，顶部搜索框（支持 `Ctrl+F`）可直接检索番剧并为当前任务匹配弹幕。

![DanmaX 深色模式首页界面](docs/assets/screenshots/home-dark.jpg)

![DanmaX 浅色模式首页界面](docs/assets/screenshots/home-light.jpg)

### 2. 透明弹幕覆盖层与顶部快捷悬浮工具栏

弹幕覆盖层悬浮在屏幕之上并支持点击穿透；将鼠标移至目标屏幕顶部中央感应带时展开快捷悬浮工具栏，可进行暂停、跳转、调节不透明度、字号与时间轴同步偏移（正值提前、负值延后）。

![透明弹幕覆盖层与顶部快捷悬浮工具栏](docs/assets/screenshots/danmaku-overlay-toolbar.jpg)

### 3. 自动识别与手动匹配弹窗

拖入本地视频后，DanmaX 结合规则与 Anitomy 解析文件名并依次尝试读取本地缓存、已确认关联或在线接口；遇到无法自动识别的文件时，会请求暂停视频并打开“手动匹配弹幕”窗口，支持复制标题搜索或通过 Windows 原生文件选择器加载本地 XML。

![手动匹配弹幕弹窗](docs/assets/screenshots/matching-dialog.jpg)

### 4. 设置与播放器预设管理

设置页采用 Fluent 独立小卡片结构，修改即时生效并写入同级 `settings.ini`；通过 **管理播放器** 弹窗可从注册表自动发现或手动指定本机 PotPlayer / VLC 路径。

![设置页面与外部播放器管理](docs/assets/screenshots/settings-and-players.jpg)

### 5. 内置观看布局（开发版预览）

使用 `windows-libvlc-*` 开发预设构建时，可切换内置观看布局：播放页隐藏侧栏与分割线，应用局部深色控制底栏，并支持 `F11` 全屏与播放中空闲 3 秒隐藏控制条。

![内置观看布局（开发版预览）](docs/assets/screenshots/embedded-watching-preview.jpg)

---

## 快速上手（3 步开始使用）

### 第 1 步：下载运行包

前往 [GitHub Releases](https://github.com/2CHariko/DanmaX/releases) 获取发布包：

| 发布版本 | 适用场景 | 说明 |
|---|---|---|
| `DanmaX-v0.2.4-windows-x64-portable.exe` | **常规使用（推荐）** | 静态单文件便携版，双击即可启动，不依赖外部运行库 |
| `DanmaX-v0.2.4-windows-x64.zip` | 需要静态便携程序和随附说明、许可文件的场景 | 解压后运行目录中的 `DanmaX.exe` |

> [!TIP]
> 建议将 `DanmaX.exe` 放置在具备写入权限的独立目录（如 `D:\Tools\DanmaX\`）。程序会把配置、日志与缓存保存在同级目录，迁移设备时直接复制该文件夹即可保留设置与离线弹幕。

### 第 2 步：选择播放模式

- **模式 A（视频同步任务）**：先在 **设置 → 播放器 → 播放器配置 → 管理播放器** 中选择并校验 **PotPlayer x64**（`PotPlayerMini64.exe`）或 **VLC 3.x x64**（`vlc.exe`，须包含完整网页控制组件 Lua HTTP），随后将单个本地视频拖入 DanmaX 窗口或点击 **打开视频** 即可。
- **模式 B（独立弹幕任务）**：点击底部操作栏右侧 **更多 → 独立播放弹幕 XML**。任务启动后，可通过首页或弹幕菜单切换到在线分集或缓存，无需外部播放器。

### 第 3 步：认识便携目录结构

首次运行后，程序同级目录结构如下：

```text
DanmaX/
├── DanmaX.exe           # 主程序
├── settings.ini         # UTF-8 配置文件（含完整中文注释）
├── player-presets.json  # 默认外部播放器预设与校验后路径
├── recent-videos.json   # 媒体库最近播放、续播进度与弹幕来源引用
├── media/               # 视频与弹幕匹配关联记录
├── app.log              # 运行日志（单文件上限 2 MiB 自动轮转）
└── cache/
    ├── danmaku/         # 已下载的在线弹幕缓存（支持离线复用）
    ├── metadata/        # 番剧元信息与封面缓存
    └── tmp/             # 进程临时目录（退出后可安全清理）
```

更多使用细节与常见问题排查，请参阅 [DanmaX 用户指南](docs/user/user-guide.md) 与 [配置文件参考](docs/user/configuration.md)。

---

## 核心功能与可调参数

| 功能模块 | 功能机制说明 |
|---|---|
| **视频同步与续播** | 按本应用启动并核实身份的受控播放器实例同步；满足 `5s ≤ 进度 < 总时长 - 10s` 时支持自动续播，更换或卸载弹幕不会关闭当前视频 |
| **本地与在线弹幕源** | 流式读取 Bilibili XML（清洗非法 C0 控制字符、缺省颜色回退白色）；支持兼容弹弹play 协议的在线搜索、多服务端顺序回退与本地缓存 |
| **防重叠物理轨道** | 根据文字实际测算宽高、速度与行距分配安全轨道，默认关闭重叠以保证阅读辨识度；需要高密度展示时可在设置中开启“允许重叠” |
| **纹理显存预算** | 默认在 `64 MiB ~ 512 MiB` 区间按活跃文字需求动态扩缩文字图片缓存（可手动设为 `32 ~ 1024 MiB`），超出上限的弹幕回退为矢量文本节点渲染 |
| **快捷悬浮工具栏** | 悬停目标屏幕顶部中央感应带唤出，离开 1 秒自动收起（支持图钉固定）；内置进度预览、时间轴偏移（±120 秒）、字号与不透明度调整及清屏 |

---

## 技术原理与分层架构

DanmaX 采用“领域核心、应用编排、平台适配、场景图渲染”分层结构，各模块边界清晰：

```text
+-------------------------------------------------------------------+
|            QML UI (Qt 官方 FluentWinUI3 + QWindowKit)             |
|       首页 / 播放 / 媒体库 / 日志 / 关于 / 设置 / 快捷工具栏         |
+---------------------------------+---------------------------------+
                                  │ 属性绑定 / 命令派发
+---------------------------------v---------------------------------+
|         Application Layer (NowPlayingModel / SeekController)       |
|  - 双任务互斥编排 (MediaSession / DanmakuSession)                  |
|  - 混合标题匹配与自动暂停恢复 · UTF-8 INI 原子持久化 (QSaveFile)    |
+------------------------+------------------------+-----------------+
                         │ 受控实例状态/定位       │ 单调帧时间与状态
+------------------------v--------+   +-----------v-----------------+
|   Windows Platform Adapter      |   |  纯 C++20 核心 (src/core)    |
|  - PotPlayer (/new) 原生消息    |   |  - 零 Qt/Win32/WinRT 依赖    |
|  - VLC 3.x HTTP 校验与关闭      |   |  - danmaku::Engine 时间轴/轨道 |
|  - WS_EX_TRANSPARENT 穿透与置顶 |   |  - PlaybackClock / MediaClock |
+---------------------------------+   +-----------+-----------------+
                                                  │ 活跃弹幕快照
+-------------------------------------------------v-----------------+
|              Renderer (Qt Quick D3D11 Scene Graph)                |
|  - 整条文字按 DPR 栅格化图集 (QSGSimpleTextureNode)             |
|  - 自适应纹理预算 (64–512 MiB) · 超限回退矢量 (QSGTextNode)       |
+-------------------------------------------------------------------+
```

- **纯净 C++20 领域核心**：`src/core/` 仅依赖 C++20 标准库，不引入 Qt、QML、Win32 或 WinRT，时间轴与轨道调度可独立进行单元测试。
- **单一单调时钟帧驱动**：所有在屏弹幕共用同一帧驱动与实际单调时间差，不为单条弹幕创建独立 `Timer` 或线程；暂停冻结位置与寿命，跳转与媒体切换同时重置游标、活动对象与轨道状态。
- **实事求是的验证边界**：所有测试与实机状态严格区分 **已验证**、**已实现未验证** 与 **计划中**，具体验收数据与已知限制见 [当前交付状态](docs/status/current-status.md)。

---

## 文档中心与参与贡献

全部工程与使用文档统一索引于 **[DanmaX 文档中心 (docs/README.md)](docs/README.md)**：

- **用户与配置**：[用户指南](docs/user/user-guide.md) · [配置文件参考](docs/user/configuration.md) · [默认配置模板](docs/user/settings.example.ini)
- **播放器与观看**：[外部播放器预设](docs/playback/external-players.md) · [内置播放预览](docs/playback/libvlc-integration.md) · [观看布局规范](docs/playback/playback-presentation.md)
- **架构与设计**：[C++ / Qt 核心架构](docs/architecture/cpp-qt-architecture.md) · [FluentWinUI3 界面规范](docs/ui/ui-design-system.md) · [看板娘设定集](docs/ui/mascot-design.md) · [当前交付状态](docs/status/current-status.md)
- **构建与贡献**：[PowerShell 脚本手册](docs/engineering/scripts-manual.md) · [Windows 便携分发](docs/release/packaging.md) · [参与贡献指南](CONTRIBUTING.md)

---

## 开源致谢与许可声明

| 项目 / 协议 | 许可证 | 作用说明 |
|---|---|---|
| **[Qt 6](https://www.qt.io/)** | LGPL-3.0-only / GPL-3.0 | GUI 框架、Qt Quick D3D11 场景图、流式 XML 解析与网络通讯 |
| **[QWindowKit](https://github.com/stdware/qwindowkit)** | Apache-2.0 | Windows 11 无边框标题栏、Snap Layouts 贴靠与 Mica 集成 |
| **[Anitomy](https://github.com/erengy/anitomy)** | MPL-2.0 | 视频文件名动画标题与集数解析 |
| **[Fluent System Icons](https://github.com/microsoft/fluentui-system-icons)** | MIT | 界面标准矢量 SVG 图标 |
| **[uosc_danmaku](https://github.com/Tony15246/uosc_danmaku)**（Tony15246） | GPL-3.0-or-later | 提供默认公共在线弹幕服务（`https://danmaku-api.152468.xyz`，兼容弹弹play 协议） |
| **[弹弹play 开放协议](https://www.dandanplay.com/)** & **Bilibili XML** | 开放规范 | 在线番剧搜索/弹幕下载接口兼容与本地弹幕格式支持 |

- 本项目主程序及源代码依据 **[GNU General Public License v3.0 (GPL-3.0)](LICENSE)** 开源。
- 使用前请阅读 **[免责声明与使用条款 (DISCLAIMER.md)](DISCLAIMER.md)**。
- 静态单 EXE 发行版配套提供源码快照、SBOM、链接符号表与脱机重链接指引，详见 **[第三方组件与合规说明](docs/release/third-party.md)**。
