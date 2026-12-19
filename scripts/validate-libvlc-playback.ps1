#requires -Version 7.0
param([Parameter(Mandatory)][string] $Video,
      [ValidateRange(60,7200)][int] $Seconds = 1800,
      [ValidatePattern('^[a-zA-Z0-9-]+$')][string] $RunName = (Get-Date -Format 'yyyyMMdd-HHmmss'),
      [switch] $NoBuild, [switch] $Opaque, [switch] $Fullscreen, [switch] $AvMarkers, [ValidateRange(1,3)][double] $Scale = 1,
      [ValidateSet('system','light','dark')][string] $Theme = 'system')
. "$PSScriptRoot/common.ps1"
. "$PSScriptRoot/deployment.ps1"
. "$PSScriptRoot/playback-timeline.ps1"
Invoke-ProjectEnvironment {
    if ($Fullscreen -and $Seconds -lt 120) { throw "Fullscreen validation requires at least 120 seconds." }
    $videoFile = Get-Item -LiteralPath $Video
    if ($videoFile.PSIsContainer) { throw 'Video must be a local file.' }
    $preset = 'windows-libvlc-release'
    $tools = Initialize-Toolchain
    if ($AvMarkers) {
        $probeExe = Get-ProjectPath 'out/validation/av-fixtures/probe.exe'
        if (!(Test-Path -LiteralPath $probeExe)) { throw 'Compile AvMarkerProbe first.' }
        $probe = $null
    }
    $build = Get-ProjectPath "out/build/$preset"
    if (-not $NoBuild) { & "$PSScriptRoot/build.ps1" -Preset $preset }
    $cacheText = Get-Content -LiteralPath (Join-Path $build 'CMakeCache.txt') -Raw
    if ($cacheText -notmatch '(?m)^DANMAKU_ENABLE_LIBVLC:BOOL=(?:ON|TRUE|1|YES)\r?$') { throw 'Validation requires an embedded build.' }
    if ($cacheText -notmatch '(?m)^CMAKE_BUILD_TYPE:STRING=Release\r?$' -or
        $cacheText -notmatch '(?m)^DANMAKU_STATIC_QT:BOOL=(?:OFF|FALSE|0|NO)\r?$') { throw 'Validation requires the dynamic Release preset.' }
    $runtime = Get-ProjectPath "out/run/validation/libvlc-$RunName"
    $exe = Sync-DevelopmentRuntime (Join-Path $build 'bin/DanmaX.exe') $runtime $build $tools $preset
    $report = Get-ProjectPath "out/validation/libvlc-integration/$RunName"
    if (Test-Path -LiteralPath $report) { throw 'Choose a fresh RunName to preserve validation evidence.' }
    New-Item -ItemType Directory -Force $report | Out-Null
    $mica = if ($Opaque) { 'false' } else { 'true' }
    # Deterministic offline matching and a real XML source selected in history.
    "[Meta]`nformatVersion=1`n[Online]`ndanmakuServers=`"[]`"`n[Appearance]`nmicaEnabled=$mica`n" |
        Set-Content -LiteralPath (Join-Path $report 'settings.ini') -Encoding utf8
    $xml = Join-Path $report 'validation.xml'
    $comments = foreach ($second in 0..7200) { '<d p="' + $second + ',1,25,16777215">内置播放同步验证 ' + $second + '</d>' }
    ('<i>' + ($comments -join '') + '</i>') | Set-Content -LiteralPath $xml -Encoding utf8
    @{version=1; entries=@(@{path=$videoFile.FullName.Replace('\','/'); title=$videoFile.Name;
        size=[string]$videoFile.Length; modified=[string]([DateTimeOffset]$videoFile.LastWriteTimeUtc).ToUnixTimeMilliseconds();
        position=0; duration=0; source=@{kind='xml'; path=$xml.Replace('\','/')}})} |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $report 'recent-videos.json') -Encoding utf8
    $env:QT_SCALE_FACTOR = [string]$Scale
    $env:VLC_PLUGIN_PATH = Join-Path $runtime 'libvlc/plugins'
    foreach ($variable in @('APPDATA','LOCALAPPDATA')) {
        $directory = Join-Path $report "runtime/$variable"
        New-Item -ItemType Directory -Force $directory | Out-Null
        [Environment]::SetEnvironmentVariable($variable, $directory, 'Process')
    }
    $info = [Diagnostics.ProcessStartInfo]::new($exe)
    $info.UseShellExecute = $false; $info.WorkingDirectory = $runtime
    foreach ($argument in @('--data-dir',$report,'--video',$videoFile.FullName,'--theme',$Theme,'--playback-validation',[string]$Seconds,
            '--report',(Join-Path $report 'result.json'),'--capture',(Join-Path $report 'composition.png'))) { $info.ArgumentList.Add($argument) }
    if ($Fullscreen) { $info.ArgumentList.Add("--fullscreen-validation") }
    $info.RedirectStandardOutput = $true; $info.RedirectStandardError = $true
    $process = [Diagnostics.Process]::Start($info)
    $stdout = $process.StandardOutput.ReadToEndAsync(); $stderr = $process.StandardError.ReadToEndAsync()
    @{pid=$process.Id; started=$process.StartTime.ToUniversalTime().ToString('o'); seconds=$Seconds; fullscreen=[bool]$Fullscreen; scale=$Scale; theme=$Theme; micaRequested=(-not $Opaque);
        exeSha256=(Get-FileHash -LiteralPath $exe).Hash; lockSha256=(Get-FileHash -LiteralPath (Get-ProjectPath 'toolchain/libvlc.lock.json')).Hash;
        cpu=@(Get-CimInstance Win32_Processor | Select-Object Name,NumberOfLogicalProcessors);
        gpu=@(Get-CimInstance Win32_VideoController | Select-Object Name,DriverVersion)} |
        ConvertTo-Json -Depth 6 | Set-Content -LiteralPath (Join-Path $report 'environment.json') -Encoding utf8
    Write-Host "Real playback validation PID $($process.Id); results: $report"
    # This orchestration waits for normal application exit; no process is killed.
    # The driver atomically replaces result.json every ten seconds. Retain
    # distinct snapshots so a late recovery cannot hide a long rendering stall.
    $timeline = Join-Path $report 'timeline.csv'
    $resultPath = Join-Path $report 'result.json'
    $lastSecond = 0
    $lastWrite = [DateTime]::MinValue
    do {
        $exited = $process.WaitForExit(500)
        if (-not [IO.File]::Exists($resultPath)) { continue }
        $write = [IO.File]::GetLastWriteTimeUtc($resultPath)
        if ($lastWrite -eq $write -and !$exited) { continue }
        try {
            # Allow QSaveFile to replace the report while this snapshot is open.
            $stream = [IO.File]::Open($resultPath, 'Open', 'Read', 'ReadWrite, Delete')
            try {
                $reader = [IO.StreamReader]::new($stream)
                try { $sample = $reader.ReadToEnd() | ConvertFrom-Json }
                finally { $reader.Dispose() }
            } finally { $stream.Dispose() }
        } catch [IO.IOException] { continue }
        $lastWrite = $write
        if ($sample.validationElapsedSeconds -le $lastSecond) { continue }
        $lastSecond = $sample.validationElapsedSeconds
        if ($AvMarkers -and !$probe -and !$exited -and [long]$sample.videoHandle) {
            $probe = Start-Process -FilePath $probeExe -ArgumentList @($process.Id,$sample.videoHandle) -WindowStyle Hidden -PassThru -RedirectStandardOutput (Join-Path $report 'markers.csv') -RedirectStandardError (Join-Path $report 'markers.err')
        }
        [pscustomobject]@{
            seconds=$lastSecond; observedUtc=[DateTime]::UtcNow.ToString('o')
            position=$sample.videoPosition; playing=$sample.videoPlaying
            displayed=$sample.embeddedPlayback.displayedPictures; lost=$sample.embeddedPlayback.lostPictures
            memoryMiB=$sample.memoryMiB; cpuPercent=$sample.cpuPercent
            session=$sample.videoConnection; handle=$sample.videoHandle; fullscreen=$sample.fullscreen
            error=$sample.videoError
        } | Export-Csv -LiteralPath $timeline -NoTypeInformation -Append -Encoding utf8
    } until ($exited)
    [IO.File]::WriteAllText((Join-Path $report 'stdout.txt'), $stdout.Result)
    [IO.File]::WriteAllText((Join-Path $report 'stderr.txt'), $stderr.Result)
    if ($AvMarkers -and $probe) { $probe.WaitForExit() }
    # FFmpeg can report decoder errors during shutdown even when the player exits successfully.
    $decodeErrors = [regex]::Matches($stderr.Result, '(?im)^.*(?:\b(?:thread_)?get_buffer\(\) failed|decode_slice_header error|\[(?:h264|hevc|av1|vp9)[^\]]*\]\s+(?:no frame!|Failed to allocate space for current frame|Get current frame error)).*$')
    # Read after process exit to include native window teardown. Normal VLC
    # WinProc WM_DESTROY messages do not indicate external Qt surface loss.
    $appLog = [IO.File]::ReadAllText((Join-Path $report 'app.log'))
    $externalDestroy = [regex]::Matches($appLog, 'External WM_DESTROY received').Count
    $alphaMismatch = [regex]::Matches($appLog, 'Swapchain says surface has alpha').Count
    $thumbnailFailures = [regex]::Matches($appLog, 'SetThumbNailClip failed').Count
    $thumbnailResets = [regex]::Matches($appLog, 'Taskbar thumbnail reset: (?:default|client)').Count
    $thumbnailResetFailures = [regex]::Matches($appLog, 'Taskbar thumbnail reset failed').Count
    @{exitCode=$process.ExitCode; thumbnailResets=$thumbnailResets; thumbnailResetFailures=$thumbnailResetFailures; decodeErrorLines=$decodeErrors.Count; externalDestroyWarnings=$externalDestroy;
        alphaMismatchWarnings=$alphaMismatch; thumbnailFailures=$thumbnailFailures; exitedAt=[DateTime]::UtcNow.ToString('o')} | ConvertTo-Json |
        Set-Content -LiteralPath (Join-Path $report 'exit.json') -Encoding utf8
    if (!(Test-Path -LiteralPath $timeline)) { throw "No playback samples recorded. Inspect $report/app.log" }
    $summary = Measure-PlaybackTimeline -Samples @(Import-Csv -LiteralPath $timeline) -Seconds $Seconds
    $summary | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $report 'timeline.json') -Encoding utf8
    $result = Get-Content -LiteralPath (Join-Path $report 'result.json') -Raw | ConvertFrom-Json
    if ($AvMarkers) {
        Write-Host "Pictures displayed=$($result.embeddedPlayback.displayedPictures) lost=$($result.embeddedPlayback.lostPictures)"
        if (!$probe -or $probe.ExitCode -ne 0 -or $result.embeddedPlayback.playedAudioBuffers -le 0) {
            throw "Audio/video measurement failed. Inspect $report/markers.err"
        }
        & "$PSScriptRoot/measure-av-markers.ps1" -Report $report | Out-Host
    }
    if ($summary.sampleGaps.Count -or $summary.errorSamples.Count -or $summary.unchangedFrameIntervals.Count -or
        ($Fullscreen -and $summary.identityChanges.Count)) {
        throw "Playback timeline check failed. Inspect $report/timeline.json"
    }
    if ($thumbnailResetFailures -or ($thumbnailFailures -and !$thumbnailResets)) {
        throw "Taskbar thumbnail recovery failed. Inspect $report/app.log"
    }
    if ($decodeErrors.Count -gt 0) { throw "Decoder errors detected. Inspect $report/stderr.txt" }
    if ($externalDestroy -or $alphaMismatch) { throw "Window lifecycle or alpha warnings detected. Inspect $report/app.log" }
    # The fullscreen driver deliberately pauses for four seconds every five
    # minutes, in addition to the initial contract checks covered by the margin.
    $pauseAllowance = 20
    if ($Fullscreen) { $pauseAllowance += 4 * [Math]::Floor($Seconds / 300) }
    if ($process.ExitCode -ne 0 -or $result.validationElapsedSeconds -lt $Seconds -or $result.validationQmlWarning -or
        ($Fullscreen -and $Seconds -ge 1920 -and $result.validationFullscreenSamples -lt 1800) -or
        -not $result.videoActive -or $result.embeddedPlayback.displayedPictures -le 0 -or $result.validationPlayingSamples -lt ($Seconds - $pauseAllowance) -or
        @($result.validationChecks.PSObject.Properties | Where-Object { -not $_.Value }).Count -gt 0) { throw 'Real playback validation failed; inspect recorded evidence.' }
    Write-Host 'Playback duration/state checks passed. Visual, audible output and window interactions require separate review.'
}
