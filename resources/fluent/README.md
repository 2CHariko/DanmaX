# Fluent System Icons 图标资产说明

本目录存放 DanmaX 主控制面板、标题栏与快捷悬浮工具栏使用的微软官方矢量图标资源。

> [!NOTE]
> 上游仓库：[microsoft/fluentui-system-icons](https://github.com/microsoft/fluentui-system-icons)（MIT 许可证，详见同目录 [`LICENSE`](LICENSE)）。确切的上游提交哈希、原稿下载地址与 SHA-256 校验值均锁定在 [`manifest.json`](manifest.json) 中。

## 资产规格与着色规则

- **收录规模**。当前嵌入 35 个 20 px regular 原稿与 1 个 12 px filled 原稿，共 **36 个官方 SVG 和 36 个深色派生稿**。滚动条将 `caret-down` 旋转至对应方向。
- **深色派生规则**：深色稿保持官方矢量路径不变，仅将 `#212121` 替换为 `#DEDEDE`；不引入预渲染 PNG 图标、图标字体、运行期下载或构建期转图步骤。
- **控件与装饰区分**：标准控件通过公开 `icon.source` 与 FluentWinUI3 官方样式着色；装饰性 `FluentIcon` 按物理显示尺寸解码并在 DPI 变化后刷新。应用品牌图标与番剧封面保留原格式。
- **无障碍与高对比度**：系统启用高对比度时，装饰性图标按需隐藏，标准控件保留样式着色与无障碍名称；真实高对比度与多屏混合 DPI 行为仍需独立实机验收。

## 离线校验与派生重建

在项目根目录运行以下命令可离线核验全部原稿与深色派生稿哈希，或重新生成深色派生稿：

```powershell
pwsh -NoProfile -File scripts/verify-fluent-assets.ps1
pwsh -NoProfile -File scripts/prepare-fluent-assets.ps1 -Offline
```

- 仅当原稿缺失且显式以联网模式运行 `prepare-fluent-assets.ps1` 时才会下载至 `.cache/downloads/fluent/<commit>/`，并通过 `manifest.json` 哈希校验后才复制到本目录；配置与构建阶段永不触发下载。
- 运行时依赖锁定的 `QtSvg` 模块：动态部署包含 `Qt6Svg` 与 `qsvg`/`qsvgicon` 插件，静态 Qt 锁包含 `qtsvg` 并在主程序中显式导入 `QSvgPlugin` 与 `QSvgIconPlugin`。

## 相关内容

- [FluentWinUI3 界面设计系统与交互规范](../../docs/ui/ui-design-system.md)
- [第三方组件、上游项目与合规说明](../../docs/release/third-party.md)
- [PowerShell 开发与构建脚本手册](../../docs/engineering/scripts-manual.md)
