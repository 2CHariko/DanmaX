#requires -Version 7.0
# 仅在新建的验证目录中预置放送表，避免首页同时加载不同数量的封面。
function Initialize-BenchmarkCalendar([string] $Cache) {
    $dir = Join-Path $Cache 'metadata/json'
    if (Test-Path -LiteralPath $dir) { throw "基准缓存目录必须为空 $dir" }
    New-Item -ItemType Directory -Path $dir -Force | Out-Null
    $key = 'https://api.bgm.tv|0|'
    $digest = [Security.Cryptography.SHA256]::HashData([Text.Encoding]::UTF8.GetBytes($key))
    $file = [Convert]::ToHexString($digest).ToLowerInvariant() + '.json'
    $now = [DateTime]::UtcNow.ToString('yyyy-MM-ddTHH:mm:ss.fffZ')
    $week = foreach ($day in 1..7) { @{weekday=@{id=$day}; items=@()} }
    @{version=1; key=$key; cover=$false; fetchedAt=$now; lastUsed=$now; payload=$week} |
        ConvertTo-Json -Depth 6 -Compress | Set-Content -LiteralPath (Join-Path $dir $file) -Encoding utf8
}

function Assert-BenchmarkCalendar([string] $Cache) {
    $files = @(Get-ChildItem -LiteralPath (Join-Path $Cache 'metadata') -Recurse -File)
    if ($files.Count -ne 1) { throw "验证时出现额外元数据文件 $Cache" }
    $record = Get-Content -Raw -LiteralPath $files[0].FullName | ConvertFrom-Json
    if ($record.key -ne 'https://api.bgm.tv|0|' -or $record.payload.Count -ne 7 -or
        @($record.payload | Where-Object { $_.items.Count -ne 0 }).Count) {
        throw "验证时放送表已变化 $Cache"
    }
}
