#pragma once

#include <QStringList>
#include <optional>

namespace bitfly {

// Consume this option separately so opening a file or magnet still works on a software retry.
inline std::optional<QString> takeRendererOption(QStringList& args) {
    const auto index = args.indexOf("--renderer");
    if (index < 0)
        return QStringLiteral("auto");
    const auto value = args.value(index + 1);
    if (args.lastIndexOf("--renderer") != index ||
        (value != "auto" && value != "software" && value != "d3d11"))
        return std::nullopt;
    args.remove(index, 2);
    return value;
}

struct RendererChoice {
    bool accelerated;
    QString reason;
};

struct RendererEnvironment {
    bool windows;
    bool softwareRequested;
    quint64 totalMiB;
    quint64 availableMiB;
};

// Run the potentially expensive hardware check only after excluding low-memory and
// software-only environments. The diagnostic override bypasses the memory heuristic only.
inline RendererChoice chooseRenderer(const QString& option, RendererEnvironment env,
                                     auto&& createDevice) {
    if (option == "software")
        return {false, "requested-software"};
    if (!env.windows)
        return {false, "unsupported-platform"};
    if (env.softwareRequested)
        return {false, "qt-software"};
    if (option == "auto" && (env.totalMiB <= 4096 || env.availableMiB < 768))
        return {false, "low-memory"};
    if (!createDevice())
        return {false, "d3d11-unavailable"};
    return {true, option == "auto" ? "hardware" : "requested-d3d11"};
}
} // namespace bitfly
