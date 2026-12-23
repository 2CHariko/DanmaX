# AGENTS.md

## 项目方向与开发红线

- **唯一主线**：根目录 C++20 / Qt 6 Quick / Windows x64 项目为唯一开发入口；`archive` 分支的 `archive/python-qt/` 与 `archive/plans/` 仅作只读归档，不参与当前构建或重构。
- **项目内隔离边界**：开发工具与依赖须落入 `.tools/`、`.deps/`、`.cache/`、`out/` 与 `.local/`（均不入库）；严禁修改永久系统 `PATH`、默认依赖外部 Qt 或引入 Boost/spdlog/vcpkg/Conan/第三方测试或 UI 库。本机 MSVC 与 Windows SDK 须在 `.local/toolchain.local.json` 显式声明，禁止静默回退；配置与构建阶段严禁自动联网；清理动作不得删除 `.local/` 或 `out/run/`。
- **核心架构与渲染**：`src/core/` 仅依赖 C++20 标准库；采用单一单调时钟帧驱动，暂停冻结位置与寿命，跳转与换片重置状态，严禁为每条弹幕创建 `Timer`、独立线程或复杂 QML 树，严禁强制 `terminate` 工作线程。
- **播放器拥有权与定位**：视频同步与独立弹幕为互斥任务，共用唯一引擎、覆盖层与 `SeekController`；仅控制本应用启动并核实 PID、创建时间与路径的 PotPlayer（`/new`）或 VLC 实例，严禁强杀或按进程名/标题接管用户原有播放器，严禁使用进程注入、内存扫描或剪贴板副作用。
- **UI 与平台契约**：控制界面必须使用官方 `FluentWinUI3` 与 `Ui.qml` 语义层，功能图标尺寸使用 `Ui.layout` 语义值，按操作含义选图，变更后运行 `scripts/verify-fluent-assets.ps1`。所有功能图标须通过 `resources/fluent/` 使用微软官方 SVG（锁定 `manifest.json` 哈希）；本地文件/目录选择必须使用 Windows 原生对话框，严禁 `DontUseNativeDialog` 或回退 Qt 非原生界面。
- **组件边界**。`shell/` 负责路由与跨页装配，`windows/` 管理独立窗口，`pages/` 组合业务组件。页面和业务子控件按需接收模型、状态和操作信号。`controls/` 禁止依赖业务层和应用控制器。通过 `Ui` 访问颜色、布局、动效、弹窗与滚动语义。只使用 Qt 公开控件属性。新增或移动组件时同步更新 `qml/CMakeLists.txt`、导入和测试。
- **弹窗与材质**。下拉框、命令菜单、信息浮层和模态对话框分别复用 `AppComboBox`、`AppMenu`、`AppFlyout` 和 `AppDialog`。下拉选项按 WinUI 模板分离整行命中区和内缩高亮背景，选中与悬停相邻时保留 4 个逻辑像素的间距。短列表不留滚动通道，长列表只在溢出时叠加滚动条。仅从同窗且明确标记的内容区域采样，禁止递归采样浮层或捕获桌面。遵循系统透明效果、节能、对比度和动画设置。修改材质须同步更新着色器源码与离线编译资源。按[界面设计系统](docs/ui/ui-design-system.md)验证行尾命中、键盘焦点、深浅色材质和纯色回退。Qt 应用内合成与 Windows 原生 Mica、Acrylic 分别验收。
- **播放栏浮层**。命令、分隔线和来源标题分别复用 `AppMenuItem`、`AppMenuSeparator` 和 `AppMenuHeader`。保持整行可点击、勾选列对齐、标题不参与键盘选项导航。三个入口通过 `PopupMotion` 居中定位并避让窗边。菜单和信息浮层分别限制背景染色，验证高饱和度背景、长来源、受限高度和键盘操作。
- **滚动条与滚轮**。所有滚动容器统一使用 `AppScrollBar`。保留 Qt Quick 原生视口和滑块拖动，由 `ScrollBarChrome` 实现 WinUI 3 外观，由 `WheelMotion` 按轴累积滚轮目标。禁止逐档丢弃剩余位移、重复平滑像素输入或对滚动位置添加全局动画。遵循系统自动隐藏与减少动画设置。修改后须验证正文、留白、滚动条和嵌套列表的连续、反向及小角度输入，详见[界面设计系统](docs/ui/ui-design-system.md)。
- **验证与事实汇报**：核心逻辑使用 CTest / Qt Test 回归；透明穿透、焦点、多屏混合 DPI 与真实播放器须实机验证，汇报严格区分**已验证**、**已实现未验证**与**计划中**，不得将理论目标或模拟缩放写成实机验收结果。
- **文档与 Git 提交**：所有文档以**简体中文**为第一语言并遵循 Microsoft 技术文档规范；Git 提交信息必须遵循 **Conventional Commits 中文格式**（`<type>(<scope>): <简体中文主题>`），可使用 `scripts/install-git-hooks.ps1` 启用本地校验。

## 权威文档索引

开发或修改前，先通过 **[文档中心 (docs/README.md)](docs/README.md)** 定位对应专题规范，不在本文件重复堆砌细节：

| 领域 | 权威文档 |
|---|---|
| 架构、核心与构建边界 | [C++ / Qt 核心架构](docs/architecture/cpp-qt-architecture.md) · [双任务工作流](docs/architecture/dual-workflows.md) · [播放中心](docs/architecture/now-playing.md) · [公共定位事务](docs/architecture/seek-transactions.md) |
| 播放器与覆盖层 | [外部播放器预设与契约](docs/playback/external-players.md) · [内置播放页接入](docs/playback/libvlc-integration.md) · [观看布局](docs/playback/playback-presentation.md) · [覆盖层原生跟随](docs/playback/overlay-follow.md) |
| 界面设计系统与图标 | [FluentWinUI3 界面设计系统](docs/ui/ui-design-system.md) |
| 交付状态与已知限制 | [当前交付状态](docs/status/current-status.md) |
| 文档规范、脚本与提交 | [文档撰写规范](docs/engineering/documentation-style.md) · [Git 提交规范](docs/engineering/git-commit-convention.md) · [脚本手册](docs/engineering/scripts-manual.md) |
| 打包与开源合规 | [Windows 便携分发](docs/release/packaging.md) · [第三方组件与合规](docs/release/third-party.md) |
