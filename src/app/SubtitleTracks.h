#pragma once
#include <QJsonObject>
#include <QString>

namespace bitfly {
bool validSubtitleFile(const QString& filePath);
QString localSubtitlePath(const QString& videoPath, const QString& language = {});
bool hasEmbeddedSubtitle(const QString& videoPath);
bool hasSubtitleTrack(const QJsonObject& vlcStatus);
} // namespace bitfly
