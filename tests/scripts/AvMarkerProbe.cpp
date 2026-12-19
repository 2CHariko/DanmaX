// Offline Windows validation only. Keep timestamps, never raw audio or pixels.
#include <windows.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
#include <ksmedia.h>
#include <wrl/client.h>
#include <d3d11.h>
#include <windows.graphics.capture.interop.h>
#include <windows.graphics.directx.direct3d11.interop.h>
#include <winrt/Windows.Foundation.h>
#include <winrt/Windows.Graphics.Capture.h>
#include <winrt/Windows.Graphics.DirectX.Direct3D11.h>
#include <dwmapi.h>
#pragma comment(lib, "dwmapi")
#pragma comment(lib, "d3d11")
#pragma comment(lib, "windowsapp")
#include <cmath>
#include <cstdio>
#include <cstdlib>

using Microsoft::WRL::ComPtr;
static void check(HRESULT hr) {
    if (FAILED(hr)) throw hr;
}
static void mark(const char* kind, double time, double span) {
    std::printf("%s,%.3f,%.3f\n", kind, time, span);
    std::fflush(stdout);
}
static bool owned(HWND video, DWORD pid) {
    DWORD owner = 0;
    return GetWindowThreadProcessId(video, &owner) && owner == pid;
}
static void measure(HWND video, DWORD pid, HANDLE process) {
    namespace cap = winrt::Windows::Graphics::Capture;
    namespace dx = winrt::Windows::Graphics::DirectX;
    const auto host = GetAncestor(video, GA_ROOT);
    if (!owned(host, pid)) throw E_ACCESSDENIED;
    auto factory = winrt::get_activation_factory<cap::GraphicsCaptureItem, IGraphicsCaptureItemInterop>();
    cap::GraphicsCaptureItem item{nullptr};
    check(factory->CreateForWindow(host, winrt::guid_of<cap::GraphicsCaptureItem>(), winrt::put_abi(item)));
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> context;
    check(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                            nullptr, 0, D3D11_SDK_VERSION, &gpu, nullptr, &context));
    ComPtr<IDXGIDevice> adapter;
    check(gpu.As(&adapter));
    winrt::com_ptr<IInspectable> inspectable;
    check(CreateDirect3D11DeviceFromDXGIDevice(adapter.Get(), inspectable.put()));
    auto direct = inspectable.as<dx::Direct3D11::IDirect3DDevice>();
    auto size = item.Size();
    const auto pixelFormat = dx::DirectXPixelFormat::B8G8R8A8UIntNormalized;
    auto pool = cap::Direct3D11CaptureFramePool::CreateFreeThreaded(direct, pixelFormat, 2, size);
    auto session = pool.CreateCaptureSession(item);
    session.IsCursorCaptureEnabled(false);
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width = desc.Height = desc.ArraySize = desc.MipLevels = desc.SampleDesc.Count = 1;
    desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
    desc.Usage = D3D11_USAGE_STAGING;
    desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    ComPtr<ID3D11Texture2D> pixel;
    check(gpu->CreateTexture2D(&desc, nullptr, &pixel));
    session.StartCapture();
    ComPtr<IMMDeviceEnumerator> devices;
    ComPtr<IMMDevice> device;
    ComPtr<IAudioClient> client;
    ComPtr<IAudioCaptureClient> capture;
    check(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&devices)));
    check(devices->GetDefaultAudioEndpoint(eRender, eMultimedia, &device));
    check(device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, &client));
    WAVEFORMATEX* format{};
    check(client->GetMixFormat(&format));
    const unsigned rate = format->nSamplesPerSec, channels = format->nChannels;
    const bool floating = format->wBitsPerSample == 32 && (format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT ||
        (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
         reinterpret_cast<WAVEFORMATEXTENSIBLE*>(format)->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT));
    const auto init = client->Initialize(AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_LOOPBACK,
                                         1000000, 0, format, nullptr);
    CoTaskMemFree(format);
    check(init);
    if (!floating) throw AUDCLNT_E_UNSUPPORTED_FORMAT;
    check(client->GetService(IID_PPV_ARGS(&capture)));
    check(client->Start());
    std::puts("event,ms,span");
    double previous = 0, lastAudio = -1000;
    bool green = false, primed = false;
    const double omega = 2 * 3.141592653589793 * 1200 / rate;
    while (WaitForSingleObject(process, 0) == WAIT_TIMEOUT && owned(video, pid)) {
        UINT32 available{};
        check(capture->GetNextPacketSize(&available));
        while (available) {
            BYTE* data{};
            DWORD flags{};
            UINT64 stamp{};
            UINT32 frames{};
            check(capture->GetBuffer(&data, &frames, &flags, nullptr, &stamp));
            if (!(flags & (AUDCLNT_BUFFERFLAGS_SILENT | AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR)) && frames) {
                const auto* samples = reinterpret_cast<const float*>(data);
                double re = 0, im = 0, energy = 0;
                for (unsigned i = 0; i < frames; ++i) {
                    const double x = samples[i * channels];
                    re += x * std::cos(omega * i);
                    im += x * std::sin(omega * i);
                    energy += x * x;
                }
                if (energy > 1e-10 * frames && 2 * (re*re + im*im) > 0.55 * energy * frames) {
                    const double t = stamp / 10000.0;
                    if (t - lastAudio > 350) mark("audio", t, 1000.0 * frames / rate);
                    lastAudio = t;
                }
            }
            check(capture->ReleaseBuffer(frames));
            check(capture->GetNextPacketSize(&available));
        }
        RECT r{}, bounds{};
        auto frame = pool.TryGetNextFrame();
        if (frame && IsWindowVisible(video) && GetWindowRect(video, &r) &&
            SUCCEEDED(DwmGetWindowAttribute(host, DWMWA_EXTENDED_FRAME_BOUNDS, &bounds, sizeof(bounds)))) {
            if (frame.ContentSize() != size) {
                size = frame.ContentSize();
                frame.Close();
                if (size.Width > 0 && size.Height > 0) pool.Recreate(direct, pixelFormat, 2, size);
                primed = false;
                continue;
            }
            const UINT x = (r.left + r.right)/2 - bounds.left, y = (r.top + r.bottom)/2 - bounds.top;
            if (x >= size.Width || y >= size.Height) continue;
            ComPtr<ID3D11Texture2D> image;
            auto access = frame.Surface().as<Windows::Graphics::DirectX::Direct3D11::IDirect3DDxgiInterfaceAccess>();
            check(access->GetInterface(IID_PPV_ARGS(&image)));
            D3D11_BOX box{x,y,0,x+1,y+1,1};
            context->CopySubresourceRegion(pixel.Get(),0,0,0,0,image.Get(),0,&box);
            D3D11_MAPPED_SUBRESOURCE read{};
            check(context->Map(pixel.Get(),0,D3D11_MAP_READ,0,&read));
            const BYTE* rgb = static_cast<BYTE*>(read.pData);
            const bool on = rgb[1] > 165 && rgb[2] < 90 && rgb[0] < 90;
            context->Unmap(pixel.Get(),0);
            const double t = frame.SystemRelativeTime().count() / 10000.0;
            if (primed && on && !green) mark("video", t, t - previous);
            primed = true;
            green = on;
            previous = t;
        } else if (frame) primed = false;
        Sleep(3);
    }
    check(client->Stop());
}
int main(int argc, char** argv) {
    if (argc != 3) return 2;
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    const auto pid = static_cast<DWORD>(std::strtoul(argv[1], nullptr, 10));
    const auto video = reinterpret_cast<HWND>(std::strtoull(argv[2], nullptr, 10));
    HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, pid);
    if (!process || !owned(video, pid)) return 3;
    try {
        winrt::init_apartment();
        measure(video, pid, process);
        winrt::uninit_apartment();
    } catch (const winrt::hresult_error& error) {
        std::fprintf(stderr, "Capture 0x%08lx\n", static_cast<unsigned long>(error.code().value));
        return 5;
    } catch (HRESULT hr) {
        std::fprintf(stderr, "Probe 0x%08lx\n", static_cast<unsigned long>(hr));
        return 4;
    }
    CloseHandle(process);
}
