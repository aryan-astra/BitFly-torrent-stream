#pragma once

#include <QFile>
#include <QStringList>
#include <QVariantList>

namespace bitfly {
// Only the plain-text summaries in CHANGELOG.md belong in the Updates view.
// Older engineering notes and links stay in the full document.
inline QVariantList releaseHistory() {
    QFile file(":/CHANGELOG.md");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("Could not open bundled release history");
        return {};
    }
    QVariantList entries;
    QString version, title;
    QStringList changes;
    const auto appendEntry = [&] {
        if (!version.isEmpty() && !title.isEmpty() && !changes.isEmpty())
            entries.append(
                QVariantMap{{"version", version}, {"title", title}, {"changes", changes}});
        changes.clear();
    };
    const auto separator = QStringLiteral(" — ");
    while (!file.atEnd()) {
        const auto line = QString::fromUtf8(file.readLine()).trimmed();
        if (line.startsWith("## ")) {
            appendEntry();
            const auto split = line.indexOf(separator);
            version = split > 3 ? line.mid(3, split - 3).trimmed() : QString{};
            title = split > 3 ? line.mid(split + separator.size()).trimmed() : QString{};
        } else if (line.startsWith("> - ")) {
            changes.append(line.mid(4).trimmed());
        }
    }
    appendEntry();
    return entries;
}
} // namespace bitfly
