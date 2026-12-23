#requires -Version 7.0
param([string] $Baseline = '19c69bc', [switch] $Test)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath("$PSScriptRoot/..")
$aboutPage = Get-Content -LiteralPath "$root/qml/pages/AboutPage.qml" -Raw
$feedbackIcons = @{ reportBugCard = 'bug'; suggestFeatureCard = 'lightbulb'; discussionsCard = 'chat-multiple' }
foreach ($card in $feedbackIcons.Keys) {
    $icon = $feedbackIcons[$card]
    if ($aboutPage -notmatch ('objectName:\s*"{0}"[^{{}}]*iconSource:\s*Ui\.icon\("{1}"\)' -f $card, $icon)) {
        throw "关于页 $card 应使用 $icon 图标。"
    }
}
$base = git -C $root rev-parse --verify --end-of-options "$Baseline^{commit}"
if ($LASTEXITCODE) { throw '无法解析基线提交。' }
$iconContracts = @{
    'shell/NavigationPane.qml' = @('I18n.nav.media, icon: "library"')
    'features/anime/AnimeDetailHeader.qml' = @('Ui.icon("search-16")')
    'features/danmaku/MatchingRecoveryPane.qml' = @('Ui.icon("folder-open")')
    'pages/PlayerPage.qml' = @('page.player.video ? "movies-and-tv"')
    'features/toolbar/ToolbarActions.qml' = @(
        'Ui.icon("broom-16")', 'Ui.icon("developer-board-16")', 'Ui.icon("window-16")',
        'root.manualMode ? "rewind-16" : "chevron-left-16"',
        'root.manualMode ? "fast-forward-16" : "chevron-right-16"'
    )
}
foreach ($path in $iconContracts.Keys) {
    $body = Get-Content -LiteralPath "$root/qml/$path" -Raw
    foreach ($expected in $iconContracts[$path]) {
        if (!$body.Contains($expected)) { throw "请检查 $path 的图标映射 $expected" }
    }
}
function Get-ContractNames([string[]] $Lines) {
    foreach ($line in $Lines) {
        if ($line -match 'objectName:\s*"([^"]+)"') { "object $($Matches[1])" }
        if ($line -match 'Q_PROPERTY\(\s*(\S+)\s+(\w+)\s+READ') { "property $($Matches[1]) $($Matches[2])" }
        if ($line -match 'Q_INVOKABLE\s+(\S+)\s+(\w+)\(') { "command $($Matches[1]) $($Matches[2])" }
    }
}
foreach ($scope in @('qml','src/application/AppController.h','src/application/NowPlayingModel.h',
                      'src/application/MediaSession.h','src/application/DanmakuSession.h')) {
    $before = git -C $root grep -h -E 'objectName:|Q_PROPERTY|Q_INVOKABLE' $base -- $scope
    if ($LASTEXITCODE) { throw "无法读取基线 $scope" }
    $after = Get-ChildItem -LiteralPath (Join-Path $root $scope) -Recurse -File | Get-Content
    $missing = Compare-Object @(Get-ContractNames $before) @(Get-ContractNames $after) |
        Where-Object SideIndicator -eq '<='
    if ($missing) { throw "$scope 缺少基线名称 $($missing.InputObject -join ', ')" }
}
Write-Host "已核对 $Baseline 的静态对象名、播放属性与命令名称。"

# The application and the test fixture share this explicit QML manifest.
$qmlRoot = Join-Path $root 'qml'
$sources = Get-ChildItem -LiteralPath $qmlRoot -Recurse -File -Filter '*.qml'
$paths = foreach ($source in $sources) {
    $relative = [IO.Path]::GetRelativePath($qmlRoot, $source.FullName).Replace('\','/')
    $lines = Get-Content -LiteralPath $source.FullName
    if ($relative.StartsWith('controls/')) {
        if ($lines -match '^\s*import\s+"(?:\.\./)*(?:shell|features|pages|windows)(?:/|")' -or
            $lines -match '\bproperty\s+(?:QtObject|var)\s+backend\b') {
            throw "通用控件依赖了业务层或控制器。请检查 $relative"
        }
    }
    if ($lines -match '^\s*import\s+QtQuick\.Controls\..*\.impl\b|background\??\.selector\b') {
        throw "控件使用了 Qt 样式内部接口。请检查 $relative"
    }
    $relative
}
$registered = foreach ($line in Get-Content -LiteralPath (Join-Path $qmlRoot 'CMakeLists.txt')) {
    if ($line -match '^\s+([\w/.-]+\.qml)\s*$') { $Matches[1] }
}
$difference = Compare-Object $paths $registered -CaseSensitive
if ($difference) { throw "QML 源码和模块清单不一致。请检查 $($difference.InputObject -join ', ')" }
Write-Host "已核对 $($paths.Count) 个 QML 文件、通用控件依赖和公开样式接口。"

if ($Test) {
    . "$PSScriptRoot/common.ps1"
    Invoke-ProjectEnvironment {
        $runner = Join-Path (Get-ToolPaths).Qt 'bin/qmltestrunner.exe'
        $env:QT_QPA_PLATFORM = 'offscreen'
        $env:QT_QUICK_BACKEND = 'software'
        $result = Get-ProjectPath ("out/validation/qml-" + [Guid]::NewGuid().ToString('N') + ".txt")
        New-Item -ItemType Directory -Force (Split-Path -Parent $result) | Out-Null
        try {
            Invoke-Checked $runner @('-input', (Get-ProjectPath 'tests/qml'), '-o', "$result,txt")
        } finally {
            if (Test-Path -LiteralPath $result) { Get-Content -LiteralPath $result | Out-Host }
        }
    }
}
