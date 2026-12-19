#requires -Version 7.0
param([ValidateSet('h264','hevc','vp9','av1','delay')][string[]] $Cases = @('h264','hevc','vp9','av1','delay'),
      [switch] $ProbeOnly)
. "$PSScriptRoot/common.ps1"
Invoke-ProjectEnvironment {
    $ffmpeg = Get-ProjectPath '.tools/av-fixture/ffmpeg.exe'
    $folder = Get-ProjectPath 'out/validation/av-fixtures'
    New-Item -ItemType Directory -Force $folder | Out-Null
    $tools = Initialize-Toolchain
    Invoke-Checked (Join-Path $env:VCToolsInstallDir 'bin/Hostx64/x64/cl.exe') @(
        '/nologo','/std:c++20','/EHsc','/O2',"/Fo$folder/probe.obj","/Fe$folder/probe.exe",
        'tests/scripts/AvMarkerProbe.cpp','ole32.lib','user32.lib','uuid.lib','ksuser.lib')
    if ($ProbeOnly) { return }
    foreach ($case in $Cases) {
        $extension = if ($case -eq 'vp9') { 'webm' } else { 'mp4' }
        $file = Join-Path $folder "$case.$extension"
        if (Test-Path -LiteralPath $file) { throw "Fixture exists: $file" }
        $codec = switch ($case) {
            'hevc' { '-c:v libx265 -preset ultrafast -x265-params pools=4:log-level=error -tag:v hvc1 -c:a aac' }
            'vp9'  { '-c:v libvpx-vp9 -deadline realtime -cpu-used 7 -row-mt 1 -b:v 1200k -c:a libopus' }
            'av1'  { '-c:v libsvtav1 -preset 12 -svtav1-params lp=4 -c:a aac' }
            default { '-c:v libx264 -preset ultrafast -c:a aac' }
        }
        # Nine green frames and a quiet 1200 Hz tone at odd seconds, with
        # a separate positive control whose tone starts 200 ms later.
        $video = "testsrc2=s=320x180:r=30:d=96,pad=1280:720:0:0:0x181d29,drawbox=x=360:y=150:w=560:h=420:color=lime:t=fill:enable='between(mod(n,60),30,38)'"
        $start = if ($case -eq 'delay') { 57600 } else { 48000 }
        $audio = "aevalsrc='0.04*sin(2*PI*1200*t)*between(mod(n,96000),$start,$($start+4799))':s=48000:d=96"
        Invoke-Checked $ffmpeg (@('-hide_banner','-loglevel','error','-nostdin','-n','-f','lavfi','-i',$video,
            '-f','lavfi','-i',$audio,'-threads','4','-pix_fmt','yuv420p','-g','60') + ($codec -split ' ') + @($file))
    }
}
