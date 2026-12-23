#requires -Version 7.0
# Offline audit of the vendored sources and rendered icons. Does not download.
$root = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$directory = Join-Path $root 'resources/fluent'
$manifest = Get-Content -LiteralPath (Join-Path $directory 'manifest.json') -Raw | ConvertFrom-Json
$files = @(@($manifest.assets) + @($manifest.derivedAssets) | ForEach-Object { $_.file })
if (@($files | Sort-Object -Unique).Count -ne $files.Count -or @($files | Where-Object { $_ -notmatch '^[a-z0-9-]+\.svg$' }).Count) {
    throw 'Fluent manifest must contain unique SVG filenames.'
}
$actual = @(Get-ChildItem -LiteralPath $directory -Filter '*.svg' -File | ForEach-Object { $_.Name })
if (Compare-Object ($files | Sort-Object) ($actual | Sort-Object)) { throw 'Fluent SVG files do not match the manifest.' }
foreach ($asset in @($manifest.assets) + @($manifest.derivedAssets)) {
    $path = [IO.Path]::GetFullPath((Join-Path $directory $asset.file))
    if (-not $path.StartsWith($directory + [IO.Path]::DirectorySeparatorChar, [StringComparison]::OrdinalIgnoreCase)) {
        throw 'Icon manifest path escaped resources/fluent.'
    }
    if (-not (Test-Path -LiteralPath $path) -or (Get-FileHash -LiteralPath $path).Hash.ToLowerInvariant() -ne $asset.sha256) {
        throw "Fluent icon hash mismatch: $($asset.file)"
    }
}
# Check literal Ui.icon arguments (including conditional branches) and navigation model keys.
$qml = Get-ChildItem -LiteralPath (Join-Path $root 'qml') -Recurse -Filter '*.qml' -File
$icons = foreach ($source in $qml) {
    $body = (Get-Content -Raw -LiteralPath $source.FullName) -replace '(?m)^\s*//.*$', ''
    foreach ($call in [regex]::Matches($body, 'Ui\.icon\(([^)]*)\)|\bicon:\s*("[a-z0-9-]+")')) {
        foreach ($key in [regex]::Matches($call.Value, '"([a-z0-9-]+)"')) {
            $key.Groups[1].Value + '.svg'
        }
    }
}
$unused = $manifest.assets.file | Where-Object { $_ -cnotin $icons }
$missing = $icons | Where-Object { $_ -cnotin $manifest.assets.file }
if ($unused -or $missing) { throw "Unused SVGs [$unused]. Missing SVGs [$missing]." }
foreach ($asset in $manifest.assets) {
    $dark = $asset.file.Replace('.svg', '-dark.svg')
    if ($dark -cnotin $manifest.derivedAssets.file) { throw "Missing dark variant: $dark" }
}
Write-Host "Verified $(@($manifest.assets).Count) official SVG sources and $(@($manifest.derivedAssets).Count) derived SVG resources ($($manifest.commit))."
