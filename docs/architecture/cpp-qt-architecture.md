# C++ / Qt 核心架构与项目内开发边界

本文档阐述 DanmaX 0.2+ 版本的 C++20 与 Qt 6 Quick 分层架构、数据流、线程与渲染规则，以及项目内工具链与构建目录的隔离边界。

> [!NOTE]
> 本文档反映当前 **0.2 实现基线**。各子系统的最新实机验收状态与已知限制以 [当前交付状态](../status/current-status.md) 为准。

## 1. 核心架构决策

| 维度 | 选型 | 理由与约束 |
|---|---|---|
| 语言标准 | C++20 | 利用标准库模型、RAII 与明确所有权，兼容当前 MSVC 工具链 |
| UI 与控件风格 | Qt 6 Quick / QML / 官方 FluentWinUI3 | 控制面板使用官方 FluentWinUI3 与 Fusion 回退；弹幕内容独立渲染，不套用面板卡片样式 |
| 窗口与标题栏 | 静态编译 QWindowKit 1.5.0 | 实现 Windows 11 沉浸式标题栏、贴靠布局（Snap Layouts）与 Mica 背景；锁定于 `toolchain/qwindowkit.lock.json` |
| 渲染管线 | Qt Quick 公开场景图（D3D11） | 复用文本布局与 GPU 后端；不默认引入私有 API 或自定义 RHI/Direct3D 后端，关闭 OpenGL/Vulkan |
| 平台目标 | Windows x64 优先 | 深入验证受控实例、窗口穿透、焦点与多显示器 DPI；领域核心保持纯标准库可移植性 |
| 构建与测试 | CMake + Ninja + MSVC / CTest + Qt Test | 单一构建体系，不引入 vcpkg、Conan、Boost、spdlog、独立 XML/JSON 库或第三方测试框架 |
| 依赖管理 | 版本清单 + 显式 PowerShell 准备脚本 | 配置与构建阶段严禁自动联网；新依赖须说明现有能力无法满足的原因与部署影响 |
| 分发形态 | 静态 Qt 单 EXE（默认）+ 动态部署目录 | 静态构建使用 `/MT`，并附带完整开源合规材料 |

## 2. 目录与构建目标规划

```text
项目根目录/
├── AGENTS.md                       # 代理开发红线与总索引指针
├── CMakeLists.txt                  # 根构建入口
├── CMakePresets.json               # 共享预设（禁止提交本机绝对路径）
├── cmake/                          # Qt、编译器校验与部署辅助模块
├── scripts/                        # PowerShell 7 自动化构建、诊断、打包与验证脚本
├── toolchain/                      # dependencies/qt-static/qwindowkit/anitomy/libvlc 锁清单
├── src/
│   ├── core/                       # 纯 C++20 领域核心（不依赖 Qt/QML/Win32/WinRT）
│   ├── application/                # 会话编排、设置管理与状态输出
│   ├── infrastructure/             # XML 解析、INI 配置、日志、Anitomy 适配器与在线缓存
│   ├── platform/windows/           # 受控播放器适配、层级协调、窗口穿透与原生对话框
│   ├── renderer/                   # QQuickItem、场景图节点与纹理显存预算管理
│   └── app/                        # main 入口、QML 注册与对象装配
├── qml/                            # 控制面板页面、公共 Fluent 组件与主题语义层
├── resources/fluent/               # 微软官方 Fluent System Icons SVG 原稿与深色改色稿
├── tests/                          # CTest、Qt Test 与脚本回归测试
├── .tools/                         # 未入库：项目内 Qt、CMake、Ninja
├── .deps/                          # 未入库：QWindowKit、Anitomy、libVLC 等离线依赖
├── .cache/                         # 未入库：downloads、tmp、qml 缓存
├── .local/                         # 未入库：toolchain.local.json 等本机配置与日志
└── out/                            # 未入库：build、run、packages、validation
```

根项目使用下列构建目标。平台后端和窗口适配各自编译，现有应用及多数测试继续链接 `danmaku_runtime`。

| 目标 | 职责 |
|---|---|
| `danmaku_core` | 纯 C++20 引擎、弹幕数据集和时钟 |
| `danmaku_renderer` | Qt Quick 场景图、文字布局和纹理缓存 |
| `danmaku_infrastructure` | 文件、在线服务、元数据、配置和日志 |
| `danmaku_playback_windows` | 播放器预设、进程身份、媒体采样和协议后端 |
| `danmaku_windowing_windows` | 窗口、输入、原生选择器、视频视口和观看布局 |
| `danmaku_application` | 会话、播放模型、定位事务、匹配和弹幕来源 |
| `danmaku_runtime` | 主控制器、资源及上述模块的装配 |
| `danmaku_app` | 主程序和 QML 模块 |

## 3. 分层模块与数据流

```text
QML UI  <──(属性绑定 / 命令)──>  Application Service (NowPlayingModel / Sessions)
                                        │                      ▲
                                  XML / Config             媒体快照 / 帧时间
                                        ▼                      │
                                 Infrastructure         Windows Platform Adapter
                                        │                      │
                                        └───> danmaku_core ────┘
                                                   │
                                           活跃弹幕快照移交
                                                   ▼
                                        Renderer (Qt Quick Scene Graph)
```

### 3.1 领域核心（`src/core`）

- **纯标准库边界**：仅依赖 C++20 标准库，禁止包含 Qt、QML、Win32 或 WinRT 头文件。
- **核心组件**（均位于 `src/core/`，与 `src/renderer/DanmakuItem` Qt Quick 渲染项严格分离）：
  - `danmaku::Item` / `danmaku::Options` / `danmaku::Active`（`DanmakuEngine.h`）：弹幕媒体时间（`double` 秒）、模式、RGB 颜色、字号与文本，以及在屏活动对象的位置、速度、轨道索引、剩余寿命与丢弃/回收统计。
  - `danmaku::Engine`（`DanmakuEngine.h/.cpp`）：统一封装排序索引、投放游标、物理防重叠轨道调度（根据渲染层回传的真实文本宽高、速度与行距分配，不依赖固定 `0.8` 系数提前释放；滚动弹幕允许末行向上取整并局部裁剪，固定弹幕保持完整锚定）、跳转/换片重置以及 `reconfigure()` 热更新重排。
  - `MediaTimeline` 管理视频采样的时间顺序、有效期和断连冻结。调用方提供单调时间，断连后保留最后一次采样时间，切换会话时重置。
  - `PlaybackClock` / `MediaClock` / `MediaSession`（`PlaybackClock.h/.cpp`、`MediaClock.h`、`MediaSession.h`）：单调时钟步进、媒体位置外推与播放状态切换语义，保证暂停冻结与跳转重置。

`Dataset::prepare` 过滤和排序条目。会话与引擎共享不可变原文。转换后的数据集沿用原始索引，切换时重新测量活跃弹幕。视频时间加偏移仍为负时，界面显示零，投放游标保留零秒弹幕。独立任务忽略视频偏移。

### 3.2 应用层、运行时装配与基础设施

- `AnimeMetadataService` 管理业务查询、订阅范围和界面状态。`MetadataRequestScheduler` 按资源合并请求，协调缓存有效期、刷新、超时和失败冷却。取消某个范围的订阅时，其他订阅仍可接收结果。网络响应和缓存命中都交给 `AnimeMetadataParser` 解析。该解析器不访问网络、磁盘或界面。
- 番剧详情的剧集列表优先读取有效缓存。联网时先请求 Bangumi Next 的 `/p1/subjects/{id}/episodes`，每批最多 1000 条，原始记录上限为 5000 条。调度器在工作线程校验条目 ID、剧集 ID 和分页总数，只保留 `type=0` 的正片。全部批次成功后，按每页 100 集写入兼容原有格式的缓存。
- Next 请求失败或数据无效时，调度器丢弃未完成的批次，向 Bangumi v0 的 `/v0/episodes` 请求当前页一次。两者均失败时保留已有缓存并进入失败冷却。主动取消不触发回退。合法的空列表可缓存。
- `DanmakuLibrary` 校验搜索、剧集和弹幕结果。业务校验失败时可请求切换服务器。`DanmakuRequestScheduler` 按配置顺序访问服务器，负责超时、取消、进度和 64 MiB 响应限制。替换操作后，旧请求失去提交结果的资格。
- `src/presentation` 负责运行时装配。`PlaybackRuntime` 管理播放器后端、媒体会话、视频视口、定位控制器与播放中心的生命周期。`OverlayFrameDriver` 绑定帧驱动并过滤旧窗口回调。`RuntimeDiagnostics` 采集指标并写入诊断报告。上述组件均不依赖 `AppController`。
- `src/platform/windows/OverlayCoordinator` 协调覆盖层与工具栏的可见性、窗口层级和几何位置。`AppController` 保留 QML 入口，连接任务、设置和运行时组件。
- `MetadataEnvelope` 统一版本 1 缓存的字段、文件名和有效性校验。磁盘操作、容量控制与清理仍由 `MetadataCache` 串行执行。
- **播放中心与互斥任务**：`NowPlayingModel` 按 `MediaSession` 与 `DanmakuSession` 的当前所有者投影状态与控制能力；`PlaybackCoordinator` 负责双任务互斥交接，`AppController` 持有唯一弹幕引擎、帧驱动与覆盖层。详见 [双任务工作流](dual-workflows.md) 与 [播放中心](now-playing.md)。
- 两个会话通过 `StandalonePlayback` 和 `MediaPlaybackHost` 使用播放能力。播放模型通过构造参数获得会话、任务协调器、媒体监视器、定位控制器和打开服务。模型通过信号请求交接或结束任务。
- `RuntimeSettings` 比较设置快照，更新两类任务的服务器、首页筛选和日志设置。偏移与繁简转换通过信号触发。连续渲染设置变更合并到下一次事件循环，启动或绘制前可立即应用。更换渲染器时取消旧更新并重新计算布局。
- `MediaSampling` 分别维护 `MediaConnection` 与 `MediaTimeline` 的采样时间。前者在未加载弹幕时仍检查连接，后者允许换源后重放当前采样。播放中心先接收原始位置，弹幕时钟再根据采样时间和倍速推算展示位置。同步通知可能触发换片，返回后须复核会话与代次。
- 连接过期检查与帧时钟超时分别处理。断连后延迟 1.5 秒清理活跃弹幕，保留数据源。重连或重置时间轴时取消待执行的清理。
- 每个 XML 入口各自持有 `SourcePreparationService`。每个队列最多运行一个任务。换源时请求协作取消，清除待执行工作并撤销旧结果的提交资格。仅在销毁时等待工作结束。繁简转换通过独立队列处理。
- **视频打开与后端契约**：`VideoOpenService` 通过 `IExternalPlayerAdapter` 与 `ExternalPlayerRegistry` 接入 PotPlayer x64、VLC 3.x x64（及开发版内置 libVLC）；`MediaPlaybackBackend` 统一采样、控制与生命周期能力。详见 [外部播放器预设与契约](../playback/external-players.md)。
- **定位事务**：视频定位与历史续播统一经由唯一 `SeekController` 编排，严格区分 `Rejected`、`Submitted` 与 `Unknown` 状态。详见 [公共定位事务](seek-transactions.md)。
- **标题解析与自动匹配**：`HybridMediaTitleParser` 结合规则与静态链接的 `Anitomy`（锁定于 `toolchain/anitomy.lock.json`，输入上限 1024 字符、候选上限 16 条）解析标题；`PlaybackRecovery` 在视频就绪后协调匹配期间暂停与结果恢复；`MediaAssociationStore` 原子维护 `media/media-associations.json`（上限 512 条、512 KiB）。
- **流式 XML 解析**：异步读取并将非法 C0 控制字符替换为空格（保留 TAB/LF/CR），支持 UTF-16/32 字节序；模式 1/2/3 映射滚动、4/5 映射固定，缺失颜色回退白色；100 万条总上限包含被过滤条目，失败或取消不提交部分结果。
- **配置与日志**：`settings.ini`（UTF-8 带中文注释）通过 `QSaveFile` 原子保存并合并 200 ms 高频输入；日志系统提供有界 UI 队列（最多 1000 条）与 2 MiB 单文件轮转。

### 3.3 Windows 平台适配（`src/platform/windows`）

- `MediaMonitor` 调度播放器后端。`WindowQueries` 负责前台窗口及所有者链、播放器所在屏幕和原生窗口指标。会话匹配仍通过 `PlayerProcessIdentity` 验证。
- **受控实例识别**：通过进程句柄、PID、创建时间、程序路径与所属主窗口绑定校验受控播放器，禁止按进程名、窗口标题、枚举次序或 AUMID 猜测或接管已有普通播放器窗口。
- **层级协调与置顶维护**：`WindowLayerController` 在 GUI 线程集中维护“面板所属对话框 > 工具栏所属浮层 > 工具栏 > 主面板 > 弹幕覆盖层”的次序；置顶仅保留 `0`/`1`，通过进程外 WinEvent（16 ms 合并）与 100 ms 周期兜底检查异常并整组恢复 `HWND_TOPMOST`，不激活窗口。
- **原生文件对话框**：在 Windows 上使用系统原生文件对话框并绑定所属窗口与任务代次，任务失效时立即作废请求并关闭对话框。
- **RAII 生命周期**：线程、窗口钩子与句柄遵循 RAII，停止时合作取消并等待退出，严禁强制 `terminate` 工作线程。
- **静态版退出**。Windows 上的 Qt 6.11.0 静态版在主线程的 Qt 线程局部数据释放后才析构进程级图片缓存。若缓存仍持有过期计时器，Qt 会报告跨线程停止计时器。独立目标 `danmax_quick_shutdown` 在应用退出回调中检查缓存所属线程和唯一的 30 秒计时器，释放无引用图片，再让缓存自身处理最后一次计时器事件并重置编号。此时 QML 引擎已经销毁，GUI 事件分发器仍可用。
  - 仅 `src/app/StaticQuickShutdown.cpp` 引用 `Qt6::QuickPrivate` 的图片缓存头。动态版、渲染器、QML 样式和领域层均不依赖该实现。升级 Qt 时复核[缓存的清理行为](https://github.com/qt/qtdeclarative/blob/v6.11.0/src/quick/util/qquickpixmapcache.cpp#L1393-L1413)和[应用退出回调](https://doc.qt.io/qt-6/qcoreapplication.html#qAddPostRoutine)，若上游已修复则移除适配。
  - `application_smoke` 和 `application_image_smoke` 在进程外检查退出日志。测试启用 `QT_FORCE_STDERR_LOGGING=1`，即使程序返回 0，出现跨线程启动或停止计时器的警告仍会失败。

## 4. 渲染、时间轴与资源规则

1. **单一时钟帧驱动**：可见播放由 Qt Quick `afterAnimating` 按实际单调时间差（`delta`）驱动；隐藏、未暴露或暂停时切换至低频 33 ms 维护节奏。
2. **显式语义分离**：
   - 媒体时间决定投放，动画时间决定滚动位移与寿命（随已知速率缩放，未知速率按 1 倍）。
   - **暂停**冻结弹幕位置、寿命与轨道占用；恢复时不补偿墙钟耗时。
   - **跳转**或**媒体切换**同时重置投放游标、活动对象与轨道索引，清空当前在屏弹幕。
   - **设置变更**通过 `reconfigure()` 保留投放游标与活动对象，仅局部重排轨道并淘汰超限较新对象（计入 `retiredBySettings`）。
3. **密度切换**。未指定 `DANMAKU_RENDER_BACKEND` 或将其设为 `auto` 时，D3D11 在自动纹理预算、描边宽度为 1 的条件下按活动条数选择路径。从图片路径达到 1,600 条时切换到 Qt 文字节点，低于 1,000 条时恢复图片路径。中间区间沿用当前路径，避免反复重建场景。切换复用现有变换节点和布局，每次同步最多转换 192 个已有图片或文字节点。未完成时请求下一次更新，暂停时也能完成转换，不推进引擎时钟。新入场项直接使用目标路径，图片仍受纹理预算和准备时间限制。指定 `image` 或 `text` 可固定路径。
4. **自适应文字纹理预算**。图片路径将每条弹幕及描边按实际 DPR 栅格化并通过 `QSGSimpleTextureNode`（`TextureCanUseAtlas`）渲染。自适应模式下从最多 64 MiB 起步，保留 25% 缓冲按两倍档位扩缩至上限（默认 512 MiB，可配 32–1024 MiB）；单帧新增估算上限 4 MiB、准备耗时上限 2 ms。超尺寸、超预算或未就绪条目平滑降级为 `QSGTextNode` 矢量节点。
5. **生命周期清理**：在 `sceneGraphAboutToStop` 的直接连接中释放场景图纹理资源；隐藏期间不补发新弹幕（计入 `suppressedWhileHidden`），恢复可见时保持存活对象 ID 与位置。

## 5. 项目内工具链与构建边界

- **严格控制范围**：Qt SDK、CMake、Ninja、下载缓存、QML 磁盘缓存（`.cache/qml/<Qt版本>/`）、临时目录（`.cache/tmp/`）与运行目录（`out/run/<预设>/`）全部受脚本子进程环境变量隔离在项目根目录下；禁止依赖全局包缓存或修改系统永久 `PATH`。
- **系统安装边界**：MSVC 编译器、Windows SDK 与显卡驱动缓存属于系统级组件，无法完全搬迁至项目目录。本机系统工具路径必须在 `.local/toolchain.local.json` 中显式声明（由 `scripts/doctor.ps1` 报告真实路径），禁止静默回退或复制既有 MSVC 安装目录。
- **独立准备与禁止内联构建**：依赖下载与哈希校验仅通过 `bootstrap.ps1`、`prepare-*.ps1` 显式执行；`build.ps1`、`package.ps1` 不得自动联网。禁止在源码目录内直接构建，Debug 与 Release 使用独立预设目录，移动项目后必须重新配置。

## 6. 内置 libVLC 开发接入边界

仅 `windows-libvlc-debug` 与 `windows-libvlc-release` 预设通过 `DANMAKU_ENABLE_LIBVLC` 启用内置播放页（依赖共享于 `toolchain/libvlc.lock.json`）。`VideoViewportController` 在 GUI 线程管理自有原生视频子窗并通过 `SetWindowSubclass` 同步拥有权下的透明弹幕覆盖层；`LibVlcBackend` 在单一后台线程串行调用 libVLC C API。默认发布打包脚本拒绝内置构建，完整细节见 [内置播放页接入](../playback/libvlc-integration.md) 与 [覆盖层原生跟随设计](../playback/overlay-follow.md)。

## 相关内容

- [双任务工作流](dual-workflows.md)
- [播放中心](now-playing.md)
- [公共定位事务](seek-transactions.md)
- [外部播放器预设与契约](../playback/external-players.md)
- [FluentWinUI3 界面设计系统](../ui/ui-design-system.md)
- [Windows 便携分发](../release/packaging.md)
