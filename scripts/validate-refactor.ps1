#requires -Version 7.0
param([switch] $Repeat, [switch] $IncludeUi)
$ErrorActionPreference = 'Stop'
Push-Location (Join-Path $PSScriptRoot '..')
try {
    & ./scripts/verify-architecture.ps1
    & ./scripts/verify-fluent-assets.ps1
    & ./scripts/verify-qml-contracts.ps1
    & ./scripts/build.ps1 -Preset windows-core -Test
    & ./scripts/build.ps1 -Preset windows-release -Test
    & ./scripts/verify-settings.ps1
    if ($Repeat) { & ./scripts/test-repeat.ps1 }
    if ($IncludeUi) {
        . "$PSScriptRoot/common.ps1"
        Invoke-ProjectEnvironment {
            $tools = Initialize-Toolchain
            & ./scripts/validate-ui.ps1 -Executable out/build/windows-release/bin/DanmaX.exe
        }
    }
} finally { Pop-Location }
