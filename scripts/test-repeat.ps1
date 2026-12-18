#requires -Version 7.0
param(
    [ValidateRange(1,1000)][int] $Count = 30,
    [ValidatePattern('^[a-zA-Z0-9_]+$')][string] $Target = 'overlay_toolbar_tests',
    [ValidatePattern('^[a-zA-Z0-9_]+$')][string] $Case = 'syncStateFreshnessAndOffset'
)
. "$PSScriptRoot/common.ps1"
Invoke-ProjectEnvironment {
    $tools = Initialize-Toolchain
    $exe = Get-ProjectPath "out/build/windows-release/bin/$Target.exe"
    if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw "请先构建 $Target。" }
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:QT_QUICK_BACKEND = 'software'
    $output = Get-ProjectPath ('out/validation/refactor/repeat-' + (Get-Date -Format yyyyMMdd-HHmmss-fff))
    New-Item -ItemType Directory -Path $output | Out-Null
    $failed = 0
    foreach ($i in 1..$Count) {
        $log = "$output/$i.txt"
        & $exe $Case -o "$log,txt"
        if ($LASTEXITCODE -ne 0 -or !(Test-Path -LiteralPath $log) -or
            !(Select-String -LiteralPath $log -Quiet -Pattern ("^PASS +: .*::" + $Case + "[(]")) -or
            (Select-String -LiteralPath $log -Quiet -Pattern '^SKIP ')) { $failed++ }
    }
    Write-Host "$Target / $Case 共 $Count 次，失败或跳过 $failed 次。日志位于 $output"
    if ($failed) { throw '重复测试未全部通过。' }
}
