#pragma once

#include <QQuickWindow>

#ifdef Q_OS_WIN
#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <qt_windows.h>

#include <dwmapi.h>

namespace bitfly {
class WindowCaption final : public QObject {
  public:
    explicit WindowCaption(QQuickWindow* window) : window(window) {
        if (QGuiApplication::platformName() != "windows")
            return;
        window->installEventFilter(this);
        connect(window, &QQuickWindow::colorChanged, this, &WindowCaption::update);
        update();
    }

  private:
    QQuickWindow* const window;

    bool eventFilter(QObject*, QEvent* event) override {
        if (event->type() == QEvent::ThemeChange ||
            (event->type() == QEvent::PlatformSurface &&
             static_cast<QPlatformSurfaceEvent*>(event)->surfaceEventType() ==
                 QPlatformSurfaceEvent::SurfaceCreated))
            update();
        return false;
    }

    void update() {
        if (!window->handle())
            return;
        const auto hwnd = reinterpret_cast<HWND>(window->winId());
        HIGHCONTRASTW contrast{};
        contrast.cbSize = sizeof(contrast);
        const bool custom =
            SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) &&
            !(contrast.dwFlags & HCF_HIGHCONTRASTON);
        const QColor color = window->color();
        const BOOL dark = custom && qGray(color.rgb()) < 128;

        // The bundled MinGW headers predate these DWM attributes. Older Windows
        // versions can accept dark mode even when explicit caption colors fail.
        constexpr DWORD immersiveDarkMode = 20, captionColor = 35, textColor = 36;
        constexpr COLORREF systemDefault = 0xffffffff;
        DwmSetWindowAttribute(hwnd, immersiveDarkMode, &dark, sizeof(dark));
        const COLORREF caption =
            custom ? RGB(color.red(), color.green(), color.blue()) : systemDefault;
        if (SUCCEEDED(DwmSetWindowAttribute(hwnd, captionColor, &caption, sizeof(caption)))) {
            const COLORREF text = !custom ? systemDefault
                                  : dark  ? RGB(255, 255, 255)
                                          : RGB(0, 0, 0);
            DwmSetWindowAttribute(hwnd, textColor, &text, sizeof(text));
        }
    }
};
} // namespace bitfly
#endif
