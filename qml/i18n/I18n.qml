pragma Singleton
import QtQuick

QtObject {
    id: root

    // 当前语言标识，预留后续多语言切换能力
    property string language: "zh_CN"

    // 格式化函数：替换模板中的 %1, %2, %3...
    function format(template, ...args) {
        if (!template) return ""
        let result = String(template)
        for (let i = 0; i < args.length; ++i) {
            result = result.split("%" + (i + 1)).join(String(args[i]))
        }
        return result
    }

    // 拼接含英文/中文名称的短语，仅在 ASCII 与中文边界补单空格，不在中文标点旁加空格
    function joinName(prefix, name, suffix) {
        const text = String(name || "")
        const p = String(prefix || "")
        const s = String(suffix || "")
        if (!text) return p + s
        const startsAscii = /^[A-Za-z0-9]/.test(text)
        const endsAscii = /[A-Za-z0-9]$/.test(text)
        const pNoSpace = !p || /[\s，。：；（）「」“”·/]$/.test(p)
        const sNoSpace = !s || /^[\s，。：；（）「」“”·/]/.test(s)
        const left = p ? (p + (startsAscii && !pNoSpace ? " " : "")) : ""
        const right = s ? ((endsAscii && !sNoSpace ? " " : "") + s) : ""
        return left + text + right
    }

    // 通用词汇、对话框与无障碍文本
    readonly property var common: ({
        cancel: "取消",
        close: "关闭",
        save: "保存",
        retrySave: "重试保存",
        backupAndSave: "备份并保存当前设置",
        refresh: "刷新",
        loading: "加载中…",
        errorPrefix: "错误：",
        pageScrollBarAccessible: "页面滚动条",
        scrollUp: "向上滚动",
        scrollDown: "向下滚动",
        scrollLeft: "向左滚动",
        scrollRight: "向右滚动",
        railScrollBarAccessible: "番剧横向列表滚动条",
        optionsScrollBarAccessible: "选项列表滚动条",
        disclosureExpanded: "已展开",
        disclosureCollapsed: "已收起",
        disclosureCollapsePrefix: "收起：",
        disclosureExpandPrefix: "展开：",
        xmlFileFilter: "弹幕 XML (*.xml)",
        videoFileFilter: "视频 (*.mp4 *.mkv *.avi *.mov *.wmv *.flv *.webm *.m4v *.ts *.m2ts)"
    })

    // 窗口框架与标题栏
    readonly property var window: ({
        minimize: "最小化",
        maximize: "最大化",
        restore: "向下还原",
        close: "关闭",
        back: "返回",
        backAccessible: "返回浏览页面"
    })

    // 导航与顶层框架
    readonly property var nav: ({
        appTitle: "DanmaX",
        home: "首页",
        play: "播放",
        media: "媒体库",
        logs: "日志",
        settings: "设置",
        about: "关于"
    })

    // 首页流媒体媒体库
    readonly property var home: ({
        title: "首页",
        allTags: "标签",
        expandTags: "展开",
        collapseTags: "收起",
        description: "浏览放送周历，查找番剧并匹配剧集弹幕。",
        heroWatchNow: "搜索弹幕",
        heroDetails: "番剧详情",
        heroRatingFormat: "★ %1",
        airingToday: "今日放送",
        weeklyCalendar: "追番周历",
        continueWatching: "最近缓存",
        topRated: "热门高分",
        noSummary: "暂无剧情简介",
        noEpisodes: "暂无剧集列表",
        episodesCountFormat: "共 %1 话",
        episodeRange: "剧集范围",
        episodeRangeFormat: "%1 ～ %2",
        previousEpisodeRange: "上一组剧集",
        nextEpisodeRange: "下一组剧集",
        episodeLoadDanmaku: "载入第 %1 话弹幕",
        ratingPrefix: "评分：",
        weekdays: ["周一", "周二", "周三", "周四", "周五", "周六", "周日"],
        emptyCalendar: "暂无排期数据，请检查网络连接或重试",
        emptyTopRated: "暂无高分番剧数据，请检查网络连接或重试",
        refreshSchedule: "刷新周历",
        loadingCalendar: "正在同步番剧放送表…",
        updatingCache: "正在更新本地缓存…",
        searchPlaceholder: "搜索番剧",
        searchAccessible: "搜索番剧元信息",
        searchResultsTitle: "“%1”的搜索结果",
        searchLoading: "正在搜索番剧…",
        searchEmpty: "没有找到匹配的番剧，请尝试中文名或原名。",
        searchCount: "找到 %1 项番剧",
        searchRetry: "重试",
        searchLimit: "仅显示最相关的前 20 项，请细化搜索词以查找更多番剧。",
        searchDanmakuTitle: "匹配弹幕",
        railScrollLeft: "向左滚动",
        railScrollRight: "向右滚动",
        cachedBadge: "已缓存",
        episodesSectionTitle: "剧集选集",
        summarySectionTitle: "剧情简介",
        ratingCountFormat: "%1 人评分",
        episodeNumberFormat: "第 %1 话",
        singleEpisodeTip: "点击分集直接载入弹幕"
    })

    // 播放页
    readonly property var player: ({
        title: "播放",
        description: "查看当前播放内容、弹幕状态与控制选项。",
        viewportAccessible: "视频画面",
        sourcePrefix: "弹幕来源 · ",
        danmakuCountFormat: "弹幕 %1 条",
        preparingStandalone: "正在准备独立弹幕…",
        openVideo: "打开视频",
        openStandalone: "独立播放弹幕 XML",
        retryRestore: "重试恢复",
        continueHere: "按当前位置继续",
        cancelOpen: "取消打开"
    })

    // 媒体库页
    readonly property var media: ({
        title: "媒体库",
        description: "打开本地视频并自动匹配弹幕，或从最近播放继续观看。",
        recentSection: "最近播放",
        recentEmptyTitle: "尚无最近播放",
        recentEmptyDesc: "点击上方按钮或直接将本地视频拖入窗口，即可开始播放并自动匹配弹幕。",
        missingFilePrefix: "文件不存在 · ",
        resumeBtn: "继续观看",
        replayBtn: "从头播放",
        playBtn: "播放",
        removeBtn: "移除",
        removeAccessibleFormat: "从最近播放移除 %1"
    })

    // 底部播放控制条
    readonly property var nowPlaying: ({
        positionAccessibleFormat: "播放位置 %1",
        durationAccessibleFormat: "总时长 %1",
        seekAccessible: "播放进度",
        seekReadOnlyAccessible: "播放进度，只读",
        seekUnsupportedTooltip: "当前播放方式暂不支持拖动定位",
        titleAccessibleFormat: "当前播放 %1，转到播放页",
        seekBack: "快退 10 秒",
        seekForward: "快进 30 秒",
        play: "播放",
        pause: "暂停",
        replay: "重新播放",
        danmakuMenuBtn: "弹幕",
        playerMenuBtn: "播放器",
        fullscreen: "全屏",
        exitFullscreen: "退出全屏",
        fullscreenTooltipFormat: "%1（F11）",
        moreMenuBtn: "更多",
        currentSourceFormat: "当前来源 · %1",
        noSource: "未选择弹幕",
        showDanmaku: "显示弹幕",
        loadXml: "载入弹幕 XML",
        replaceXml: "更换弹幕 XML",
        searchDanmaku: "搜索弹幕",
        selectCached: "选择缓存弹幕",
        retryMatching: "重新匹配弹幕",
        unloadDanmaku: "卸载弹幕",
        currentPlayer: "当前播放器",
        playerSettings: "播放器设置",
        openVideo: "打开视频",
        openStandalone: "独立播放弹幕 XML",
        endEmbedded: "结束内置播放",
        endOwnedPlayer: "结束播放并关闭播放器",
        endStandalone: "结束独立弹幕播放",
        endSession: "结束本次播放"
    })

    // 打开视频与拖放反馈
    readonly property var videoOpen: ({
        openWithPrefix: "使用",
        openWithSuffix: "打开视频",
        defaultDesc: "拖入本地视频，打开播放器并自动匹配弹幕。",
        openBtn: "打开视频",
        openAccessiblePrefix: "选择视频并使用",
        openAccessibleSuffix: "播放",
        chooseVideoTitle: "选择视频",
        choosePlayerPrefix: "选择",
        choosePlayerSuffix: "，随后继续打开视频",
        dropTitle: "松开以播放视频",
        dropSyncPrefix: "使用",
        dropSyncSuffix: "打开并自动匹配弹幕",
        dropOpenOnlySuffix: "打开视频（不同步弹幕）"
    })

    // 外部播放器与预设管理
    readonly property var externalPlayer: ({
        sectionTitle: "播放器",
        rowTitle: "播放器配置",
        summaryFormat: "预设 %1 个 · 默认 %2 · %3",
        syncModeLabel: "打开后同步弹幕",
        openOnlyLabel: "仅打开视频",
        manageBtn: "管理播放器",
        dialogTitle: "管理播放器",
        dialogDesc: "选择默认播放器；外部播放器需指定程序路径，修改在保存后对下一次打开生效。",
        scrollBarAccessible: "播放器列表滚动条",
        x64Suffix: " · x64",
        defaultRadio: "默认",
        setDefaultPrefix: "将",
        setDefaultSuffix: "设为默认播放器",
        presetRulePrefix: "使用预设启动规则 · ",
        pathPlaceholder: "输入路径、自动发现或选择程序",
        pathAccessibleSuffix: "程序路径",
        chooseProgramBtn: "选择程序",
        discoverBtn: "自动发现",
        candidatesAccessible: "发现的播放器安装路径",
        useCandidateBtn: "使用此路径",
        chooseDialogTitle: "选择播放器程序",
        exeFilterFallback: "播放器 (*.exe)"
    })

    // 手动匹配与弹幕来源弹窗
    readonly property var matching: ({
        manualSearchTitle: "搜索弹幕",
        recoveryTitle: "手动匹配弹幕",
        cancelBtn: "取消本次匹配",
        scrollBarAccessible: "手动匹配内容滚动条",
        mediaInfoLabel: "当前播放文件名 / 媒体标题",
        copyFileNameBtn: "复制完整文件名",
        copiedBtn: "已复制",
        fileNameAccessible: "当前播放文件名，可选择并复制",
        onlineCardTitle: "在线匹配弹幕",
        onlineManualDesc: "搜索并确认番剧与剧集后载入",
        onlineRecoveryDesc: "输入番剧名称搜索并选集载入",
        confirmLoadBtn: "确认并载入弹幕",
        localXmlTitle: "使用本地 XML 弹幕",
        localXmlDesc: "已有本地弹幕文件时，可直接选择并载入。",
        chooseLocalXmlBtn: "选择本地 XML",
        footerHint: "提示：仅当本次操作自动暂停了播放器，完成或取消时才会恢复播放；取消后下一集仍会自动识别。",
        standaloneSearchTitle: "为独立弹幕选择来源",
        standaloneSearchScrollAccessible: "独立弹幕搜索内容滚动条",
        loadStandaloneBtn: "载入独立弹幕",
        cachedDialogTitle: "选择缓存弹幕",
        cachedDialogScrollAccessible: "缓存弹幕选择内容滚动条"
    })

    // 在线弹幕子面板
    readonly property var online: ({
        noServerConfigured: "请先配置兼容弹弹play 协议的在线弹幕服务。",
        openSettingsBtn: "打开在线服务设置",
        activeServerPrefix: "当前服务：",
        searchPlaceholder: "输入番剧名称",
        searchAccessible: "番剧搜索关键词",
        clearKeyword: "清空关键词",
        searchBtn: "搜索",
        animeLabel: "番剧",
        animePlaceholder: "选择搜索结果中的番剧",
        animeAccessible: "番剧搜索结果",
        episodeLabel: "剧集",
        episodePlaceholder: "选择剧集",
        episodeAccessible: "番剧剧集",
        loadCachedBtn: "载入缓存",
        downloadAndLoadBtn: "下载并载入",
        redownloadBtn: "重新下载",
        cancelBtn: "取消",
        progressAccessible: "在线弹幕操作进度",
        statusPrefix: "在线状态：",
        errorPrefix: "在线错误："
    })

    // 缓存弹幕子面板
    readonly property var cache: ({
        filterPlaceholder: "筛选已缓存番剧或剧集",
        filterAccessible: "缓存筛选",
        refreshBtn: "刷新",
        scanningHint: "正在读取缓存列表…",
        emptyMatched: "没有匹配的缓存",
        emptyHint: "还没有在线弹幕缓存，下载剧集后会显示在这里。",
        scrollBarAccessible: "缓存列表滚动条",
        unknownServer: "未知来源",
        entryCountFormat: "共 %1 项缓存",
        itemCountFormat: "%1 条弹幕",
        invalidHint: "缓存不可载入",
        loadBtn: "载入",
        loadAccessibleFormat: "载入 %1 %2",
        deleteBtn: "删除",
        deleteAccessibleFormat: "删除缓存 %1 %2",
        cancelBtn: "取消",
        errorPrefix: "缓存错误：",
        deleteDialogTitle: "删除这条弹幕缓存？",
        deleteDialogContentSuffix: "\n已载入的弹幕仍可继续播放。"
    })

    // 字体选择器组件
    readonly property var fontSelector: ({
        accessibleName: "弹幕字体",
        accessibleDesc: "选择系统字体，或输入名称并按 Enter 确认。",
        notFoundHint: "系统列表中未找到此名称；可能使用字体别名或回退字体。"
    })

    // 日志页
    readonly property var logs: ({
        title: "日志",
        levelLabel: "日志级别",
        filterAccessible: "日志过滤",
        filterAll: "全部",
        exportBtn: "导出全部",
        clearBtn: "清空全部",
        statsFormat: "共 %1 条 · 当前筛选 %2 条 · 最多保留 1000 条",
        emptyAll: "暂无日志",
        emptyFiltered: "当前筛选无结果",
        scrollBarAccessible: "日志滚动条",
        exportDialogTitle: "导出全部日志",
        exportFilter: "文本文件 (*.txt)"
    })

    // 番剧元信息缓存设置
    readonly property var metadataCache: ({
        title: "番剧元信息缓存",
        jsonTitle: "日历、详情、分集与搜索",
        coverTitle: "番剧封面",
        usage: "已使用 %1 MiB，上限 %2 MiB",
        clear: "清空元信息缓存",
        clearBtn: "清空",
        clearing: "正在清空缓存…",
        cleared: "元信息缓存已清空，下次访问时重新获取。",
        description: "自动淘汰较久未使用的内容；清空后可重新获取番剧信息。"
    })

    // 设置页
    readonly property var settings: ({
        title: "设置",
        description: "修改后即时生效并保存。",

        // 外观
        appearanceSection: "应用外观",
        homeSection: "首页内容",
        homeShowChineseAnimeTitle: "首页显示国漫",
        homeShowChineseAnimeDesc: "在首页推荐、追番周历和热门高分中显示国漫；搜索和最近缓存不受影响。",
        themeTitle: "应用主题",
        themeOptions: ["跟随系统", "浅色", "深色"],
        themeAccessible: "应用主题",
        backdropTitle: "窗口材质",
        backdropDefaultDesc: "使用 Mica 云母背景，系统不支持或受限时自动使用纯色。",
        backdropAccessible: "窗口材质 Mica",

        // 样式
        styleSection: "弹幕样式",
        fontFamilyTitle: "弹幕字体",
        fontFamilyDesc: "选择或输入字体名称；缺失字符自动回退。",
        fontSizeTitle: "字号",
        fontSizeDesc: "小字和大字按弹幕文件中的比例缩放。",
        fontSizeAccessible: "弹幕字号",
        strokeWidthTitle: "描边宽度",
        strokeWidthAccessible: "描边宽度",
        opacityTitle: "不透明度（%）",
        opacityAccessible: "弹幕不透明度百分比",
        chineseConversionTitle: "繁简转换",
        chineseConversionDesc: "自动将弹幕文本转换为指定形式，修改后即时生效。",
        chineseConversionOptions: ["保留原样", "转为简体", "转为繁体"],
        chineseConversionAccessible: "弹幕繁简转换",

        // 播放
        playbackSection: "弹幕播放",
        speedTitle: "滚动速度（逻辑像素/秒）",
        speedAccessible: "滚动速度（逻辑像素/秒）",
        maxActiveTitle: "最大在屏弹幕",
        maxActiveAccessible: "最大在屏弹幕",
        maxTracksTitle: "最大轨道数",
        maxTracksAccessible: "最大轨道数",
        fixedSecondsTitle: "固定弹幕时长（秒）",
        fixedSecondsAccessible: "固定弹幕时长",
        lineSpacingTitle: "轨道额外行距（%）",
        lineSpacingAccessible: "轨道额外行距",
        overlapTitle: "允许弹幕重叠",
        overlapDesc: "优先使用空闲轨道；轨道已满时，开启则允许重叠，关闭则丢弃新弹幕。",
        overlapAccessible: "允许弹幕重叠",

        // 同步与窗口
        syncSection: "同步与窗口",
        timeOffsetTitle: "时间偏移（秒）",
        timeOffsetDesc: "相对当前视频调整弹幕时间：正值提前显示，负值延后显示（步进 0.1 秒）。",
        timeOffsetAccessible: "时间偏移（秒）",
        screenTitle: "显示器",
        screenAccessible: "弹幕显示器",
        onTopTitle: "窗口置顶",
        onTopOptions: ["不置顶", "置顶"],
        onTopAccessible: "窗口置顶",
        foregroundOnlyTitle: "仅播放器在前台时显示",
        foregroundOnlyDesc: "仅在当前由 DanmaX 启动的播放器处于前台时显示弹幕；若无法识别前台窗口，请关闭此项。",
        foregroundOnlyAccessible: "仅播放器在前台时显示",

        // 在线弹幕
        onlineSection: "在线弹幕",
        onlineServersTitle: "在线弹幕服务器",
        onlineServersDescFormat: "已配置 %1 个服务地址（首选：%2）",
        onlineServersEmptyDesc: "未配置在线弹幕服务地址",
        manageServersBtn: "管理服务",
        serverDialogTitle: "管理在线弹幕服务器",
        onlineDesc: "按列表顺序依次尝试，失败或无结果时自动回退；各服务须共享弹弹play 番剧与剧集 ID。",
        serverPlaceholder: "https://服务器地址/路径前缀",
        serverAccessibleFormat: "在线弹幕服务地址 %1",
        moveUpAccessibleFormat: "上移服务 %1",
        moveDownAccessibleFormat: "下移服务 %1",
        removeAccessibleFormat: "删除服务 %1",
        serverEmptyIssue: "地址不能为空；不需要此项时请删除。",
        serverInvalidProtocolIssue: "协议无效，必须以 http:// 或 https:// 开头。",
        serverInvalidHostIssue: "地址格式无效，请勿包含查询参数（?）、锚点（#）、空格或 @ 符号。",
        serverDuplicateIssue: "该服务地址与列表中其他项重复。",
        serverSaveIssue: "地址保存失败，请检查配置错误提示。",
        addServerBtn: "添加服务地址",
        onlineBottomHint: "已下载的弹幕缓存长期保留，可在底部“弹幕”菜单中离线载入或删除；本版本不提供在线账号登录。",
        serverEmptyPlaceholderTitle: "未配置任何在线弹幕服务器",
        serverEmptyPlaceholderDesc: "点击下方按钮添加在线弹幕服务地址",

        // 文字缓存
        cacheSection: "文字缓存",
        budgetModeTitle: "预算模式",
        budgetModeDesc: "自动按当前弹幕需求增长，持续低负载后收缩；手动则使用固定预算。",
        budgetModeOptions: ["自动", "手动"],
        budgetModeAccessible: "文字缓存预算模式",
        limitTitleAuto: "容量上限（MiB）",
        limitTitleManual: "固定预算（MiB）",
        limitDesc: "仅限制文字图片缓存，不提前分配；超出上限的弹幕仍以文字正常显示。",
        budgetMiBAccessible: "文字缓存容量 MiB",

        // 诊断
        diagnosticsSection: "诊断",
        debugTitle: "显示调试信息",
        debugAccessible: "显示调试信息",
        debugPosTitle: "调试信息位置",
        debugPosOptions: ["左上", "右上", "左下", "右下"],
        debugPosAccessible: "调试信息位置",
        logLevelTitle: "日志级别",
        logLevelOptions: ["DEBUG", "INFO", "WARNING", "ERROR"],
        logLevelAccessible: "日志级别",
        logToFileTitle: "写入日志文件",
        logToFileDesc: "单文件上限 2 MiB，保留一份轮转备份。",
        logToFileAccessible: "写入日志文件",

        // 重置
        resetSection: "重置",
        resetBtn: "恢复默认",
        resetDefaultsBtn: "恢复默认设置",
        resetDefaultsDesc: "将所有选项还原为初始预设值，已下载的弹幕与本地文件不会删除。",
        resetDialogTitle: "恢复默认设置？",
        resetDialogContent: "将覆盖当前所有设置项，已下载的弹幕与本地文件不会删除。"
    })

    // 覆盖层 HUD 监控指标
    readonly property var overlay: ({
        positionFormat: "%1 s",
        activeDanmakuFormat: "在屏 %1 / 丢弃 %2",
        frequencyFormat: "呈现 %1 Hz / 更新 %2 Hz",
        intervalFormat: "更新间隔 P95 %1 ms",
        memoryFormat: "内存 %1 MiB",
        textureBudgetFormat: "图片 %1 / 预算 %2 MiB",
        fallbackFormat: "回退 %1 / 容量 %2"
    })

    // 顶部快捷悬浮工具栏
    readonly property var toolbar: ({
        toggleDanmaku: "切换弹幕显示",
        danmakuShown: "弹幕已开启",
        danmakuHidden: "弹幕已隐藏",
        offsetDec: "延后弹幕 0.5 秒",
        offsetInc: "提前弹幕 0.5 秒",
        pausePlayback: "暂停",
        resumePlayback: "继续播放",
        replayPlayback: "重新播放",
        seekBack: "快退 5 秒",
        seekForward: "快进 5 秒",
        seekTitle: "播放进度",
        offsetReset: "重置偏移",
        opacityTitle: "弹幕不透明度",
        fontSizeTitle: "弹幕字号",
        fontSizeValueAccessibleFormat: "当前字号 %1 px",
        fontSizeDec: "减小字号",
        fontSizeInc: "增大字号",
        clearActive: "一键清屏",
        toggleDebug: "切换调试信息",
        openMainWindow: "打开主窗口",
        pinToolbar: "固定工具栏常驻",
        unpinToolbar: "取消固定（自动隐藏）"
    })

    // 关于页
    readonly property var about: ({
        title: "关于",
        appDescription: "Windows 桌面本地视频弹幕覆盖工具",
        versionFormat: "版本 %1",
        feedbackSection: "反馈",
        reportBugTitle: "报告错误",
        reportBugDesc: "向开发者提交程序缺陷与运行异常",
        suggestFeatureTitle: "建议功能",
        suggestFeatureDesc: "提出新功能设想或交互改进建议",
        discussionsTitle: "讨论区",
        discussionsDesc: "与其他用户交流使用心得与弹幕配置",
        otherLinksSection: "其他链接",
        githubRepo: "GitHub 仓库",
        faq: "常见问题",
        contributionGuide: "贡献指南",
        license: "许可协议",
        openLinkAccessible: "打开链接 %1"
    })
}
