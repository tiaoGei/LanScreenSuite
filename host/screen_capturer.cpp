#include "screen_capturer.h"
#include <QBuffer>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QProcess>
#include <QStandardPaths>
#include <QUuid>

namespace {

QByteArray runScreencaptureToJpeg(const QStringList& extraArgs, int jpegQuality, int maxWidth) {
    const QString tempDir = QStandardPaths::writableLocation(QStandardPaths::TempLocation);
    const QString tempPath = QDir(tempDir).filePath(
        QStringLiteral("lanscreensuite_%1.jpg").arg(QUuid::createUuid().toString(QUuid::Id128)));

    const int clampedQuality = qBound(25, jpegQuality, 85);

    QStringList args;
    args << QStringLiteral("-x")
         << QStringLiteral("-t")
         << QStringLiteral("jpg");
    args << extraArgs;
    args << tempPath;

    QProcess proc;
    proc.start(QStringLiteral("/usr/sbin/screencapture"), args);
    if (!proc.waitForFinished(1000) || proc.exitStatus() != QProcess::NormalExit || proc.exitCode() != 0) {
        QFile::remove(tempPath);
        return {};
    }

    QImage img(tempPath, "JPG");
    QFile::remove(tempPath);
    if (img.isNull()) {
        return {};
    }

    if (maxWidth > 0 && img.width() > maxWidth) {
        img = img.scaledToWidth(maxWidth, Qt::FastTransformation);
    }

    QByteArray out;
    QBuffer buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    img.save(&buffer, "JPG", clampedQuality);
    return out;
}

} // namespace

QByteArray ScreenCapturer::captureMainScreenJpeg(int jpegQuality, int maxWidth) const {
    return runScreencaptureToJpeg({QStringLiteral("-m")}, jpegQuality, maxWidth);
}

QByteArray ScreenCapturer::captureWindowJpeg(quint32 windowId, int jpegQuality, int maxWidth) const {
    if (windowId == 0) {
        return {};
    }
    return runScreencaptureToJpeg({QStringLiteral("-l"), QString::number(windowId)}, jpegQuality, maxWidth);
}