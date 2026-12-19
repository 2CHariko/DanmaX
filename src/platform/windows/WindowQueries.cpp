#include "platform/windows/WindowQueries.h"
#include "platform/windows/PlayerProcessIdentity.h"
#include <windows.h>
#include <psapi.h>
#include <algorithm>
#include <chrono>
#include <thread>

bool WindowQueries::targetForeground(const QString& id) {
    const auto foreground = GetForegroundWindow();
    DWORD pid = 0;
    GetWindowThreadProcessId(foreground, &pid);
    if (pid == GetCurrentProcessId())
        return true;
    return windowMatchesSession(reinterpret_cast<quintptr>(foreground), id);
}
bool WindowQueries::windowMatchesSession(quintptr handle, const QString& id) {
    if (!handle || id.isEmpty())
        return false;
    return (id.startsWith("danmax-vlc:") || id.startsWith("danmax-potplayer:"))
        && PlayerProcessIdentity::matchesWindow(handle, id);
}
bool WindowQueries::playerWindowForeground(const QString& id) {
    return windowMatchesSession(reinterpret_cast<quintptr>(GetForegroundWindow()), id);
}
QString WindowQueries::playerScreenName(const QString& id) {
    HMONITOR monitor{};
    if (const auto window = GetForegroundWindow(); windowMatchesSession(reinterpret_cast<quintptr>(window), id)) {
        monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
    } else {
        // Prefer a verified foreground window. In the background use a screen
        // only if the instance's visible top-level windows agree on it.
        struct Scan { const QString& id; HMONITOR monitor{}; bool ambiguous{}; } scan{id};
        EnumWindows([](HWND window, LPARAM context) -> BOOL {
            auto& scan = *reinterpret_cast<Scan*>(context);
            if (!IsWindowVisible(window) || IsIconic(window) || GetWindow(window, GW_OWNER) ||
                !windowMatchesSession(reinterpret_cast<quintptr>(window), scan.id)) return TRUE;
            const auto screen = MonitorFromWindow(window, MONITOR_DEFAULTTONULL);
            if (screen && scan.monitor && screen != scan.monitor) { scan.ambiguous = true; return FALSE; }
            if (screen) scan.monitor = screen;
            return TRUE;
        }, reinterpret_cast<LPARAM>(&scan));
        if (!scan.ambiguous) monitor = scan.monitor;
    }
    MONITORINFOEXW info{}; info.cbSize = sizeof(info);
    if (!monitor || !GetMonitorInfoW(monitor, &info)) return {};
    return QString::fromWCharArray(info.szDevice);
}
QVariantMap WindowQueries::processMetrics() {
    PROCESS_MEMORY_COUNTERS mem{};
    GetProcessMemoryInfo(GetCurrentProcess(), &mem, sizeof(mem));
    FILETIME created{}, exited{}, kernel{}, user{};
    GetProcessTimes(GetCurrentProcess(), &created, &exited, &kernel, &user);
    auto value = [](FILETIME t) {
        return (static_cast<unsigned long long>(t.dwHighDateTime) << 32) | t.dwLowDateTime;
    };
    const auto cpu = value(kernel) + value(user);
    static auto previous = cpu;
    static auto stamp = std::chrono::steady_clock::now();
    const auto now = std::chrono::steady_clock::now();
    const double seconds = std::chrono::duration<double>(now - stamp).count();
    const double percent = seconds > 0 ? (cpu - previous) * 1e-7 / seconds * 100 /
                                             std::max(1u, std::thread::hardware_concurrency())
                                       : 0;
    previous = cpu;
    stamp = now;
    return {{"memoryMiB", static_cast<double>(mem.WorkingSetSize) / 1048576}, {"cpuPercent", percent}};
}

bool WindowQueries::windowOrOwnerForeground(quintptr handle) {
    const auto main = reinterpret_cast<HWND>(handle);
    if (!main || !IsWindow(main)) return false;
    auto foreground = GetForegroundWindow();
    if (foreground) foreground = GetAncestor(foreground, GA_ROOT);
    // Native file dialogs may have no corresponding QWindow. Follow HWND owners.
    for (int depth = 0; foreground && depth < 64; ++depth) {
        if (foreground == main) return true;
        foreground = GetWindow(foreground, GW_OWNER);
    }
    return false;
}

QVariantMap WindowQueries::windowMetrics(quintptr handle) {
    const auto hwnd = reinterpret_cast<HWND>(handle);
    const auto style = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
    return {{"nativeTransparentInput", bool(style & WS_EX_TRANSPARENT)},
            {"nativeNoActivate", bool(style & WS_EX_NOACTIVATE)},
            {"nativeTopmost", bool(style & WS_EX_TOPMOST)},
            {"overlayHasFocus", GetForegroundWindow() == hwnd}};
}
