#requires -Version 7.0
param(
    [ValidateSet('d3d11', 'software')][string] $Backend = 'd3d11',
    [ValidateRange(0, 60)][int] $ForegroundWaitSeconds = 15
)
. "$PSScriptRoot/common.ps1"
Invoke-ProjectEnvironment {
    $tools = Initialize-Toolchain
    $exe = Get-ProjectPath 'out/build/windows-release/bin/ui_workflow_tests.exe'
    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw '请先构建 windows-release 的 ui_workflow_tests。' }
    $env:QT_QPA_PLATFORM = 'windows'
    $env:QT_QUICK_BACKEND = if ($Backend -eq 'software') { 'software' } else { $null }
    $env:QSG_RHI_BACKEND = if ($Backend -eq 'd3d11') { 'd3d11' } else { $null }
    $env:DANMAKU_NATIVE_INPUT_WAIT_MS = [string]($ForegroundWaitSeconds * 1000)
    $output = Get-ProjectPath 'out/validation/native-input'
    New-Item -ItemType Directory -Force -Path $output | Out-Null
    $log = Join-Path $output ("$Backend-" + (Get-Date -Format yyyyMMdd-HHmmss-fff) + '.txt')
    $cases = @('nativeToolbarMousePolicy', 'nativePanelAndDialogPolicy')
    Write-Host "即将移动鼠标并在测试窗口中点击。请保持桌面可用。日志位于 $log"
    & $exe @cases -v2 -o "$log,txt"
    $result = $LASTEXITCODE
    if (-not (Test-Path -LiteralPath $log)) { throw "未生成原生交互日志，退出码 $result。" }
    $lines = Get-Content -LiteralPath $log
    $lines | Select-String '^(PASS |FAIL!|SKIP |Totals:| +Actual| +Expected)' | ForEach-Object { Write-Host $_.Line }
    if ($result -ne 0 -or ($lines -match '^(SKIP |FAIL!)')) { throw '原生窗口交互测试失败或跳过。' }
    foreach ($case in $cases) {
        if (-not ($lines -match "^PASS +: UiWorkflowTests::$case\(\)")) { throw "未确认 $case 通过。" }
    }
}
