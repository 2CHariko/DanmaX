# FluentWinUI3 界面设计系统与交互规范

本文档定义 DanmaX 控制界面的 FluentWinUI3 设计规范、窗口布局、卡片与滚动组件契约、图标资产约束、原生系统对话框规则及界面验收范围。

> [!IMPORTANT]
> 所有控制面板与弹窗界面必须基于锁定 Qt 的官方 `import QtQuick.Controls.FluentWinUI3` 构建，保留官方 Fusion 回退依赖；严禁引入第三方 FluentUI、自行绘制非原生图标或使用 Qt 非原生文件选择器。弹幕覆盖层属于内容渲染层，不套用本文档中的控制面板卡片、底色或字号规则。

## 1. 控件库边界与主题语义

### 组件分层

所有正式组件由 [QML 模块清单](../../qml/CMakeLists.txt)注册到 `DanmaX 1.0`。应用和界面测试共用清单。移动组件时更新导入和清单，测试按清单生成独立的导入目录，避免加载旧位置残留的文件。

| 路径 | 职责和依赖 |
|---|---|
| `qml/Main.qml`、`qml/shell/` | 接收 C++ 注入的控制器，装配主窗口、导航和播放栏。`MainPageStack` 将模型和操作传给页面，`ShellDialogs` 协调跨页对话框和文件选择，`AppErrorBanner` 处理错误来源及操作。 |
| `qml/windows/` | 管理弹幕覆盖窗、工具栏和匹配恢复窗口。保留原生窗口生命周期、激活与穿透边界。 |
| `qml/pages/` | 组合六个页面。显式声明所需模型与状态，通过信号请求跨页操作。 |
| `qml/features/` | 按番剧、播放、播放器、弹幕、设置和工具栏划分。工具栏宿主负责连接控制器，子控件只接收所需状态和操作。 |
| `qml/controls/` | 共享卡片、反馈、图标、页面布局、弹窗与滚动控件。禁止反向导入页面、业务组件、应用外壳或窗口。 |
| `qml/theme/`、`qml/i18n/` | 通过 `Ui` 和 `I18n` 提供界面语义和文案。 |

### 主题入口

[Ui.qml](../../qml/theme/Ui.qml) 统一接收主题、文本缩放、透明效果、动画和对比度偏好。各组通过只读属性公开，组件不单独实例化它们。

| 入口 | 实现 | 内容 |
|---|---|---|
| `Ui.palette` | `FluentPalette.qml` | 文字、卡片、分隔线、状态色与观看模式 |
| `Ui.layout` | `LayoutMetrics.qml` | 字号、页面边距、卡片和导航尺寸 |
| `Ui.motion` | `MotionSettings.qml` | 导航、悬停、占位和工具栏动画 |
| `Ui.popup` | `PopupStyle.qml` | 弹窗尺寸、状态、材质、动画和采样边界 |
| `Ui.scroll` | `ScrollStyle.qml` | 滚动条尺寸、配色、动效和滚轮步长 |

### 控件行为

- **官方控件保真**。按钮、开关、输入框、下拉主体、滑块和标签页保持 Qt 官方 FluentWinUI3 默认实现。仅在第 3、4 节的共享组件中通过公开属性定制弹窗和滚动条。保留 Qt 控件的焦点管理、键盘导航、无障碍和按钮角色。严禁调用 Qt 私有样式 API。Qt 6.11 下允许将 `TabButton` 的公开 `icon.color` 绑定至 `palette.buttonText`。
- **主题管理**：默认跟随系统主题，用户选项仅为 **系统**、**浅色**、**深色**；主题色、字号、间距与圆角统一集中于 `qml/theme/Ui.qml` 语义层管理，禁止在各页面散落固定浅色 `palette` 或硬编码状态颜色。系统启用高对比度时单独适配并跟随系统语义。
- **卡片与标签**。在对比度主题下，卡片悬停或按下时使用系统高亮背景。直接显示在高亮背景上的标题、说明和错误信息使用对应的高亮文本色。带独立背景的计数标签保留窗口背景色和窗口文本色。
- **评分与封面**。首页横幅和详情页使用 `Ui.palette.ratingFill`、`Ui.palette.ratingBorder` 和 `Ui.palette.ratingText`。封面上的文字和评分使用 `Ui.palette.media*` 配色。对比度主题下，使用不透明的系统窗口背景承托封面文字。海报容器使用 `Ui.palette.subtleFill`，计数标签使用 `Ui.palette.badgeFill`。
- **实时生效设置**：设置默认即时生效并保存，文本字段在完成编辑后校验提交，高频输入节流持久化；不提供统一的“应用全部”按钮，不要求无条件重启。
- **错误反馈**。横幅的文本和操作指向同一来源。设置文件读取异常时显示“备份并保存当前设置”，写入失败时显示“重试保存”，无效输入可单独关闭。紧凑播放栏保留播放错误，键盘聚焦标题或悬停可查看完整原因。日志级别保留文字，错误和警告分别使用 `Ui.palette.errorText` 和 `Ui.palette.cautionText`。

## 2. 主窗口布局、Mica 材质与内置观看例外

`MainPageStack` 维护主窗口的六个页面、标题焦点与最近浏览页。页码沿用现有命令行和后台导航约定。首页、播放、日志、设置、关于和媒体库依次使用 0 到 5。侧栏按钮的视觉顺序可以不同。通过 `Main.navigate(page)` 导航时，无效页码不改变页面和焦点。进入播放页会保留最近浏览页，供内置观看模式返回使用。

- **主窗口结构**：常规最小尺寸 `800 × 600` 逻辑单位（可用工作区不足时降至工作区尺寸减 32），默认启动尺寸 `1080 × 760`；导航展开阈值为 `1008`。上部采用“左侧导航栏 + 右侧主内容区”并排布局，下部由全宽底部播放条独占；侧栏、主内容背景与 1 px 垂直分割线止于播放条顶部。
- **侧栏导航规范**：使用标准 `ItemDelegate` 并配备左侧主题色胶囊指示条（Pill Indicator）；上部为 **首页 / 播放 / 媒体库**，底部依次为 **日志 / 关于 / 设置**。图标基准 `20`、图文间距 `12`、展开内边距 `16 / 12`，尺寸集中于 `Ui` 并响应文字缩放；窄屏收缩为纯图标模式，保留键盘焦点、可访问名称与工具提示。
- **Mica 与沉浸式标题栏**：通过静态编译的 `QWindowKit` 与 `WindowBackdropController` 在主窗协同管理 Mica 底板与 Windows 11 Snap Layouts 贴靠布局。左侧导航栏透出原生 Mica，右侧主内容区叠加半透明基底色（`Ui.palette.contentAreaSurface`）；顶部搜索框位于窗口按钮左侧居中区域（最大宽度 `440`、紧凑高度不低于 `28`），通过 QWindowKit 公开 API 排除拖拽命中。
- **内置视频观看布局例外**：仅当开发版内置播放器处于播放页时隐藏侧栏、垂直分割线与视频周围页面边距，窗口模式保留返回与 QWindowKit 窗口按钮及固定底栏，全屏模式隐藏标题栏并自动收起独立控制层；观看界面与底栏菜单通过 `Ui` 局部深色语义呈现，不改写全局主题。详见 [播放底栏与内置观看布局](../playback/playback-presentation.md)。

### 2.1 同级页面导航动效

侧栏和周历各保留一个 Tab 停靠点。使用上、下键在侧栏移动焦点，使用左、右键在周历移动焦点。按 Enter 或空格确认。对比度主题下，当前页使用静态系统色标记，焦点框独立移动。

主窗口沿用 Qt Quick Controls 的 FluentWinUI3 样式。页面动效参数集中在 `Ui.motion`，按微软 WinUI 源码的关键帧在 QML 中实现，不引入 Windows App SDK。

- **页面切换**。参考 [EntranceNavigationTransitionInfo](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/dxaml/phone/lib/ThemeTransitions.cpp#L3180-L3207)。`selectedPage` 表示导航目标，`MainPageStack.currentIndex` 表示正在显示的页面。旧页先用 150 毫秒淡出，随后切换常驻页面。新页以完整不透明度从下方 140 个逻辑像素处上移，持续 300 毫秒。页面标题和正文一起移动。标题栏、侧栏和底栏不随页面移动。
- **选中条**。参考 [NavigationView 同级选中条](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/NavigationView/NavigationView.cpp#L2452-L2510)。选中条与页面退场同时启动。DanmaX 按导航项所属的上、下两组选择动画，使用以下项目参数。
  - **组内移动**。前端用 200 毫秒伸展，后端用 400 毫秒收回。相邻项保持原伸缩效果。跨项时选中条中心继续移动，高度最多为 60 个逻辑像素。再次点击时从当前可见的两端继续运动。
  - **跨组切换**。选中条在原处用 100 毫秒收缩到零，移至目标行后用 180 毫秒展开到正常高度。收缩期间改选同一目标组中的其他项时，只更新落点。选中条不经过两组间的空白区域。
  - **布局变化**。侧栏尺寸改变时立即对齐所选项。导航项通过 `ItemDelegate.background` 公开属性绘制状态底色，遵循 [NavigationViewItem 状态映射](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/NavigationView/NavigationView_themeresources.xaml#L9-L20)。常规主题只显示一个共享选中条。禁止读取或修改 Qt 样式内部的 `selector`。
- **中断和焦点**。退场期间再次选择只更新目标页，选回原页即复位。退场结束后，若键盘焦点仍在页面堆栈上，焦点转到目标页标题。用户移到其他控件的焦点保持不变。导航到当前页不会重播转场。
- **即时切换**。初始化、隐藏或最小化窗口、系统关闭动画、高对比度和内置视频观看期间跳过动效。进入或离开原生视频页时保持视频窗口静止。需要读坐标或操作目标页的测试等待 `navigationRunning` 结束。可设置 `DANMAKU_VIDEO_UI_ARTIFACTS` 并运行 `UiWorkflowTests::navigationMotion` 留存图像。采样过程会影响帧间隔，不能用于判定实时帧率。

## 3. Fluent 卡片组合与统一组件

`CardSurface` 使用 [WinUI 主题资源](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/Common_themeresources_any.xaml)中的卡片背景和描边。分隔线使用 `Ui.palette.divider`。警告和错误横幅通过 `InfoBarSurface` 复用 [InfoBar](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/InfoBar/InfoBar_themeresources.xaml) 的状态底色、描边和最小高度。正文、操作和无障碍角色由宿主提供。工具栏提示窗按 [ToolTip 模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/ToolTip_themeresources.xaml#L76)设置内边距，保留独立非激活窗口。

- **独立卡片体系**：`SettingsRow` 与 `ActionCard` 统一采用 `Ui.layout.cardMinHeight`（`70 px`）、`Ui.layout.cardPaddingX` 和 `Ui.layout.cardPaddingY`（`16 px` 内衬）、圆角、半透明背景（`Ui.palette.cardBackground`）与 1 px 微细描边（`Ui.palette.cardBorder`），卡片间保持 `4 px` 垂直间距（`Ui.layout.cardGap`）。
- **分组容器**：`SettingsSection` 仅提供外置分组标题、说明与卡片流编排（`card: false` 时无外层大底板，仅在复合控制面板显式启用整体底板）。页面最大宽度 `1040`、组间距 `24`、宽窗边距 `32`、窄窗 `16`。设置页中的文字缓存、番剧元信息缓存、诊断与重置分组均默认展开展示（“关于”已独立为侧栏页面）。

### 浮层材质和模态对话框

- **材质分工**。主窗口沿用 [Mica](https://learn.microsoft.com/windows/apps/design/style/mica)。下拉框、菜单和信息浮层通过 `PopupSurface` 复用 [Acrylic](https://learn.microsoft.com/windows/apps/design/style/acrylic) 风格的 Qt 应用内合成。由 `PopupShadow` 分别绘制环境投影和方向投影。Qt 合成、Windows 原生 Acrylic 和 ThemeShadow 须分别报告，历史探针见 [Acrylic 验证](../research/probes/acrylic-popup-probe.md)。
- **采样范围**。`PopupSurface` 从锚点向上查找最近标记 `popupBackdropRoot` 的页面或对话框内容。只允许在同一窗口内采样与浮层分离的子树，禁止采样桌面、整个窗口或包含自身的 Overlay。`PopupMaterial` 按展开后的局部范围取半分辨率快照。快照不持续跟踪背景动画，关闭时释放纹理。Qt 场景不包含 DWM 在窗口后方合成的 Mica，透明部分使用主题底色补齐。
- **合成和描边**。先模糊局部快照，再按 [WinUI 应用内 Acrylic 参数](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/Materials/Acrylic/AcrylicBrush_themeresources.xaml#L44)分别控制亮度和着色。深色使用 `#2C2C2C`、亮度不透明度 0.96、着色不透明度 0.15。浅色使用 `#FCFCFC`、0.85 和 0。保留背景色相，叠加静态细颗粒并裁切圆角。文字和指示条不参与模糊。浮层使用 [SurfaceStrokeColorFlyout](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/Common_themeresources_any.xaml#L51)，深色为 `#33000000`，浅色为 `#0F000000`。对话框描边和菜单分隔线独立处理。
- **离线着色器**。修改 `resources/shaders/popup.frag` 后，在项目根目录运行 `& .tools/qt/6.11.0/msvc2022_64-static/bin/qsb.exe --qt6 -o resources/shaders/popup.frag.qsb resources/shaders/popup.frag`，同步提交源码和生成资源。常规构建将生成资源嵌入 `qrc:/shaders/`，无需额外安装 Qt Shader Tools。不得随程序分发独立着色器文件或编译工具。
- **降级**。关闭系统透明效果、节能、对比度主题、软件渲染、内置播放、无采样源或跨窗口时使用实色。软件渲染与对比度主题下关闭着色器投影。减少动画设置单独控制过渡。窗口背景的 Mica 开关不替代系统透明效果设置。
- **对话框**。设置确认、缓存、搜索、匹配、详情和播放器管理统一使用 `AppDialog`。参考 [WinUI ContentDialog 模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/ContentDialog_themeresources.xaml)，保留实色阅读区、遮罩、独立操作区、标题间距和模态焦点。文件对话框仍遵循第 5 节。
- **验收**。运行 `popupMaterialAndHitArea` 对比红蓝背景下重新打开浮层时的像素，检查黑白条纹的对比度衰减、纯色背景上的颗粒幅度、相邻高亮间隔、行尾点击和菜单高度。用 `settingsThemePopup` 验证设置页采样来源和取消选择。软件渲染验证实色回退，D3D11 验证材质响应。设置 `DANMAKU_POPUP_ARTIFACTS` 可保存深浅色截图。Qt 场景截图不能作为原生 DWM 合成证据。

### 下拉框与选项

- **`AppComboBox` 与 `PopupOption`**
  - 按 [WinUI 选项模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/ComboBox/ComboBox_themeresources.xaml#L601-L615)分开设置命中范围和高亮背景。以下尺寸均为逻辑像素。浮层外圆角为 8，列表左右内缩 4，上下内缩 5。整行可点击，背景四边再内缩 2，圆角为 3。首行高亮距浮层顶边 7，左右距外边缘 6。相邻高亮间隔 4，禁止用列表行距制造点击空隙。选中指示条为 3 × 16，距高亮左边缘 1。
  - 项目按参考图设置最小行高 37，默认高亮高度为 33。字体增大时按字高和内边距扩展。只有内容溢出时才为滚动条保留文字间距。遵循 [ComboBoxItem 状态映射](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/ComboBox/ComboBox_themeresources.xaml#L14-L22)。普通悬停、选中、选中后按下和选中后禁用使用二级填充。普通按下、选中后悬停和选中后失焦使用三级填充。键盘焦点框独立显示。
  - 非编辑态有有效选中项时围绕当前行原地展开，同时隐藏原控件外观。目标位置按设备像素对齐，避免奇数行高导致边缘模糊。列表最高为 `360 × 文本缩放`，距窗口边缘预留 20 个逻辑像素。支持 `F4`、`Alt+Down`、方向键、`Enter` 与 `Escape`。
  - 参考 [WinUI ComboBox 模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/ComboBox/ComboBox_themeresources.xaml#L517-L528)和[裁剪动画实现](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/dxaml/xcp/dxaml/lib/ThemeAnimations.cpp#L596-L870)。按最终尺寸布局列表，围绕锚点裁剪可见范围。展开用 250 毫秒，收起用 167 毫秒，末段 83 毫秒淡出。动画曲线为 `cubic-bezier(0, 0, 0, 1)`。编辑态保留输入框，沿贴近输入框的一侧揭开列表。关闭动画或开启对比度主题时直接切换。
  - 仅在初次打开或尺寸变化时校准位置，动画结束不重置滚动。用 `UiWorkflowTests::comboMotionAndKeyboard` 验证展开时移动高亮项、回车提交和退场中重新打开。
  - 鼠标悬停只更新视觉反馈。参考 [WinUI ComboBoxItem](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/dxaml/xcp/dxaml/lib/ComboBoxItem_Partial.cpp#L200-L218)，用独立的 `HoverHandler` 显示指针所在行，禁用会触发 [Qt 自动滚动定位](https://github.com/qt/qtdeclarative/blob/v6.11.0/src/quicktemplates/qquickcombobox.cpp#L435-L454)的条目悬停追踪。键盘导航继续使用 `highlightedIndex`，点击或按 Enter 确认选项。`comboHoverDoesNotScroll` 对比列表中部和首尾部分可见行的滚轮位移。

### 播放栏菜单与信息弹层

- **命令布局**。按 [WinUI MenuFlyout 模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/MenuFlyout_themeresources.xaml#L253-L274)采用鼠标输入的紧凑间距。以下尺寸均为逻辑像素，四边数值按左、上、右、下排列。菜单描边内上下各留 2。`AppMenuItem` 的背景内缩为 4、2、4、2，文字内边距为 11、4、11、5。高亮之间留 4，命中区覆盖整行。存在可勾选命令时，Qt 为所有命令统一预留 28 的勾选列。`AppMenuSeparator` 使用贯穿内容区的 1 像素分隔线，上下各留 1。
- **尺寸和定位**。宽度根据标题和命令内容计算。项目采用 136 至 360 的范围并跟随文本缩放。窗口内浮层优先对准触发按钮中心，按设备像素对齐，距窗边预留 12。宽度不足时优先满足窗边约束。`AppMenuHeader` 使用纯文本，超长来源在行尾省略，悬停可查看全文。播放器按 [FlyoutPresenter 模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/FlyoutPresenter_themeresources.xaml#L19-L29)设置 16、15、16、17 的内边距。设置按钮靠右。高度受限时通过 `Flickable` 和 `AppScrollBar` 滚动，键盘聚焦时将按钮移入视口。
- **背景色控制**。WinUI 菜单使用 Desktop Acrylic，信息浮层使用应用内 Acrylic。项目只采样同窗内容，通过 `Ui.popup.menuChromaLimit` 和 `Ui.popup.flyoutChromaLimit` 分别压缩鲜艳背景的色差。限值 16/255 和 28/255 是项目近似参数。下拉框沿用原有着色策略，不应用这两个限值。用 `popupMaterialAndHitArea` 检查高饱和度红蓝背景下的菜单色差、勾选列和行尾点击，用 `videoTaskMenusAndSourceLifetime`、`playbackFlyouts` 和 `popupSurfaceAndMotion` 检查三个入口的位置、键盘焦点及受限高度滚动。
- 参考微软的[菜单规范](https://learn.microsoft.com/windows/apps/develop/ui/controls/menus-and-context-menus)和[浮出控件规范](https://learn.microsoft.com/windows/apps/develop/ui/controls/dialogs-and-flyouts/flyouts)。弹幕和更多使用 `AppMenu`。当前来源显示在命令列表上方，不能获取菜单项焦点。鼠标打开时不预选命令，键盘打开时聚焦首个可用命令。播放器使用 `AppFlyout` 展示状态、名称和设置按钮。窄窗仍通过更多菜单进入播放器设置。
- `PopupMotion` 参考 [WinUI MenuFlyout 方向和关闭比例](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/dxaml/xcp/dxaml/lib/MenuFlyout_Partial.cpp#L245-L268)。在打开时测量按钮位置。窗口内优先向上展开，空间不足时选可用空间较大的一侧。内容按最终高度布局，从靠近按钮的一侧裁剪揭示，保留 4 个逻辑像素的间距。项目采用 200 毫秒展开、120 毫秒收起，关闭动效或启用高对比度时立即切换。用 `popupSurfaceAndMotion` 和 `playbackFlyouts` 检查上下两种方向、锚点和焦点。
- 工具栏的透明度和进度浮层复用 `PopupSurface`，保留原生非激活宿主及滑块拖动逻辑。宿主边缘没有足够的阴影空间，因此这两个浮层关闭外部阴影。

## 4. 统一滚动条与完整容器滚轮契约（`AppScrollBar`）

- **组件边界**。页面、列表、对话框、下拉浮层和菜单统一使用 `AppScrollBar`。Qt Quick 的 `ScrollBar` 与 `Flickable` 或 `ListView` 保持关联，负责滑块定位、拖动和触摸滑行。`ScrollBarChrome` 管理轨道、箭头和显隐状态。`WheelMotion` 只处理所属视口单轴的滚动请求。禁止在页面中另设滚轮动画或向窗口重发事件。
- **尺寸与布局**。按 [Microsoft 滚动控件指南](https://learn.microsoft.com/windows/apps/develop/ui/controls/scroll-controls)和 [WinUI 3 滚动条模板](https://github.com/microsoft/microsoft-ui-xaml/blob/e776bd62dfa6322427ecb8f7c9843105f8f6ab03/controls/dev/CommonStyles/ScrollBar_themeresources.xaml#L173-L198)设置 `Ui.qml`。交互区宽 16，轨道宽 12，滑块从 2 展开至 6，最短 30，单位均为逻辑像素。空间不足时优先保留滑块。独立通道距容器边缘 4，与内容至少间隔 8。通过 `Ui.scroll.inset()` 一次性预留空间，展开、收起或淡出不得挤压内容。启用方向使用 `AsNeeded`，无需方向使用 `AlwaysOff`。
- **紧凑浮层例外**。下拉列表和菜单使用覆盖式滚动条。下拉视口左右外边距均为 4，命令菜单的视口延伸到描边内侧。短列表不为滚动条预留空间。长列表保留相同的行宽和高亮内缩。滚动条优先接收自身范围内的输入，文字不进入滚动条命中区。禁止用行宽和溢出状态相互绑定。
- **交互与主题**。滚动时显示细条，悬停 400 毫秒后展开，离开 500 毫秒后收起，空闲 2 秒后隐藏。展开和收起各用 167 毫秒，淡入淡出用 83 毫秒。点击箭头移动一行，点击轨道移动一页。遵循 Windows 的 [AutoHideScrollBars](https://learn.microsoft.com/uwp/api/windows.ui.viewmanagement.uisettings.autohidescrollbars) 设置，关闭自动隐藏时保持展开。对比度主题使用系统色。轨道使用 Qt 半透明填充，箭头使用微软官方 SVG。原生 Acrylic 材质和字形的像素一致性须单独对照。
- **滚轮位移**。角度输入每 120 单位移动系统滚轮行数乘以 24 逻辑像素，单档最多一页。按带符号的比例累积目标，反向抵消，边界截断。动效开启时使用 Qt `NumberAnimation` 从当前位置向目标减速移动 210 毫秒。关闭动效时即刻到达相同目标。像素输入直接接管，保留设备惯性。拖动、外部定位和视口隐藏须停止未完成的动画，禁止给 `contentX` 或 `contentY` 添加全局动画。
- **事件范围**。正文、滑块、轨道及四周留白共享目标。`wheelRegion` 默认使用视口父项，必要时显式指定完整容器和上下界，排除弹窗底部操作区。保留子控件优先处理权。横向列表将普通纵向输入交给外层页面，横向手势与 `Shift + 滚轮` 驱动列表自身。容器隐藏时停用处理器，销毁时释放处理器。
- **回归验证**。运行 `UiWorkflowTests::nativeWheelMotion` 检查跨帧位移、连续与反向滚动、小角度累积、像素接管、减少动画、显隐与点击。运行 `marginWheelCoverageAndLifecycle`、`globalScrollLayout` 和 `railScrollingAndEpisodeRanges` 检查嵌套路由、边界、拖动和横向列表。真实鼠标、精密触控板、系统设置切换与混合 DPI 仍须实机验收。

## 5. 原生系统文件对话框与 Fluent SVG 图标资产

### 图标选用与尺寸

微软为 [Segoe Fluent Icons 字体](https://learn.microsoft.com/en-us/windows/apps/design/iconography/segoe-fluent-icons-font)推荐 16、20、24、32、40、48、64 的字号。项目将此序列用作 SVG 逻辑尺寸的参考，优先使用尺寸匹配的官方原稿。保留 Qt 官方控件的默认尺寸和滚动条专用 12 像素箭头。

| `Ui.layout` 属性 | 基准尺寸 | 使用位置 |
|---|---:|---|
| `iconCompact` | 16 | 紧凑操作、标题栏、悬浮工具栏和外链标记 |
| `iconStandard` | 20 | 卡片和导航，导航随文字缩放 |
| `iconPlayback` | 32 | 播放栏主按钮 |
| `iconPlaceholder` | 48 | 拖放提示和空闲占位 |
| `iconCover` | 64 | 无封面的播放任务 |

按操作含义选图。媒体库用 Library，弹幕匹配用 Search，本地 XML 用 Folder Open。工具栏用 Broom 清屏、Developer Board 切换调试信息、Window 打开主窗口。独立播放时用双箭头跳转 5 秒，同步模式用单箭头调整 0.5 秒偏移。提示和无障碍名称须说明步长。

高对比度下，标准控件沿用系统样式。独立图标使用系统前景色作为 SVG 蒙版填色，软件渲染时按前景色亮度选择浅色或深色稿。修改图标后运行 `scripts/verify-fluent-assets.ps1`，并验证按钮状态与键盘焦点。

### 图标资源与系统对话框

`PlaybackFileDialogs.qml` 管理主窗口的视频、独立 XML、替换 XML 和播放器程序选择。独立 XML 绑定播放上下文，替换 XML 绑定来源会话与任务编号。请求失效时关闭选择器，迟到的结果不能替换弹幕或触发导航。

- **Windows 原生文件选择器**：本地文件与目录的打开/保存必须使用系统原生对话框，**严禁设置 `DontUseNativeDialog` 或在原生创建失败时回退 Qt 绘制的非原生对话框**。绑定任务的对话框在任务失效、换片或所属匹配窗关闭时立即作废请求并请求关窗，迟到结果一律拒绝；无法满足窗口归属或关闭契约时使用 Windows SDK 原生适配并在失败时报告错误。
- **官方 Fluent System Icons SVG**：严禁在 QML 中使用 Canvas 或几何拼凑手绘功能图标。应用图标与标题栏按钮统一采用微软官方 Fluent System Icons SVG（集中管理于 `resources/fluent/`，通过 `resources/fluent/manifest.json` 锁定来源提交与 SHA-256，由 `scripts/verify-fluent-assets.ps1` 校验，`scripts/prepare-fluent-assets.ps1 -Offline` 离线重建深色改色稿）。通过 `Ui.icon(name)` 与 `FluentIcon` 按 `逻辑尺寸 × DPR` 栅格化调用；`QtSvg` 必须随包锁定与部署（静态方案显式包含 `QSvgPlugin` 与 `QSvgIconPlugin`）。品牌 Logo、番剧封面与 Qt 官方控件内部图形不强制转 SVG。

## 6. 首页搜索、异步占位与快捷交互组件

- `AnimeDetailDialog` 分帧准备剧集模型，`AnimeEpisodeSection` 展示分页和选集按钮。选集与翻页操作通过信号传回弹窗。
- `DanmakuServerEditor` 管理服务器草稿、排序、校验与保存。`DanmakuServerSection` 负责输入框同步、焦点与弹窗交互。
- `ToolbarActions` 管理快捷操作与按钮按压状态。`DanmakuToolbar` 控制自动收起、固定状态，以及定位与透明度弹窗的互斥。

- **首页顶部搜索与番剧详情**：使用官方 `SearchField`（512 字符上限、`Ctrl+F` 聚焦、回车/按钮触发手动搜索、最多 20 条相关性结果）。详情弹窗先打开再异步请求并保留 `CachedCoverImage` 与 `LoadingPlaceholder`（延迟 150 ms 显示共享脉冲骨架，遵循 `SystemUiPreferences` 减少动画/高对比度开关）；剧集每组最多 100 项，通过单个 `FrameAnimation` 每帧最多追加 8 项（超过 2 ms 让出）。
- **全局视频拖放反馈**：菜单、对话框等交互式弹出层可见时禁止视频拖放。共享工具提示只显示信息，窗口缩放时即使出现也保留拖放状态。接受单视频拖放时，使用 `QtQuick.Effects.MultiEffect` 捕获一次背景（最长边不超过 1600 px、模糊上限 40、深/浅底色遮罩 75%/80%），退出时通过 `Loader` 销毁纹理；软件渲染与高对比度回退纯色。
- **弹幕快捷工具栏与调试信息**：覆盖层调试信息默认宽 `320` 逻辑单位、标题最多两行纯文本省略。快捷工具栏以弹幕窗为所属窗口，由 `WindowLayerController` 统一协调 Z 序；顶部感应带与主条同宽、高 `10` 逻辑单位，未固定时离开整体区域 1 秒隐藏。

## 7. 验收要求

### 组件预览

构建 `windows-release` 后，在项目根目录用 PowerShell 7 运行以下命令。预览页只由 Qt Test 加载，不注册到正式应用。默认自动退出，设置 `DANMAKU_PREVIEW_SECONDS` 可保留交互窗口，最长 300 秒。

```powershell
. ./scripts/common.ps1
Invoke-ProjectEnvironment {
    $tools = Initialize-Toolchain
    $env:QT_QUICK_BACKEND = 'rhi'
    $env:QSG_RHI_BACKEND = 'd3d11'
    $env:DANMAKU_POPUP_ARTIFACTS = Get-ProjectPath 'out/validation/ui-refactor'
    $env:DANMAKU_PREVIEW_SECONDS = '60'
    & (Get-ProjectPath 'out/build/windows-release/bin/ui_workflow_tests.exe') componentGallery
}
```

检查深浅色卡片、警告横幅、下拉框、菜单、信息浮层和模态对话框。另运行 `pwsh -File scripts/verify-qml-contracts.ps1 -Baseline HEAD -Test` 检查对象名、模型接口与 QML 单元测试。

### 回归范围

UI 自动化与人工验收须覆盖：
1. 三核心页面（首页、播放、媒体库/设置）的浅/深主题、`520` / `800` / `1080` 窗宽、放大文字（如 `13.5 pt`）与高 DPI 缩放；
2. 逐点验证内容区、左侧留白、内容与滚动条间隙、滑块/轨道、外侧留白及上下留白的真实滚轮（含像素/角度、边界与嵌套目标）、滑块拖动及长下拉展开（当前项在末尾、上下展开、缩窗）；
3. Mica 合成效果须使用桌面合成截图验证（软件渲染纯色截图仅用于布局核对）；Narrator 屏幕阅读器、系统高对比度与跨屏表现须独立记录，未完成实机检查前不得宣称验收通过。

## 相关内容

- [看板娘设计设定集](mascot-design.md)
- [C++ / Qt 核心架构](../architecture/cpp-qt-architecture.md)
- [播放底栏与内置观看布局](../playback/playback-presentation.md)
- [Acrylic 浮层最小验证](../research/probes/acrylic-popup-probe.md)
- [WinUI 3 XAML Islands 评估](../research/winui-xaml-islands.md)
