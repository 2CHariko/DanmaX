#requires -Version 7.0
param(
    [Parameter(Mandatory)][string]$Executable,
    [int[]]$Counts = @(10000,100000,500000),
    [ValidateRange(1,30)][int]$Seconds = 6
)
. "$PSScriptRoot/common.ps1"
. "$PSScriptRoot/benchmark-fixture.ps1"
Invoke-ProjectEnvironment {
    $exe = Get-ProjectPath $Executable
    $root = Get-ProjectPath "out/validation/load-$(Get-Date -Format yyyyMMdd-HHmmss-fff)"
    $hash = (Get-FileHash -LiteralPath $exe).Hash
    New-Item -ItemType Directory -Path $root | Out-Null
    foreach ($count in $Counts) {
        if ($count -le 0) { throw '条数必须为正整数' }
        $file = Join-Path $root "$count.xml"
        $writer = [IO.StreamWriter]::new($file)
        try {
            $writer.WriteLine('<i>')
            for ($i=0; $i -lt $count; ++$i) {
                $writer.WriteLine("<d p=""$i,1,25,16777215,0,0,u,$i"">加载测试 $i</d>")
            }
            $writer.WriteLine('</i>')
        } finally { $writer.Dispose() }
        Initialize-BenchmarkCalendar "$root/cache-$count"
        $report = Join-Path $root "$count.json"
        $info = [Diagnostics.ProcessStartInfo]::new($exe)
        $info.UseShellExecute = $false
        $info.WindowStyle = 'Hidden'
        $info.Environment['QT_QPA_PLATFORM'] = 'offscreen'
        $info.Environment['QT_QUICK_BACKEND'] = 'software'
        foreach ($arg in @('--smoke-test','--file',$file,'--seconds',"$Seconds",'--report',$report,
                           '--data-dir',"$root/data-$count",'--cache-dir',"$root/cache-$count")) {
            $info.ArgumentList.Add($arg)
        }
        $process = [Diagnostics.Process]::Start($info)
        [long]$peak = 0
        try {
            while (!$process.WaitForExit(25)) {
                $process.Refresh()
                $peak = [Math]::Max($peak,$process.PrivateMemorySize64)
            }
            if ($process.ExitCode -ne 0 -or (Get-Content $report -Raw | ConvertFrom-Json).requestedCount -ne $count) {
                throw "加载验证失败，查看 $report"
            }
        } finally { $process.Dispose() }
        Assert-BenchmarkCalendar "$root/cache-$count"
        $row = [pscustomobject]@{
            Count=$count
            PeakPrivateMiB=[Math]::Round($peak/1MB,2)
            Report=$report
            Calendar="empty-v1"
            Seconds=$Seconds
            ExecutableSha256=$hash
        }
        $row | Export-Csv "$root/summary.csv" -Append -NoTypeInformation
        $row
    }
}
