#pragma once
#include <QDir>
#include <QScopeGuard>
#include <windows.h>
#include <shobjidl.h>
#include <propkey.h>
#include <wrl/client.h>

namespace VideoCachePolicy {
// HEVC frame reordering needs more headroom on the tested D3D11 path.
// Keep the short queue for other or unknown formats to limit stop-time errors.
inline int forCompression(const QString& compression) {
    return compression.compare(QStringLiteral("{43564548-0000-0010-8000-00AA00389B71}"),
                               Qt::CaseInsensitive) == 0 ? 200 : 100;
}

// Run once per open on the playback worker. Do not probe network paths.
inline int localFileCacheMs(const QString& path) {
    const auto file = QDir::toNativeSeparators(path);
    if (file.size() < 3 || file[1] != ':' || file[2] != '\\') return 100;
    const auto root = file.left(3).toStdWString();
    if (GetDriveTypeW(root.c_str()) != DRIVE_FIXED) return 100;
    const auto hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (FAILED(hr) && hr != RPC_E_CHANGED_MODE) return 100;
    const auto cleanup = qScopeGuard([hr] { if (SUCCEEDED(hr)) CoUninitialize(); });
    Microsoft::WRL::ComPtr<IPropertyStore> properties;
    if (FAILED(SHGetPropertyStoreFromParsingName(file.toStdWString().c_str(), nullptr,
            GPS_HANDLERPROPERTIESONLY, IID_PPV_ARGS(&properties)))) return 100;
    PROPVARIANT value{};
    const auto clear = qScopeGuard([&] { PropVariantClear(&value); });
    if (FAILED(properties->GetValue(PKEY_Video_Compression, &value)) || value.vt != VT_LPWSTR)
        return 100;
    return forCompression(QString::fromWCharArray(value.pwszVal));
}
}
