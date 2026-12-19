#requires -Version 7.0
# Analyse successive snapshots, including samples retained from a failed run.
function Measure-PlaybackTimeline {
    param([Parameter(Mandatory)][object[]] $Samples, [Parameter(Mandatory)][int] $Seconds)
    $last = $null
    $stalls = [Collections.Generic.List[int]]::new()
    $gaps = [Collections.Generic.List[int]]::new()
    $errors = [Collections.Generic.List[int]]::new()
    $identityChanges = [Collections.Generic.List[int]]::new()
    $lastSecond = 0
    $memory = foreach ($sample in $Samples) {
        $second = [int]$sample.seconds
        if ($second -ne [Math]::Min($lastSecond + 10, $Seconds)) { $gaps.Add($second) }
        if ($sample.error) { $errors.Add($second) }
        if (!$sample.session -or !$sample.handle -or $sample.handle -eq '0' -or
            ($last -and ($last.session -ne $sample.session -or $last.handle -ne $sample.handle))) {
            $identityChanges.Add($second)
        }
        # Ignore a partial final interval and endpoints explicitly marked paused.
        if ($last -and $second - $lastSecond -eq 10 -and $last.playing -eq 'True' -and $sample.playing -eq 'True' -and
            $last.session -eq $sample.session -and [long]$sample.displayed -eq [long]$last.displayed) {
            $stalls.Add($second)
        }
        $lastSecond = $second
        $last = $sample
        [double]$sample.memoryMiB
    }
    if ($lastSecond -ne $Seconds) { $gaps.Add($Seconds) }
    $workingSet = $memory | Measure-Object -Minimum -Maximum -Average
    [pscustomobject]@{
        sampleCount=$Samples.Count; lastSecond=$lastSecond
        sampleGaps=$gaps.ToArray(); unchangedFrameIntervals=$stalls.ToArray()
        errorSamples=$errors.ToArray(); identityChanges=$identityChanges.ToArray()
        workingSetMinMiB=$workingSet.Minimum; workingSetPeakMiB=$workingSet.Maximum
        workingSetMeanMiB=$workingSet.Average; workingSetFinalMiB=[double]$last.memoryMiB
        displayed=[long]$last.displayed; lost=[long]$last.lost
    }
}
