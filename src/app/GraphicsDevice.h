#pragma once

#include "Renderer.h"
#include <QGuiApplication>
#include <QQuickWindow>

#ifdef Q_OS_WIN
#include <qt_windows.h>

#include <d3d11.h>
#include <wrl/client.h>
#endif

namespace bitfly {

inline bool supportsD3D11() {
#ifdef Q_OS_WIN
    // Asking for only the feature level lets Qt own and recreate the real device.
    D3D_FEATURE_LEVEL level{};
    return SUCCEEDED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                       D3D11_SDK_VERSION, nullptr, &level, nullptr)) &&
           level >= D3D_FEATURE_LEVEL_11_0;
#else
    return false;
#endif
}

inline RendererChoice initializeGraphics(const QString& option) {
    RendererEnvironment env{};
#ifdef Q_OS_WIN
    env.windows = QGuiApplication::platformName() == "windows";
    env.softwareRequested = qgetenv("QT_QUICK_BACKEND") == "software" ||
                            qgetenv("QMLSCENE_DEVICE") == "software" ||
                            qEnvironmentVariableIntValue("QSG_RHI_PREFER_SOFTWARE_RENDERER") != 0;
    MEMORYSTATUSEX memory{};
    memory.dwLength = sizeof(memory);
    if (GlobalMemoryStatusEx(&memory)) {
        env.totalMiB = memory.ullTotalPhys >> 20;
        env.availableMiB = memory.ullAvailPhys >> 20;
    }
#endif
    const auto choice = chooseRenderer(option, env, supportsD3D11);
    QQuickWindow::setGraphicsApi(choice.accelerated ? QSGRendererInterface::Direct3D11
                                                    : QSGRendererInterface::Software);
    return choice;
}

// Only call on Qt's render thread. A driver failure can silently select WARP even
// when the requested graphics API and the hardware feature check both say D3D11.
inline bool usingHardwareAdapter(QQuickWindow* window) {
#ifdef Q_OS_WIN
    using Microsoft::WRL::ComPtr;
    auto* renderer = window->rendererInterface();
    if (renderer->graphicsApi() != QSGRendererInterface::Direct3D11)
        return false;
    auto* device = static_cast<ID3D11Device*>(
        renderer->getResource(window, QSGRendererInterface::DeviceResource));
    ComPtr<IDXGIDevice> dxgi;
    ComPtr<IDXGIAdapter> adapter;
    ComPtr<IDXGIAdapter1> adapter1;
    DXGI_ADAPTER_DESC1 desc{};
    return device && device->GetFeatureLevel() >= D3D_FEATURE_LEVEL_11_0 &&
           SUCCEEDED(device->QueryInterface(IID_PPV_ARGS(&dxgi))) &&
           SUCCEEDED(dxgi->GetAdapter(&adapter)) && SUCCEEDED(adapter.As(&adapter1)) &&
           SUCCEEDED(adapter1->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE);
#else
    Q_UNUSED(window)
    return false;
#endif
}
} // namespace bitfly
