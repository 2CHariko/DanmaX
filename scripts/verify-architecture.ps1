#requires -Version 7.0
$ErrorActionPreference = 'Stop'
$root = [IO.Path]::GetFullPath("$PSScriptRoot/../src")
$violations = foreach ($file in Get-ChildItem -LiteralPath $root -Recurse -File | Where-Object Extension -in '.h','.cpp') {
    $name = [IO.Path]::GetRelativePath($root,$file.FullName).Replace('\','/')
    $lineNumber = 0
    foreach ($line in [IO.File]::ReadLines($file.FullName)) {
        $lineNumber++
        if ($line -match '^\s*#\s*include\s*[<"]([^>"]+)') {
            $header = $Matches[1].Replace('\','/')
            $denied = switch -Regex ($name) {
                '^core/' { $header -cnotmatch '^(core/|[a-z][a-z0-9_]*$)' -or $header -cmatch '^(Q[A-Z]|windows\.h)' }
                '^infrastructure/(AnimeMetadataParser|MetadataEnvelope)\.' {
                    $header -match '^(QNetwork|QFile|QDir|QQuick|QQml|infrastructure/(AnimeMetadataService|MetadataCache|CoverCache))'
                }
                '^platform/windows/(WindowQueries|WindowLayerController|PlaybackPresentationController)\.' {
                    $header -eq 'platform/windows/MediaMonitor.h'
                }
                '^renderer/' { $header -match '^(application|infrastructure|platform|presentation|app)/' }
                '^(infrastructure|platform)/' { $header -match '^(application|renderer|presentation|app)/' }
                '^application/(?!AppController)' { $header -match '^(application/AppController\.h|presentation/|renderer/|QQuick|QQml)' }
                '^presentation/' { $header -match '^(application/AppController\.h|app/)' }
                '^application/AppController\.' {
                    $header -match '^(QQuickWindow|QSaveFile|QJsonDocument|QNetwork|application/playback/MediaConnection\.h|core/MediaTimeline\.h|renderer/RenderSettingsController\.h)'
                }
                '^(application/DanmakuLibrary|infrastructure/AnimeMetadataService)\.' {
                    $header -match '^QNetwork(AccessManager|Request|Reply)'
                }
            }
            if ($denied -contains $true) { "$name($lineNumber) 禁止依赖 $header" }
        }
        if ($name -match '^application/(MediaSession|DanmakuSession|NowPlayingModel|AppController)\.h$' -and
            $line -match 'friend\s+class\s+(MediaSession|DanmakuSession|NowPlayingModel|AppController)\b|\bAppController\s*\*') {
            "$name($lineNumber) 会话或模型直接依赖控制器私有状态"
        }
    }
}
if ($violations) { throw ($violations -join [Environment]::NewLine) }
Write-Host '核心、渲染、平台依赖及会话访问边界检查通过。'
