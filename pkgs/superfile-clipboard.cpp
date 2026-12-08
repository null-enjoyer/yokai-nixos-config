#include <QClipboard>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QImageReader>
#include <QMimeData>
#include <QMimeDatabase>
#include <QUrl>

#include <memory>

// Sandboxed receivers need the portal to read files outside their sandbox.
static void offerPortalTransfer(QMimeData &data, const QList<QUrl> &urls)
{
    const auto bus = QDBusConnection::sessionBus();
    QDBusInterface portal("org.freedesktop.portal.Documents",
                          "/org/freedesktop/portal/documents",
                          "org.freedesktop.portal.FileTransfer", bus);
    portal.setTimeout(1500);

    QList<QDBusUnixFileDescriptor> descriptors;
    for (const auto &url : urls) {
        QFile file(url.toLocalFile());
        if (!QFileInfo(file).isFile() || !file.open(QIODevice::ReadOnly))
            return;
        descriptors.append(QDBusUnixFileDescriptor(file.handle()));
    }

    qDBusRegisterMetaType<QList<QDBusUnixFileDescriptor>>();
    const QDBusReply<QString> transfer = portal.call(
        "StartTransfer", QVariantMap{{"autostop", false}});
    if (!transfer.isValid())
        return;

    const QString key = transfer.value();
    const QDBusReply<void> added = portal.call(
        "AddFiles", key, QVariant::fromValue(descriptors), QVariantMap{});
    if (added.isValid())
        data.setData("application/vnd.portal.filetransfer", key.toUtf8());
}

int main(int argc, char **argv)
{
    const auto paths = QList<QByteArray>(argv + 1, argv + argc);
    if (paths.isEmpty())
        return 1;

    qputenv("QT_QPA_PLATFORM", "wayland");
    QGuiApplication app(argc, argv);
    auto data = std::make_unique<QMimeData>();
    QList<QUrl> urls;
    for (const auto &path : paths)
        urls.append(QUrl::fromLocalFile(QFile::decodeName(path)));
    data->setUrls(urls);
    offerPortalTransfer(*data, urls);

    // Terminal assistants can read PNG clipboard data for a single image.
    if (urls.size() == 1) {
        const auto path = urls.first().toLocalFile();
        if (QFileInfo(path).isFile() &&
            QMimeDatabase().mimeTypeForFile(path, QMimeDatabase::MatchExtension).name().startsWith("image/")) {
            QImageReader reader(path);
            reader.setAutoTransform(true);
            const auto image = reader.read();
            if (!image.isNull())
                data->setImageData(image);
        }
    }

    auto *clipboard = app.clipboard();
    clipboard->setMimeData(data.release());
    if (!clipboard->ownsClipboard())
        return 1;
    QObject::connect(clipboard, &QClipboard::dataChanged, &app, [&] {
        if (!clipboard->ownsClipboard())
            app.quit();
    });
    return app.exec();
}
