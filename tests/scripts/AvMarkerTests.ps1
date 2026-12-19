#requires -Version 7.0
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$report = Join-Path $root ('out/validation/marker-test-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $report | Out-Null
$inputPath = Join-Path $report 'markers.csv'
@'
event,ms,span
audio,100,10
video,120,33
video,2100,33
audio,2100,10
audio,4300,10
video,4100,33
video,6100,33
audio,6110,10
audio,6130,10
video,8100,33
video,8200,33
audio,8150,10
audio,10100,10
video,12100,33
'@ | Set-Content -LiteralPath $inputPath
$measure = Join-Path $root 'scripts/measure-av-markers.ps1'
$summary = & $measure -Report $report
$pairs = @(Import-Csv -LiteralPath (Join-Path $report 'pairs.csv'))
if ($summary.pairs -ne 3 -or ($pairs.deltaMs -join ',') -ne '-20,0,200' -or
    $summary.medianAudioMinusVideoMs -ne 0 -or $summary.p95AbsoluteMs -ne 200) {
    throw 'Incorrect sign, percentile or ambiguous pairing.'
}
@('event,ms,span','audio,100,10','audio,2100,10') | Set-Content -LiteralPath $inputPath
$rejected = $false
try { & $measure -Report $report } catch { $rejected = $_.Exception.Message -like 'Not enough marker pairs*' }
if (!$rejected) { throw 'Missing video markers accepted.' }
Write-Host 'AV marker regression checks passed.'
