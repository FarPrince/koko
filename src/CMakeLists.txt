# SPDX-FileCopyrightText: 2014 Vishesh Handa <vhanda@kde.org>
# SPDX-FileCopyrightText: 2019 Nicolas Fella <nicolas.fella@gmx.de>
# SPDX-FileCopyrightText: 2021 Carl Schwan <carl@carlschwan.eu>
# SPDX-License-Identifier: LGPL-2.1-or-later

add_subdirectory(settings)
add_subdirectory(models)

add_subdirectory(thumbnails)
add_subdirectory(editor)

qt_add_library(koko_static STATIC
    exiv2extractor.cpp
    filesystemimagefetcher.cpp
    reversegeocoder.cpp
    filesystemtracker.cpp
    processor.cpp
    committimer.cpp
    imageprocessorrunnable.cpp
    vectorimage.cpp
    controller.cpp
    kdtree.cpp
    filemenumanager.cpp
    filedroparea.cpp
    dirmodelutils.cpp
    notificationmanager.cpp
    fileinfo.cpp
    displaycolorspace.cpp
    navigationactions.cpp
    navigationactions.h
    contactnames.h
    contactnames.cpp
    pictureprovider.h
    pictureprovider.cpp
    videolength.h
    videolength.cpp
    maptiles.h
    maptiles.cpp
    tilemap.h
    tilemap.cpp
    vectormap.cpp
    streetmap.cpp
    devicepixelratiohelper.cpp
    checkerboardimageprovider.cpp
    printerhelper.cpp
    filedialoghelper.cpp
    resizehelper.cpp
    cutfilehelper.cpp
    faces/facedetector.h
    faces/opencvfacedetector.h
    faces/facestorage.h
    faces/faceindexer.h
    faces/faceimageprovider.h
    faces/facemodels.h
    faces/facedetector.cpp
    faces/opencvfacedetector.cpp
    faces/facestorage.cpp
    faces/faceindexer.cpp
    faces/faceimageprovider.cpp
    faces/facemodels.cpp
)

# The offline map, installed with the app
target_compile_definitions(koko_static PRIVATE KOKO_WORLD_MAP="${KDE_INSTALL_FULL_DATADIR}/koko/world.pmtiles")
install(FILES ${CMAKE_SOURCE_DIR}/data/world.pmtiles DESTINATION ${KDE_INSTALL_DATADIR}/koko)

# The generated QML type registrations include these headers by file name
target_include_directories(koko_static PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/faces)

# Optional: names from the address books as suggestions for people
if(KPim6Akonadi_FOUND AND KF6Contacts_FOUND)
    target_compile_definitions(koko_static PRIVATE KOKO_HAVE_AKONADI)
    target_link_libraries(koko_static PUBLIC KPim6::AkonadiCore KF6::Contacts)
endif()

find_package(OpenCV QUIET COMPONENTS core imgproc objdetect dnn)
if(OpenCV_FOUND)
    target_compile_definitions(koko_static PUBLIC KOKO_HAVE_OPENCV)
    target_include_directories(koko_static PRIVATE ${OpenCV_INCLUDE_DIRS})
    target_link_libraries(koko_static PUBLIC ${OpenCV_LIBS})
endif()

target_link_libraries(koko_static PUBLIC
    photos_models_static
    photos_thumbnails_static
    photos_settings_static
    Qt::Widgets
    Qt::Core
    Qt::Svg
    Qt::QuickControls2
    KF6::CoreAddons
    KF6::Crash
    KF6::KIOFileWidgets
    KF6::KIOWidgets
    KF6::DBusAddons
    KF6::FileMetaData
    KF6::I18n
    KF6::I18nQml
    KF6::Notifications
    KF6::KirigamiActionCollection
    KF6::GuiAddons
    LibExiv2::LibExiv2
    ZLIB::ZLIB
    KQuickImageEditor
    Qt::Network
)

if(Qt6PrintSupport_FOUND)
    target_compile_definitions(koko_static PUBLIC HAVE_PRINTSUPPORT)
    target_link_libraries(koko_static PUBLIC Qt::PrintSupport)
endif()

ecm_add_qml_module(koko_static
    URI "org.kde.koko"
    GENERATE_PLUGIN_SOURCE
    OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/src/org/kde/koko
    IMPORTS
        org.kde.photos.settings
        org.kde.photos.models
        org.kde.photos.thumbnails
    DEPENDENCIES
        QtCore
        QtQml
        QtQuick
)

ecm_target_qml_sources(koko_static SOURCES
    qml/gallery/GalleryPage.qml
    qml/gallery/PictureGrid.qml
    qml/gallery/ZoomSlider.qml
    qml/gallery/VideoDuration.qml
    qml/gallery/PicturesPage.qml
    qml/gallery/GalleryDelegate.qml
    qml/gallery/GalleryInlineStatusBar.qml
    qml/gallery/GalleryContextMenu.qml
    qml/gallery/NavigatorComponent.qml

    qml/mediaview/MediaViewPage.qml
    qml/mediaview/MediaViewThumbnail.qml
    qml/mediaview/MediaViewContextMenu.qml
    qml/mediaview/DelegateLoader.qml
    qml/mediaview/ThumbnailStrip.qml
    qml/mediaview/OverviewControl.qml
    qml/mediaview/SlideshowManager.qml
    qml/mediaview/InfoDrawer.qml
    qml/mediaview/InfoDrawerSidebarBase.qml
    qml/mediaview/InfoSidebar.qml
    qml/mediaview/DetailsSummary.qml
    qml/mediaview/PeopleRow.qml
    qml/mediaview/LocationSection.qml
    qml/mediaview/VideoDetails.qml
    qml/mediaview/MediaMetadataPage.qml
    qml/mediaview/TagInput.qml

    qml/mediaview/imagedelegate/ZoomArea.qml
    qml/mediaview/imagedelegate/AnimatedImageDelegate.qml
    qml/mediaview/imagedelegate/BaseImageDelegate.qml
    qml/mediaview/imagedelegate/RasterImageDelegate.qml
    qml/mediaview/imagedelegate/VectorImageDelegate.qml
    qml/mediaview/imagedelegate/VideoDelegate.qml
    qml/mediaview/imagedelegate/VideoPlayer.qml

    qml/ActionCollection.qml
    qml/BottomNavBar.qml
    qml/Main.qml
    qml/FoldersPage.qml
    qml/CollectionsPage.qml
    qml/LocationsPage.qml
    qml/FavoritesPage.qml
    qml/VideosPage.qml
    qml/GalleryMap.qml
    qml/FlatButton.qml
    qml/PictureBrowser.qml
    qml/Reveal.qml
    qml/FolderMosaic.qml
    qml/PeoplePage.qml
    qml/PersonPage.qml
    qml/NameField.qml
    qml/ShareAction.qml
    qml/ShareDialog.qml
    qml/ShareMenu.qml
    qml/Sidebar.qml
    qml/Settings/ColorScheme.qml
    qml/Settings/PhotosConfigurationView.qml
    qml/Settings/GeneralConfigPage.qml
)


if(ANDROID)
    target_link_libraries(koko_static PUBLIC Qt::AndroidExtras)
else()
    target_link_libraries(koko_static PUBLIC KF6::WindowSystem)
endif()

if (TARGET XCB::XCB)
    target_compile_definitions(koko_static PUBLIC HAVE_X11)
    target_link_libraries(koko_static PUBLIC XCB::XCB Qt6::GuiPrivate)
endif()

add_subdirectory(resources)

add_executable(koko
    main.cpp
)

target_link_libraries(koko PRIVATE
    koko_static
    koko_staticplugin
    photos_settings_staticplugin
    photos_models_staticplugin
    photos_thumbnails_staticplugin
    photos_editor_static
    photos_editor_staticplugin
)

install(FILES koko.notifyrc DESTINATION ${KDE_INSTALL_KNOTIFYRCDIR})
install(FILES org.kde.koko.desktop DESTINATION ${KDE_INSTALL_APPDIR})
install(TARGETS koko ${KDE_INSTALL_TARGETS_DEFAULT_ARGS})

set(KOKO_DBUS_DOMAIN "" CACHE STRING "Override the D-Bus domain, for installs that sit next to another Koko")
if(KOKO_DBUS_DOMAIN)
    target_compile_definitions(koko PRIVATE KOKO_DBUS_DOMAIN="${KOKO_DBUS_DOMAIN}")
endif()
