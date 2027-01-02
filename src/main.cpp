/*
 * SPDX-FileCopyrightText: (C) 2014 Vishesh Handa <vhanda@kde.org>
 * SPDX-FileCopyrightText: (C) 2017 Atul Sharma <atulsharma406@gmail.com>
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 */

#include <QQmlApplicationEngine>
#include <QQmlComponent>
#include <QQmlContext>

#include <QDBusConnectionInterface>
#include <QDebug>
#include <QDir>
#include <QMutex>
#include <QStandardPaths>
#include <QThread>
#include <QTimer>

#include <KAboutData>
#include <KCrash>
#include <KDBusService>
#include <KLocalizedQmlContext>
#include <KLocalizedString>
#include <KWindowSystem>

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QImageReader>
#include <QQuickStyle>
#include <QQuickView>

#include <iostream>

#include <exiv2/exiv2.hpp>

#include "checkerboardimageprovider.h"
#include "faces/faceindexer.h"
#include "faces/faceimageprovider.h"
#include "colorschemer.h"
#include "filemenumanager.h"
#include "filesystemtracker.h"
#include "galleryopenmodel.h"
#include "galleryplacesmodel.h"
#include "imagestorage.h"
#include "kokoconfig.h"
#include "library.h"
#include "pictureprovider.h"
#include "processor.h"
#include "version.h"

#ifndef Q_OS_ANDROID
#include <KConfigGroup>
#include <KSharedConfig>
#include <KWindowConfig>
#include <QQuickWindow>
#else
#include <QtAndroid>
#endif

using namespace Qt::StringLiterals;

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    // Several threads read pictures, which Exiv2 allows only with a lock
    static QRecursiveMutex xmpMutex;
    Exiv2::XmpParser::initialize(
        [](void *mutex, bool lock) {
            lock ? static_cast<QRecursiveMutex *>(mutex)->lock() : static_cast<QRecursiveMutex *>(mutex)->unlock();
        },
        &xmpMutex);

    // Raise Qt's default 256 MB limit so large images can be opened
    QImageReader::setAllocationLimit(2048);

#ifndef Q_OS_ANDROID
    // Default to org.kde.desktop style unless the user forces another style
    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")) {
        QQuickStyle::setStyle(QStringLiteral("org.kde.desktop"));
    }
#endif
    KLocalizedString::setApplicationDomain("koko");

    KAboutData aboutData(QStringLiteral("koko"),
                         xi18nc("@title", "<application>Gallery</application>"),
                         QStringLiteral(KOKO_VERSION_STRING),
                         xi18nc("@title", "Gallery shows your pictures and videos, based on KDE Koko."),
                         KAboutLicense::LGPL,
                         xi18nc("@info:credit", "(c) 2013-%1 KDE Contributors", QString::number(QDate::currentDate().year())),
                         QString(),
                         QStringLiteral("https://apps.kde.org/koko"));

    aboutData.setOrganizationDomain(QByteArray("kde.org"));
    aboutData.setProductName(QByteArray("koko"));

    aboutData.addAuthor(xi18nc("@info:credit", "Vishesh Handa"), xi18nc("@info:credit", "Developer"), "vhanda@kde.org");

    aboutData.addAuthor(xi18nc("@info:credit", "Atul Sharma"), xi18nc("@info:credit", "Developer"), "atulsharma406@gmail.com");

    aboutData.addAuthor(xi18nc("@info:credit", "Marco Martin"), xi18nc("@info:credit", "Developer"), "mart@kde.org");

    aboutData.addAuthor(xi18nc("@info:credit", "Nicolas Fella"), xi18nc("@info:credit", "Developer"), "nicolas.fella@gmx.de");

    aboutData.addAuthor(xi18nc("@info:credit", "Carl Schwan"),
                        xi18nc("@info:credit", "Developer"),
                        "carl@carlschwan.eu",
                        QStringLiteral("https://carlschwan.eu"),
                        QUrl(QStringLiteral("https://carlschwan.eu/avatar.png")));

    aboutData.addAuthor(xi18nc("@info:credit", "Mikel Johnson"), xi18nc("@info:credit", "Developer"), "mikel5764@gmail.com");

    aboutData.addAuthor(i18nc("@info:credit", "Oliver Beard"), i18nc("@info:credit", "Developer"), QStringLiteral("olib141@outlook.com"));

    aboutData.setProgramLogo(QIcon::fromTheme(QStringLiteral("koko-gallery")));
    KAboutData::setApplicationData(aboutData);
#ifdef KOKO_DBUS_DOMAIN
    // Matches koko-gallery.desktop, so the task manager shows its name and icon
    QGuiApplication::setDesktopFileName(QStringLiteral("koko-gallery"));
#endif
    KCrash::initialize();

    ColorSchemer colorScheme;

    QCommandLineParser parser;
    parser.addOption(QCommandLineOption("reset", i18n("Reset the database")));
    parser.addPositionalArgument("image", i18n("path of image you want to open"));

    aboutData.setupCommandLine(&parser);
    parser.process(app);
    aboutData.processCommandLine(&parser);

    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("koko-gallery")));

    if (parser.isSet("reset") || ImageStorage::shouldReset()) {
        ImageStorage::reset();
    }

#ifdef KOKO_DBUS_DOMAIN
    // Keep a side-by-side install from handing its windows to another installed Koko
    QCoreApplication::setOrganizationDomain(QStringLiteral(KOKO_DBUS_DOMAIN));
#endif
    KDBusService service(KDBusService::Multiple);

    const QUrl currentDirPath = QUrl::fromLocalFile(QDir::currentPath().append('/'));

    QList<QUrl> directoryUrls;
    for (const auto &path : parser.positionalArguments()) {
        directoryUrls << QUrl::fromUserInput(path, QDir::currentPath(), QUrl::AssumeLocalFile);
    }

#ifdef Q_OS_ANDROID
    QtAndroid::requestPermissionsSync({"android.permission.WRITE_EXTERNAL_STORAGE"});
#endif

    FileSystemTracker tracker;
    QThread trackerThread;
    tracker.moveToThread(&trackerThread);

    ImageStorage::instance();
    Koko::Processor processor;
    QObject::connect(&tracker, &FileSystemTracker::imageAdded, &processor, &Koko::Processor::addFile);
    QObject::connect(&tracker, &FileSystemTracker::imageRemoved, &processor, &Koko::Processor::removeFile);
    QObject::connect(&tracker, &FileSystemTracker::initialScanComplete, &processor, &Koko::Processor::initialScanCompleted);
    QObject::connect(&tracker, &FileSystemTracker::scanStarted, &processor, &Koko::Processor::scanStarted);

    // Look for faces only once indexing is quiet, so the two do not compete
    const auto scanFaces = [&processor] {
        if (processor.idle()) {
            FaceIndexer::instance()->start();
        }
    };
    QObject::connect(ImageStorage::instance(), &ImageStorage::storageModified, &processor, scanFaces);
    QObject::connect(&tracker, &FileSystemTracker::initialScanComplete, &processor, scanFaces);

    const auto sessionBusInterface = QDBusConnection::sessionBus().interface();
#ifdef KOKO_DBUS_DOMAIN
    const QString trackerServiceName = QStringLiteral("org.kde.koko.gallery.FileSystemTracker");
#else
    const QString trackerServiceName = QStringLiteral("org.kde.koko.FileSystemTracker");
#endif
    const auto updateLibrary = [&tracker] {
        const QStringList roots = Library::roots();
        const QStringList removed = Config::self()->removedFolders();
        const QStringList images = ImageStorage::instance()->readImages();
        const QSet<QString> stored(images.cbegin(), images.cend());
        QMetaObject::invokeMethod(&tracker, [&tracker, roots, removed, stored] {
            tracker.setLibrary(roots, removed, stored);
        });
    };

    // Only permit one instance of the tracker per all instances of the application
    QObject::connect(sessionBusInterface,
                     &QDBusConnectionInterface::serviceRegistered,
                     &app,
                     [&trackerServiceName, &tracker, &trackerThread, updateLibrary](const QString &service) {
                         if (service == trackerServiceName) {
                             QObject::connect(&trackerThread, &QThread::started, &tracker, &FileSystemTracker::setupDb);
                             trackerThread.start();

                             updateLibrary();

                             qInfo() << "FileSystemTracker: Now tracking";
                         }
                     });

    // Only the instance that runs the tracker rescans
    const auto rescan = [&trackerThread, updateLibrary] {
        if (trackerThread.isRunning()) {
            updateLibrary();
        }
    };
    QObject::connect(Config::self(), &Config::AddedFoldersChanged, &app, rescan);
    QObject::connect(Config::self(), &Config::RemovedFoldersChanged, &app, rescan);

    sessionBusInterface->registerService(trackerServiceName, QDBusConnectionInterface::ServiceQueueOptions::QueueService);

    QQmlApplicationEngine engine;
    KLocalization::setupLocalizedContext(&engine);
    engine.addImageProvider("checkerboard", new CheckerboardImageProvider);
    engine.addImageProvider(QStringLiteral("faces"), new FaceImageProvider);
    engine.addImageProvider(QStringLiteral("picture"), new PictureProvider);

    const auto openModel = engine.singletonInstance<GalleryOpenModel *>("org.kde.koko", "GalleryOpenModel");
    openModel->updateOpenItems(directoryUrls);

    QObject::connect(&service,
                     &KDBusService::activateRequested,
                     openModel,
                     [openModel, &parser, &engine](const QStringList &arguments, const QString &workingDirectory) {
                         QUrl currentDirPath = QUrl::fromLocalFile(workingDirectory);

                         parser.parse(arguments);

                         QList<QUrl> directoryUrls;
                         for (const auto &path : parser.positionalArguments()) {
                             directoryUrls << QUrl::fromUserInput(path, QDir::currentPath(), QUrl::AssumeLocalFile);
                         }

                         openModel->updateOpenItems(directoryUrls);

                         const auto rootObjects = engine.rootObjects();
                         for (auto obj : rootObjects) {
                             auto window = qobject_cast<QQuickWindow *>(obj);
                             if (window) {
                                 KWindowSystem::updateStartupId(window);
                                 KWindowSystem::activateWindow(window);
                                 return;
                             }
                         }
                     });

    engine.rootContext()->setContextProperty("kokoProcessor", &processor);

    // we want different main files on desktop or mobile
    // very small difference as they as they are subclasses of the same thing
    engine.loadFromModule(u"org.kde.koko"_s, u"Main"_s);

    // Have the map's markers ready before it is opened
    QTimer::singleShot(2000, &app, [] {
        GeoPhotoIndex::instance();
    });

    // Closing the window must end the app. Background jobs such as thumbnail previews hold
    // Qt's quit lock, which otherwise keeps the process running with no window.
    QObject::connect(&app, &QGuiApplication::lastWindowClosed, &app, &QCoreApplication::quit, Qt::QueuedConnection);

    int rt = app.exec();

    // Stop whatever is still running; the next start picks up where this one left off
    FaceIndexer::instance()->cancel();
    tracker.cancel();
    trackerThread.quit();
    trackerThread.wait();
    processor.stop();

    return rt;
}
