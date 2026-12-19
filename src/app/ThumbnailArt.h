#pragma once

#include <QImage>
#include <QString>

namespace bitfly {
QString ownedThumbnailPath(const QString& root, const QString& id);
QString ownedFramePath(const QString& root, const QString& id);
QString ownedPosterPath(const QString& root, const QString& id);
bool writeArtworkImage(const QString& path, const QImage& image);
bool writePoster(const QString& path, const QByteArray& jpeg);
} // namespace bitfly
