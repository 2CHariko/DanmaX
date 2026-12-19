#requires -Version 7.0
param([Parameter(Mandatory)][string] $Current, [string] $Baseline)
. "$PSScriptRoot/common.ps1"
function Read-RendererSamples([string] $Directory) {
    $path = Get-ProjectPath $Directory
    $context = Get-Content -LiteralPath (Join-Path $path 'environment.json') -Raw | ConvertFrom-Json
    if ($context.rounds -lt 3) { throw '每组至少需要三轮采样。' }
    $series = @{}
    $geometry = $null
    foreach ($file in Get-ChildItem -LiteralPath $path -Filter '*.json' -File) {
        if ($file.Name -notmatch '^(image|text|auto)-(\d+)-(\d+)\.json$') { continue }
        $key = "$($Matches[1])-$($Matches[2])"
        $round = [int]$Matches[3]
        if ($round -lt 1 -or $round -gt $context.rounds) { throw "无效轮次 $file" }
        $sample = Get-Content -LiteralPath $file.FullName -Raw | ConvertFrom-Json
        if ($sample.requestedCount -ne [int]$Matches[2]) { throw "样本数量不一致 $file" }
        $size = "$($sample.width)x$($sample.height)@$($sample.dpr)"
        if ($geometry -and $geometry -ne $size) { throw "采样窗口大小或缩放不一致 $file" }
        $geometry = $size
        if (!$series.ContainsKey($key)) { $series[$key] = @{} }
        $series[$key][$round] = $sample
    }
    if (!$series.Count) { throw '未找到渲染样本。' }
    $medians = @{}
    foreach ($key in $series.Keys) {
        $samples = $series[$key]
        if ($samples.Count -ne $context.rounds) { throw "$key 采样轮次不完整。" }
        foreach ($field in 'p95Ms','p99Ms','presentedPerSecond','cpuPercent','textureEstimatedBytes') {
            $values = @($samples.Values | ForEach-Object {
                if ($null -eq $_.$field) { throw "$key 缺少 $field" }
                [double]$_.$field
            } | Sort-Object)
            $middle = [int][Math]::Floor($values.Count / 2)
            $medians["$key/$field"] = ($values[$middle] + $values[$values.Count - 1 - $middle]) / 2
        }
    }
    [pscustomobject]@{ Context=$context; Geometry=$geometry; Medians=$medians }
}
$now = Read-RendererSamples $Current
$prior = if ($Baseline) { Read-RendererSamples $Baseline }
if ($prior) {
    $calendar = if ($now.Context.PSObject.Properties['calendar']) { $now.Context.calendar }
    $previousCalendar = if ($prior.Context.PSObject.Properties['calendar']) { $prior.Context.calendar }
    if ($calendar -ne $previousCalendar) {
        throw '放送表采样条件不匹配。'
    }
    if ($now.Geometry -ne $prior.Geometry) { throw '采样窗口大小或缩放不匹配。' }
    foreach ($field in 'cpu','video','build','qt','seconds','graphics','renderLoop','scaleFactor','fixtureSha256') {
        if (($now.Context.$field | ConvertTo-Json -Compress) -cne ($prior.Context.$field | ConvertTo-Json -Compress)) {
            throw "采样条件不匹配 $field"
        }
    }
    if (Compare-Object @($now.Medians.Keys) @($prior.Medians.Keys)) { throw '对比组不匹配。' }
}
foreach ($key in $now.Medians.Keys | Sort-Object) {
    $value = $now.Medians[$key]
    $before = if ($prior) { $prior.Medians[$key] }
    [pscustomobject]@{
        Metric=$key
        Median=$value
        Baseline=$before
        DeltaPercent=if ($before) { [Math]::Round(100 * ($value - $before) / $before, 2) }
    }
}
