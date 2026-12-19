#include "ThumbnailArt.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QSaveFile>

namespace bitfly {
static QString artworkPath(const QString& root, const QString& id, const QString& suffix) {
    const auto name = QCryptographicHash::hash(id.toUtf8(), QCryptographicHash::Sha256).toHex();
    return QDir(root).filePath("thumbnails/" + QString::fromLatin1(name) + suffix);
}
QString ownedThumbnailPath(const QString& root, const QString& id) {
    return artworkPath(root, id, ".png");
}
QString ownedFramePath(const QString& root, const QString& id) {
    return artworkPath(root, id, ".frame.png");
}
QString ownedPosterPath(const QString& root, const QString& id) {
    return artworkPath(root, id, ".poster.jpg");
}
bool writeArtworkImage(const QString& path, const QImage& image) {
    if (image.isNull() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && image.save(&file, "PNG") && file.commit();
}
bool writePoster(const QString& path, const QByteArray& jpeg) {
    if (jpeg.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(jpeg) == jpeg.size() && file.commit();
}
} // namespace bitfly
