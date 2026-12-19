#requires -Version 7.0
param([string] $Baseline = '19c69bc', [switch] $Test)
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath("$PSScriptRoot/..")
$base = git -C $root rev-parse --verify --end-of-options "$Baseline^{commit}"
if ($LASTEXITCODE) { throw '无法解析基线提交。' }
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
