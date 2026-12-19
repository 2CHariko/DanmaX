#requires -Version 7.0
param([Parameter(Mandatory)][string] $Report)
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
$events = @(Import-Csv -LiteralPath (Join-Path $Report 'markers.csv'))
$video = @($events | Where-Object event -eq 'video')
$audio = @($events | Where-Object event -eq 'audio')
# Use the first positive sample on each clock. Never reuse a tone. Reject
# ambiguous matches around seeks rather than assigning the next 2 s period.
$used = @{}
$pairs = @(foreach ($v in $video) {
    $near = @($audio | Where-Object { [Math]::Abs([double]$_.ms - [double]$v.ms) -lt 500 })
    if ($near.Count -ne 1 -or $used.ContainsKey($near[0].ms)) { continue }
    $a = $near[0]
    if (@($video | Where-Object { [Math]::Abs([double]$_.ms - [double]$a.ms) -lt 500 }).Count -ne 1) { continue }
    $used[$a.ms] = $true
    [pscustomobject]@{
        videoMs=[double]$v.ms; audioMs=[double]$a.ms
        deltaMs=[Math]::Round(([double]$a.ms - [double]$v.ms),3)
        videoIntervalMs=[double]$v.span; audioPacketMs=[double]$a.span
    }
})
if ($pairs.Count -lt 3) { throw "Not enough marker pairs. Check markers.err, the active audio endpoint and window visibility." }
$pairs | Export-Csv -NoTypeInformation -LiteralPath (Join-Path $Report 'pairs.csv')
function Get-MarkerMedian([double[]] $Values) {
    $sorted = @($Values | Sort-Object)
    $mid = [int][Math]::Floor($sorted.Count / 2)
    if ($sorted.Count % 2) { return $sorted[$mid] }
    return ($sorted[$mid - 1] + $sorted[$mid]) / 2
}
$abs = @($pairs | ForEach-Object { [Math]::Abs($_.deltaMs) } | Sort-Object)
$summary = [pscustomobject]@{
    audioMarkers=$audio.Count; videoMarkers=$video.Count; pairs=$pairs.Count
    medianAudioMinusVideoMs=Get-MarkerMedian $pairs.deltaMs
    p95AbsoluteMs=$abs[[Math]::Ceiling($abs.Count * 0.95) - 1]; maxAbsoluteMs=$abs[-1]
    medianVideoIntervalMs=Get-MarkerMedian $pairs.videoIntervalMs
    medianAudioPacketMs=Get-MarkerMedian $pairs.audioPacketMs
    firstThreeMedianMs=Get-MarkerMedian $pairs[0..2].deltaMs
    lastThreeMedianMs=Get-MarkerMedian $pairs[-3..-1].deltaMs
}
$summary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $Report 'av-sync.json') -Encoding utf8
$summary
