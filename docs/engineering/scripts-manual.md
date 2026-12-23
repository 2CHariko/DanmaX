# PowerShell 开发与构建脚本手册

DanmaX 使用 `scripts/` 目录下的自动化 PowerShell 7（`pwsh`）脚本驱动环境准备、诊断、编译、运行、打包发布、专项验证与历史调研。

> [!IMPORTANT]
> 除 `generate-icon.ps1`（依赖 Windows PowerShell 5.1 的 `System.Drawing`）及被点源引用的辅助库（`deployment.ps1`、`fluentui.ps1`、`portable.ps1`）外，其余可执行脚本头部均声明 `#requires -Version 7.0`，请使用 **PowerShell 7（`pwsh.exe`）** 执行。脚本通过 `common.ps1` 在子进程设置项目内临时目录与缓存路径，不修改系统永久 `PATH`，配置与构建阶段禁止自动联网。

## 1. 脚本全量索引

### 1.1 环境准备、依赖与诊断

| 脚本 | 常用参数 | 用途说明 |
|---|---|---|
| `bootstrap.ps1` | `[-Offline]` | 下载并 SHA-256 校验项目内 CMake、Ninja 与动态 Qt 6.11 SDK |
| `doctor.ps1` | — | 只读诊断 MSVC、Windows SDK、Qt、CMake、Ninja 及锁定清单状态 |
| `clean.ps1` | `[-Preset <Preset\|all>] [-All] [-Full]` | 安全清理校验过的构建目录（不删除 `.local/` 与 `out/run/`） |
| `prepare-anitomy.ps1` | `[-Offline]` | 准备并校验 `toolchain/anitomy.lock.json` 锁定的 Anitomy 源码 |
| `prepare-qwindowkit.ps1` | `[-Offline]` | 准备并校验 `toolchain/qwindowkit.lock.json` 锁定的 QWindowKit 源码 |
| `prepare-fluent-assets.ps1` | `[-Offline]` | 生成并更新 Fluent System Icons 深色改色 SVG 派生稿 |
| `verify-architecture.ps1` | — | 静态检查核心、渲染、平台和会话的直接依赖 |
| `verify-qml-contracts.ps1` | `[-Baseline 19c69bc] [-Test]` | 比较静态对象名和主要播放属性、命令名称。指定 `-Test` 时使用项目内动态 Qt 离屏运行 `tests/qml` 中的组件测试。真实窗口交互仍由 `ui_workflow` 等测试覆盖 |
| `verify-settings.ps1` | `[-Executable <路径>]` | 用隔离目录首次运行，逐行核对默认配置模板 |
| `test-repeat.ps1` | `[-Target <测试程序名>] [-Case <用例名>] [-Count 30]` | 离屏重复执行动态 Release 的 Qt Test 用例。默认验证同步超时，跳过也计为失败 |
| `validate-refactor.ps1` | `[-Repeat] [-IncludeUi]` | 依次检查依赖、图标和界面契约，构建并测试核心与动态 Release，再检查默认配置。可选重复测试与界面截图 |
| `verify-fluent-assets.ps1` | — | 离线校验 `resources/fluent/manifest.json` 中原稿与派生稿 SHA-256 |
| `generate-icon.ps1` | `-OutputDirectory <path>` | 构建期基于系统 `System.Drawing` 生成多尺寸 `.ico` 与 `.png` |
| `install-git-hooks.ps1` | — | 为当前仓库启用 `.githooks/commit-msg` 与 `.gitmessage` 提交模板 |

### 1.2 构建、运行与静态 Qt 工具链

| 脚本 | 常用参数 | 用途说明 |
|---|---|---|
| `build.ps1` | `[-Preset <Preset>] [-Test]` | 初始化 MSVC 环境并执行 CMake/Ninja 编译及可选 CTest |
| `run.ps1` | `[-Preset <Preset>] [-SmokeTest] [-BuildDirectory <dir>] [-NoBuild]` | 关闭同路径旧实例、增量构建并部署运行 `out/run/<预设>/` |
| `prepare-qt-static.ps1` | `[-Offline]` | 下载并校验 `toolchain/qt-static.lock.json` 锁定的静态 Qt 官方源码 |
| `build-qt-static.ps1` | `[-Jobs <1-32>] [-Reconfigure]` | 使用 MSVC `/MT` 编译项目专用静态 Qt SDK |
| `prepare-libvlc.ps1` | `[-Offline]` | 准备 `toolchain/libvlc.lock.json` 锁定的 libVLC 3.0.23 开发运行库 |

启用应用测试时，CMake 将本机已安装的部分 Windows 界面字体复制到构建目录下的 `test-fonts/`。只有使用 `offscreen` 的 CTest 用例通过 `QT_QPA_FONTDIR` 读取这些副本。字体副本不进入 `bin/` 或发布包。离屏平台的控件配色可能与 Windows 不同，请在 Windows 窗口中验收主题、对比度和焦点。

`application_smoke` 和 `application_image_smoke` 会检查进程退出前的标准错误输出。如果 Qt 报告跨线程启动或停止计时器，即使进程返回 0，CTest 也会判定测试失败。可在构建目录的 `Testing/Temporary/LastTest.log` 中查看原始警告。

使用 `--smoke-test --capture-state font-popup --seconds 30` 可延长字体下拉框的退出测试。默认演示弹幕只在开始时发送一批。图片渲染测试要求至少一次采样记录到图片节点。结束时若仍有活动弹幕，最后一次采样也必须包含图片节点。

### 1.3 打包、发布与共用库

| 脚本 | 常用参数 | 用途说明 |
|---|---|---|
| `release.ps1` | `[-BuildNumber <int>]` | 正式发布总控：递增构建号、生成静态单 EXE、静态便携 ZIP 与 `checksums.txt` |
| `package.ps1` | `[-Preset <Preset>] [-Format <static-exe\|directory\|single-exe>]` | 按指定格式重新配置、构建并打包，同时输出合规材料目录 |
| `common.ps1` | *(库文件)* | 沙盒环境、Toolchain 初始化、安全路径解析与锁清单校验 |
| `deployment.ps1` | *(库文件)* | 开发运行与动态打包共用的 Qt/QWindowKit 部署与受管文件检查 |
| `portable.ps1` | *(库文件)* | 旧版 CAB 自解压单文件打包辅助函数 |

### 1.4 自动化验证与性能基准

| 脚本 | 常用参数 | 用途说明 |
|---|---|---|
| `validate.ps1` | `[-Benchmark]` | 动态版页面主题烟雾测试与 500/2000 弹幕负载基准采样 |
| `validate-static.ps1` | `-Executable <path>` | 静态单 EXE 验收：无 DLL 释放审计、冷热启动、中文路径与加载模块检查 |
| `validate-ui.ps1` | `-Executable <path> [-ScrollPopup] [-SettingsGroups]` | FluentWinUI3 界面回归：滚动条通道、长下拉展开与浅深主题 |
| `validate-native-input.ps1` | `[-Backend d3d11\|software] [-ForegroundWaitSeconds 0-60]` | 在 Windows 交互桌面验证焦点、鼠标穿透和工具栏操作。默认使用 D3D11，任一用例跳过即判定本轮未通过 |
| `validate-portable.ps1` | `-Executable <path>` | 旧版 CAB 自解压单 EXE 完整性检查 |
| `prepare-av-fixtures.ps1` | `[-Cases h264,hevc,vp9,av1,delay] [-ProbeOnly]` | 使用项目内已有的 FFmpeg 生成测试片，使用声明的 MSVC 与 Windows SDK 编译时间标记探针 |
| `measure-av-markers.ps1` | `-Report <报告目录>` | 重算音画时间差、配对数量及绝对差 P95。正值表示声音较晚 |
| `validate-libvlc-playback.ps1` | `-Video <path> [-Seconds <int>] [-Fullscreen] [-AvMarkers] [-Opaque] [-Scale <double>] [-Theme <string>] [-RunName <name>] [-NoBuild]` | 内置 libVLC 实播、全屏往返与连接身份验证。退出后检查标准错误中的缓冲区申请失败、分片头解码失败以及 H.264、HEVC、VP9 和 AV1 的无帧或当前帧获取错误，命中时验证失败。在 `exit.json` 中记录 `decodeErrorLines`。应用日志出现 Qt 外部销毁或交换链 Alpha 警告时也会失败，分别记录为 `externalDestroyWarnings` 和 `alphaMismatchWarnings`。VLC 缩略图裁剪失败计入 `thumbnailFailures`，应用重置结果记录在 `thumbnailResets` 和 `thumbnailResetFailures`。按 [实播说明](../playback/libvlc-integration.md) 检查 `timeline.csv` 和 `timeline.json` |
| `measure-load.ps1` | `-Executable <项目内静态程序路径> [-Counts 10000,100000,500000] [-Seconds 6]` | 在独立数据目录用离屏软件后端加载合成 XML，每 25 毫秒采样进程私有字节，核对实际条数并输出 CSV。结果包含启动成本，短于采样间隔的峰值可能遗漏。 |
| `compare-performance.ps1` | `-Current <目录> [-Baseline <目录>]` | 汇总 `compare-renderers.ps1 -Rounds 3` 的同组中位数。传入基线时检查已记录的环境并计算变化百分比 |
| `compare-renderers.ps1` | `[-Seconds <int>] [-Preset <Preset>] [-Rounds <int>] [-Executable <项目内路径>] [-Backends <路径列表>]` | 默认分别测试 `text` 与 `image`。在 PowerShell 中使用 `./scripts/compare-renderers.ps1 -Backends image,auto -Counts 2000 -Rounds 3` 对比图片与自动路径。可指定同一预设的历史程序，以便在相同机器上复测。 |
| `compare-texture-budgets.ps1` | `-Xml <path> [-Count <int>] [-Scales <double[]>]` | 对比固定 64 MiB 与自适应 512 MiB 文字纹理预算表现 |

#### 验证原生窗口焦点和鼠标输入

先构建 `windows-release` 的 `ui_workflow_tests`。保存当前工作，确保测试窗口不会被其他窗口遮挡。脚本会移动系统鼠标，并向测试窗口发送点击。验证期间请勿操作鼠标。分别运行以下命令。

```powershell
./scripts/validate-native-input.ps1 -Backend d3d11
./scripts/validate-native-input.ps1 -Backend software
```

若 Windows 暂未授予测试窗口前台，脚本默认在每个主动激活步骤额外等待最多 15 秒。可在等待期间切换到对应测试窗口。指定 `-ForegroundWaitSeconds 0` 可按常规测试时限复测。额外等待不适用于鼠标操作后的焦点断言。若前台窗口、鼠标位置或命中窗口不符合预期，测试会跳过对应点击。详细日志位于 `out/validation/native-input/`。

测试通过 Win32 检查前台窗口、键盘焦点、鼠标捕获与窗口层级。输入目标为 Qt 测试窗口，对话框使用 Win32 所属窗口测试探针。真实播放器、系统文件对话框和多屏混合 DPI 需要单独验收。

#### 复现加载与渲染对照

`measure-load.ps1` 和 `compare-renderers.ps1` 调用 `benchmark-fixture.ps1`，在新建的验证缓存内预置 7 天的空放送表并检查运行后的缓存内容。这会减少首页加载番剧和封面对采样的影响。脚本不修改日常使用的缓存。若放送表被替换或出现其他元数据文件，脚本会终止。比较工具拒绝混用带有此标记和没有此标记的样本。

1. 将上一版同一预设的静态程序保存在项目的 `out/validation/` 下，保留原始文件。构建待测版本。
2. 关闭额外的验证进程。在同一显示器上分别向脚本传入两版程序的路径。内存测试每版运行至少 3 次，交替版本顺序。渲染测试使用相同的 `-Seconds` 和 `-Rounds 3`。
3. 核对每次 `summary.csv` 中的程序摘要、条数、运行时间和放送表标记。按版本和条数汇总峰值中位数。对渲染结果执行 `./scripts/compare-performance.ps1 -Current <本轮目录> -Baseline <上轮目录>`。
4. 分别报告 GUI 帧间隔、呈现回调和丢弃数。冷启动样本不能代替持续负载测试，呈现回调也不能用于推断光学帧率。

### 1.5 调研、探针与专项测试脚本（不参与正式发布构建）

| 脚本组 | 包含脚本 | 关联文档 |
|---|---|---|
| Anitomy 验证 | `test-anitomy-library.ps1`、`test-anitomy-probe.ps1` | [Anitomy 接入评估](../research/anitomy-evaluation.md) |
| libVLC 探针 | `prepare-libvlc-probe.ps1`、`probe-libvlc.ps1` | [libVLC 嵌入探针](../research/probes/libvlc-embedding-probe.md) |
| PotPlayer 探针 | `probe-potplayer-lifecycle.ps1` | [PotPlayer 联动调研](../research/potplayer-drop-open.md) |
| 浮层 Acrylic 探针 | `run-acrylic-popup-probe.ps1` | [Acrylic 浮层探针](../research/probes/acrylic-popup-probe.md) |
| 第三方 UI 调研 | `prepare-ui-library-probe.ps1`、`probe-ui-libraries.ps1`、`deploy-fluent-probe.ps1`、`prepare-fluentui.ps1`、`fluentui.ps1` | [UI 控件库评估](../research/ui-library-evaluation.md) |
| XAML Islands 原型 | `prepare-winui-island.ps1`、`probe-winui-island.ps1`、`measure-winui-island.ps1` | [WinUI 3 XAML Islands 评估](../research/winui-xaml-islands.md) |

## 2. 常见端到端工作流

### 2.1 新环境首次配置与调试构建

```powershell
pwsh -NoProfile -File scripts/bootstrap.ps1
pwsh -NoProfile -File scripts/prepare-anitomy.ps1
pwsh -NoProfile -File scripts/prepare-qwindowkit.ps1
Copy-Item toolchain/local.example.json .local/toolchain.local.json
# 编辑 .local/toolchain.local.json 填入本机 MSVC 路径后执行诊断
pwsh -NoProfile -File scripts/doctor.ps1
pwsh -NoProfile -File scripts/build.ps1 -Preset windows-debug -Test
pwsh -NoProfile -File scripts/run.ps1 -Preset windows-debug
```

### 2.2 静态单 EXE 打包与发布验收

```powershell
pwsh -NoProfile -File scripts/prepare-qt-static.ps1
pwsh -NoProfile -File scripts/build-qt-static.ps1 -Jobs 8
pwsh -NoProfile -File scripts/build.ps1 -Preset windows-static-release -Test
pwsh -NoProfile -File scripts/release.ps1
pwsh -NoProfile -File scripts/validate-static.ps1 -Executable out/release/v<version>/DanmaX-v<version>-windows-x64-portable.exe
```

## 3. 常见问题排查

- **提示需要 PowerShell 7.0**：请改用 `pwsh` 运行，勿使用系统自带 `powershell.exe`（5.1）。
- **提示缺少 `VsDevCmd.bat`**：复制 `toolchain/local.example.json` 到 `.local/toolchain.local.json`，设置正确的 `visualStudioPath` 与 `allowExternalSystemToolchain: true`，再运行 `scripts/doctor.ps1`。
- **`release.ps1` 报 `Static package imports disallowed runtime DLLs`**：确认未使用动态 Qt 或 `/MD` 依赖，应使用 `windows-static-release` 预设与项目内静态 Qt SDK。
- **`build-qt-static.ps1` 内存不足**：通过 `-Jobs 4` 降低并行编译核心数。

## 相关内容

- [Windows 便携分发](../release/packaging.md)
- [第三方组件与合规说明](../release/third-party.md)
- [Git 提交规范与 Hook 指南](git-commit-convention.md)
- [脚本目录说明](../../scripts/README.md)
