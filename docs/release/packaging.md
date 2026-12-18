# Windows 便携分发

本文档说明 DanmaX 在 Windows x64 下的静态单文件（`static-exe`）、动态绿色目录（`directory`）与旧版自解压（`single-exe`）打包流水线、运行数据目录与分发边界。

> [!NOTE]
> 默认便携分发格式为 `static-exe`：Qt 6.11.0、C++ 运行库（`/MT`）、QML、Qt 静态插件与界面资源编入单个 `DanmaX.exe`，无启动器或运行库解压步骤。常规 Debug/Release 开发继续使用动态 Qt SDK；内置 libVLC 开发预设禁止进入正式发布包。

用户允许在同级目录保存配置、日志、缓存和临时文件，因此保留正常的原子配置保存、QML/图形缓存，不承诺运行时完全无文件写入。

## 准备、构建和打包

```powershell
# 常规工具与显式 MSVC/SDK 声明按 README 与 CONTRIBUTING 准备
pwsh -NoProfile -File scripts/bootstrap.ps1
pwsh -NoProfile -File scripts/prepare-anitomy.ps1
pwsh -NoProfile -File scripts/prepare-qwindowkit.ps1

# 联网准备：固定版本的 Qt 官方源码，SHA-256 校验后才解压
pwsh -NoProfile -File scripts/prepare-qt-static.ps1
# 下载包齐备时改为 prepare-qt-static.ps1 -Offline

# 以下步骤不联网；第一次编译 Qt 耗时较长
pwsh -NoProfile -File scripts/build-qt-static.ps1 -Jobs 8
pwsh -NoProfile -File scripts/build.ps1 -Preset windows-static-release -Test
pwsh -NoProfile -File scripts/package.ps1

# 从任意工作目录调用仍根据脚本位置定位项目
pwsh -NoProfile -File scripts/validate-static.ps1 -Executable out/packages/DanmaX-static-<时间戳>/DanmaX.exe
```

`toolchain/qt-static.lock.json` 固定 Qt 源码 URL、SHA-256、模块、许可证定位及特性。当前编译 `qtbase`、`qtshadertools`、`qtdeclarative` 与 `qtsvg`；开发 SDK 位于 `.tools/qt/6.11.0/msvc2022_64-static`，源码位于 `.cache/sources/qt-6.11.0-static`，`qtbase`/`qtshadertools` 构建位于 `out/build/qt-6.11.0-static/`，Quick/QML 为避免 MSVC 长路径限制使用 `out/build/qs/qml/`。工具版本沿用 `dependencies.lock.json`，编译器与 Windows SDK 仅取自 `.local/toolchain.local.json` 明确声明的系统安装；不搜索或静默回退到其他 Qt。

构建记录源码、安装路径和编译器身份。移动项目、改变工具链或更换 SDK 后必须重新配置到新的构建目录，不能搬用含旧绝对路径的 CMake 缓存。`-Reconfigure` 仅允许同路径、同编译器的显式特性重配置；不会自动删除旧产物或用户配置。

默认输出 `out/packages/DanmaX-static-<时间戳>/DanmaX.exe`，应用源码、匹配的 Qt 源码归档、许可证、重新编译说明、实际 DLL 导入表和包摘要放在独立的 `out/packages/materials-static-<时间戳>/`。每次创建新目录，不覆盖已有包。只运行程序时可单独移动 EXE；公开分发时还须按实际组件许可证提供对应材料。

`package.ps1` 会先按所选格式重新配置并增量构建当前主程序，再生成包；删除 `out/` 或其中的构建/打包目录后，直接重新执行打包命令即可恢复这些产物。项目内工具、Qt SDK、静态源码及已校验下载归档必须仍存在，依赖缺失仍按准备脚本处理，不在打包阶段自动联网。需要回归测试时另外执行对应预设的 `build.ps1 -Test`。

## 统一运行数据目录

```text
DanmaX.exe             主程序；静态版嵌入 Qt/QML，动态版另附 DLL 与插件
settings.ini          带详细中文注释的用户配置，首次运行创建
settings.ini.backup-*  损坏配置的保留备份，仅需要时出现
app.log                应用日志
app.log.1              日志轮转备份，仅需要时出现
cache/                 QML、图形管线等运行缓存
  tmp/                 本进程 TEMP/TMP；临时保存文件可自动删除
```

所有构建在创建 QGuiApplication 前设置进程自己的 TEMP/TMP、QML 缓存位置；QSaveFile 的原子保存临时文件位于配置文件所在目录。动态与静态版均默认将配置、日志和 cache/ 放在 EXE 旁；`--data-dir` 改变数据目录时，默认缓存跟随为该目录下的 cache/，`--cache-dir` 可独立覆盖。相对参数按调用者工作目录解释，相对 XML 路径保留这一语义。数据位置不可写时失败，不静默退回 AppData，不修改永久 PATH。

开发 `run.ps1` 默认先增量构建，再更新 `out/run/<预设>/` 并从中启动；Debug、Release、Static Release 分别部署、分别保存数据。动态版与 `package.ps1 -Format directory` 共用锁定 Qt 的部署规则，附带相对路径 qt.conf；运行时仅保留系统 PATH，不依赖 SDK 导入路径。程序、部署规则和依赖清单未变化且部署文件完整时复用部署；缺失或被改动的受管文件会触发重新部署。更新只覆盖程序和受管依赖，保留 settings.ini、app.log*、cache/ 等运行数据。`-NoBuild` 跳过构建但仍会检查并按需更新部署。

普通构建清理不删除 out/run/；该目录包含需自行备份的开发配置与弹幕。旧 `.local/data/`、`.cache/qml/<Qt版本>/` 和动态版 `data/` 不自动迁移、删除或覆盖。正式打包始终使用新的独立 staging，不从开发运行目录收集文件。

携带配置时同时移动 `settings.ini`；需要保留日志可一起移动 `app.log*`。`cache/` 可在全部实例退出后自行删除并重新生成。多实例共享默认设置位置，尚未增加跨实例配置写入协调。

`settings.ini` 使用 UTF-8，每个字段自带中文用途、默认值、范围和单位说明。此版本不读取或迁移旧 JSON/INI；手动编辑前退出所有实例，重新启动后读取。程序保存时重建固定说明，不保留额外注释和未知字段。详见 [配置说明](../user/configuration.md) 与 [完整默认模板](../user/settings.example.ini)。

## 依赖精简

Qt 与主程序使用 MSVC `/MT`；Qt 平台插件、实际 QML 模块、FluentWinUI3 和官方 Fusion/Basic 回退静态链接。QML 目标在 `qml/` 下创建，让 Qt 的导入扫描只遍历应用界面，避免收集 `.cache/` 中 Qt 自身的示例或测试依赖。其他 Controls 风格在 Qt 源码配置阶段关闭，保留标准文件对话框依赖。

Qt 默认 C++17 的 Windows 适配文件通过项目 CMake 钩子使用 MSVC `/await:strict`，与应用 C++20 的 C++/WinRT 标准协程 ABI 对齐；相关文件跳过不兼容的 C++17 预编译头。Qt 官方源码不打补丁，不压制 ABI 检查。依据为 [MSVC 协程支持](https://learn.microsoft.com/en-us/cpp/build/reference/await-enable-coroutine-support?view=msvc-170)。应用静态插件导入排除未使用的 generic、networkinformation，在线弹幕功能显式保留 Qt Schannel TLS 后端，使用 Windows 系统证书和密码能力，不引入 OpenSSL。

关闭 OpenGL、Vulkan、ICU、OpenSSL、DBus、Widgets、SQL 和 PrintSupport，使用 Qt 公开 D3D11 渲染后端。Qt 6.11 在 Windows 的 Gui 库仍编译 D3D12 相关代码，本项目选择 D3D11，不声称 D3D12 源码已移除。Qt D3D11 使用 Windows 系统的 D3DCompiler，静态包不携带 DXC/DXIL、Qt DLL 或 VC++ DLL。

打包用 MSVC `dumpbin /DEPENDENTS` 检查实际产物，拒绝 Qt、MSVCP、VCRUNTIME、CONCRT、DXC/DXIL 的外部导入。Windows 系统 DLL、系统字体和图形驱动仍属于平台依赖。静态链接不意味着程序摆脱操作系统，也不意味着驱动和 Windows 自身的缓存都能由应用控制。

本机实际导入包含 Windows 自带的 `icu.dll` 和 `d3d12.dll`；Qt 的外部 ICU 功能关闭并不等于 Windows API 不使用系统 ICU，选择 D3D11 也不等于 Qt Gui 的 D3D12 系统导入消失。系统库不复制或从包解压。原生模块清单可能出现输入法、性能叠加层等本机注入 DLL，不能据此认定它们是应用需要分发的依赖。

## 其他格式

```powershell
pwsh -NoProfile -File scripts/build.ps1 -Preset windows-release -Test
pwsh -NoProfile -File scripts/package.ps1 -Format directory
pwsh -NoProfile -File scripts/package.ps1 -Format single-exe
```

`directory` 使用锁定动态 Qt 的 `windeployqt`，输出 `out/stage/DanmaX-<时间戳>/`，适合调试或替换 Qt DLL。`single-exe` 是保留的旧 CAB 自解压格式：启动器静态链接自己的 CRT，动态 Qt 主程序解压至同级 `data/runtime/<包摘要前24位>/`；配置、日志和缓存在 `data/`。它逐文件校验并复用/修复运行库，损坏目录保留为 `.invalid-*`，不删除用户配置。开发阶段两种动态格式仍需要官方 VC++ x64 运行库，脚本不自动安装。

动态部署移除未使用的 Controls 风格、QML 调试、TUIO、网络信息插件，保留 Fluent/Fusion/Basic、Windows/offscreen、Qt Network、TLS 后端和必要图像、图形依赖。HTTPS 使用 Schannel，证书校验不跳过。自解压使用明确定位的 Windows makecab/Cabinet/BCrypt，不引入第三方压缩库。`validate-portable.ps1` 用于旧自解压格式，不能替代静态包验收。

在线弹幕缓存随应用缓存根定位，默认 `cache/danmaku/`；移植已下载内容时应携带该目录。发布验证需额外检查在线/缓存页和 TLS，已有旧包的验收成绩不能直接套用新产物。测试证书只用于回环模拟服务，不修改 Windows 证书存储，不随应用部署。

## 验证与分发边界

`validate-static.ps1` 在新建的项目内目录复制唯一 EXE，使用仅系统目录的 PATH 和故意无效的 Qt/QML 路径启动。检查冷/热启动、配置保留、中文空格路径搬迁、相对 XML 载入、原生浅/深 Fluent 与弹幕覆盖层、实验图片渲染、原生进程已加载模块，以及缓存路径受阻时的失败行为。记录启动期间文件创建和退出后目录清单，禁止 DLL/EXE/QML/RCC/CAB/QSB 运行库释放。报告、导入表和截图位于 `out/validation/static-<时间戳>/`。

实测结果见 [交付状态](../status/current-status.md)。干净 Windows 机器、真实穿透/混合 DPI/高对比度/Narrator 和长时间压力的未验收范围保持；本机测试不扩大这些结论。

静态 Qt 的公开发行仍需逐项核对实际模块与第三方代码许可、通知、对应源码和允许修改 Qt 后重新编译/链接的材料。包旁独立材料已经保留匹配 Qt 源码和本次应用源码、锁定清单及重建脚本，静态 EXE 没有阻止重新链接的 Qt 哈希检查；这些文件不等同于完成全部许可审查。详见 [第三方组件](third-party.md)。

依据：[Qt Windows 部署](https://doc.qt.io/qt-6/windows-deployment.html)、[Qt QML 静态插件](https://doc.qt.io/qt-6/qt-import-qml-plugins.html)、[Qt 官方许可说明](https://www.qt.io/licensing/open-source-lgpl-obligations)。

### 官方 FluentWinUI3 与 SVG 功能图标

- **官方控件栈**：正式构建和打包无需运行 `prepare-fluentui.ps1`，使用项目锁定 Qt 的官方 `FluentWinUI3` 与 `Fusion` 回退，不复制第三方 FluentUI 源码或图标字体。既有静态 SDK 锁中的 `qt5compat` 可以保留，不表示应用仍使用该模块。
- **SVG 图标打包**：功能图标直接嵌入官方 Fluent SVG 与深色改色稿；构建仅收集 SVG，不联网、不转图。动态部署显式包含 `qsvg`/`qsvgicon` 与锁定 `Qt6Svg`，并在隔离 PATH 的部署目录验证；静态锁包含 `qtsvg 6.11.0` 原始源码与 SHA-256（需先运行 `prepare-qt-static.ps1`，再离线执行 `build-qt-static.ps1 -Reconfigure`），应用导入 `QSvgPlugin` 与 `QSvgIconPlugin`，静态分发材料同步包含匹配的 `qtsvg` 源码和许可证。

## 自动化发布构建 (`scripts/release.ps1`)

```powershell
pwsh -NoProfile -File scripts/release.ps1
```

该脚本一键完成：

1. **两层版本模型与自动递增**：
   - 对外产品版本（Product Version）直接以 `CMakeLists.txt` 的 `project(DanmaX VERSION x.y.z)` 为单一真实源（SSOT）。
   - 内部构建编号（Build Number）通过 `.local/build_number` 计数器在每次正式打包时自动递增（或通过 `-BuildNumber <int>` 手动指定），并结合 Git Commit Hash 注入为 Windows PE `FILEVERSION` 四段式（如 `0,2,1,6`）与 `version.h` 编译期宏，彻底消除源码中的多处硬编码。
2. **静态单 EXE 便携版**：编译并校验依赖白名单（`dumpbin /DEPENDENTS` 拒绝外部 Qt/VC++ 运行库），输出 `out/release/v<version>/DanmaX-v<version>-windows-x64-portable.exe`。
3. **动态依赖绿色压缩包**：编译 Release 构件、调用 `windeployqt` 收集必要运行时、剔除未使用控件样式并压制为 `out/release/v<version>/DanmaX-v<version>-windows-x64.zip`。
4. **发布校验清单**：自动计算各二进制制品 SHA-256 哈希并生成 `out/release/v<version>/checksums.txt`。

## libVLC 开发构建边界

`windows-libvlc-debug`/`windows-libvlc-release` 只用于开发验证，通过 `DANMAKU_ENABLE_LIBVLC` 启用并在开发运行目录携带 DLL 与插件。现有发布格式不包含该运行库；`package.ps1` 会检查配置并拒绝内置构建，禁止把缺失运行库的程序标为可用内置播放器。无需释放运行库的单 EXE 方案及可分发插件清单另行研究。

源码机制、现有运行库体积、真正静态链接与自解压路线的比较见 [libVLC 单文件分发可行性](libvlc-single-file.md)。该分析尚未完成静态 libVLC 构建或分发验收，不改变上述打包保护。

## 相关内容

- [第三方组件、上游项目与合规说明](third-party.md)
- [libVLC 内嵌单文件分发可行性](libvlc-single-file.md)
- [PowerShell 开发与构建脚本手册](../engineering/scripts-manual.md)
- [当前交付状态与验收边界](../status/current-status.md)
