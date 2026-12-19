#requires -Version 7.0
Set-StrictMode -Version Latest
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/../../scripts/playback-timeline.ps1"

# Keep CSV fields as strings to exercise the same conversions as Import-Csv.
$samples = @'
seconds,position,playing,displayed,lost,memoryMiB,session,handle,error
10,9,True,242,0,300.5,a,10,
20,4,True,482,1,314,a,10,
30,4,False,482,1,311,a,10,
40,9,True,600,1,312,a,10,
41,10,True,600,1,310,a,10,
'@ | ConvertFrom-Csv
$pass = Measure-PlaybackTimeline -Samples $samples -Seconds 41
if ($pass.sampleGaps.Count -or $pass.unchangedFrameIntervals.Count -or $pass.identityChanges.Count -or
    $pass.errorSamples.Count -or $pass.sampleCount -ne 5 -or $pass.workingSetPeakMiB -ne 314 -or
    $pass.workingSetMinMiB -ne 300.5 -or $pass.workingSetFinalMiB -ne 310 -or $pass.lost -ne 1) {
    throw 'Normal seek, pause, partial final interval or working set calculation failed.'
}
$samples[1].displayed = '242'
$samples[2].session = 'b'
$samples[3].session = 'b'
$samples[3].handle = '11'
$samples[3].error = 'media error'
$fail = Measure-PlaybackTimeline -Samples $samples[0..3] -Seconds 50
if (($fail.sampleGaps -join ',') -ne '50' -or ($fail.unchangedFrameIntervals -join ',') -ne '20' -or
    ($fail.identityChanges -join ',') -ne '30,40' -or ($fail.errorSamples -join ',') -ne '40') {
    throw 'Timeline missed a stall, session change, handle change, player error or missing final sample.'
}
$gap = Measure-PlaybackTimeline -Samples $samples[0,2] -Seconds 30
if (($gap.sampleGaps -join ',') -ne '30') { throw 'Intermediate gap not detected.' }
Write-Host 'Playback timeline regression checks passed.'
