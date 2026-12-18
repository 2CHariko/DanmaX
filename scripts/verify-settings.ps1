#requires -Version 7.0
param([string] $Executable = 'out/build/windows-release/bin/DanmaX.exe')
. "$PSScriptRoot/common.ps1"
Invoke-ProjectEnvironment {
    $tools = Initialize-Toolchain
    $env:QT_QPA_PLATFORM = 'offscreen'
    $env:QT_QUICK_BACKEND = 'software'
    $data = Get-ProjectPath ("out/validation/refactor/settings-" + [Guid]::NewGuid().ToString('N'))
    Invoke-Checked (Get-ProjectPath $Executable) @('--smoke-test','--data-dir',$data,'--cache-dir',"$data/cache")
    $expected = [IO.File]::ReadAllText((Get-ProjectPath 'docs/user/settings.example.ini')).Replace("`r`n","`n")
    $actual = [IO.File]::ReadAllText("$data/settings.ini").Replace("`r`n","`n")
    if ($expected -cne $actual) { throw "默认配置与模板不同。请检查 $data/settings.ini。" }
    Write-Host '首次启动配置与示例模板一致。'
}
