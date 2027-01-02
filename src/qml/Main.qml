/*
 * SPDX-FileCopyrightText: (C) 2017 Atul Sharma <atulsharma406@gmail.com>
 *
 * SPDX-License-Identifier: LGPL-2.1-only OR LGPL-3.0-only OR LicenseRef-KDE-Accepted-LGPL
 */

pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Window

import org.kde.config as Config
import org.kde.kirigami as Kirigami
import org.kde.kirigami.actioncollection as AC
import org.kde.kquickcontrolsaddons as KQA
import org.kde.koko as Koko
import org.kde.photos.thumbnails as KokoThumbnails

Kirigami.ApplicationWindow {
    id: root

    // 80px navigation rail (medium) / 232px navigation drawer (expanded), which the user can
    // shrink to a strip of icons
    readonly property bool sidebarCollapsed: isExpanded && Koko.Config.sidebarCollapsed
    readonly property int sidebarWidth: sidebarCollapsed ? Kirigami.Units.gridUnit * 3 : (isExpanded ? 232 : 80)

    property QtObject navigationActions: Koko.NavigationActions {}

    readonly property QtObject configurationView: Koko.PhotosConfigurationView {
        window: root
    }

    // Update gallery folder icons on color palette changes
    // Dummy property referencing palette seems to be needed to actually activate handling of onPaletteChanged
    // For reference: https://invent.kde.org/multimedia/elisa/-/merge_requests/782
    readonly property bool dummyHasPalette: (palette !== null)
    onPaletteChanged: KokoThumbnails.ThumbnailManager.dropThumbnails();

    Config.WindowStateSaver {
        configGroupName: "MainWindow"
    }

    ActionCollection {
        pageRow: root.pageStack
    }

    title: pageStack?.layers.currentItem?.title ?? pageStack?.currentItem?.title ?? ""

    pageStack {
        globalToolBar {
            canContainHandles: true
            style: Kirigami.ApplicationHeaderStyle.ToolBar
            showNavigationButtons: Kirigami.ApplicationHeaderStyle.ShowBackButton;
        }
        popHiddenPages: true

        // Pictures, the map and the editor cover the window. They settle into place instead of
        // rising from half way down, so what is underneath stays recognisable.
        layers.pushEnter: Transition {
            NumberAnimation {
                property: "opacity"
                from: 0
                to: 1
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "scale"
                from: 0.96
                to: 1
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
        }
        layers.popExit: Transition {
            NumberAnimation {
                property: "opacity"
                from: 1
                to: 0
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
            NumberAnimation {
                property: "scale"
                from: 1
                to: 0.96
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
        }

        columnView.columnResizeMode: Kirigami.ColumnView.SingleColumn
        leftSidebar: root.globalDrawer
    }

    minimumWidth: Kirigami.Units.gridUnit * 15
    minimumHeight: Kirigami.Units.gridUnit * 20

    function switchApplicationPage(page: Kirigami.Page): Kirigami.Page {
        if (!page || root.pageStack.currentItem === page) {
            return page as Kirigami.Page;
        }

        root.pageStack.clear();
        root.pageStack.push(page);

        const current = root.pageStack.currentItem as Kirigami.Page;
        pageFade.complete(); // or the page left half way would stay see-through
        pageFade.target = current?.contentItem ?? null;
        pageFade.restart();
        return current;
    }

    // The sidebar and the toolbar stay, what is between them changes
    NumberAnimation {
        id: pageFade
        property: "opacity"
        from: 0
        to: 1
        duration: Kirigami.Units.longDuration
        easing.type: Easing.OutCubic
    }

    // Read the other pages' code once the first one is up, so that the first visit does not wait
    property list<Component> warmComponents: []

    Timer {
        interval: 1500
        running: true
        onTriggered: {
            for (const name of ["FoldersPage", "CollectionsPage", "PeoplePage", "PersonPage", "LocationsPage", "FavoritesPage", "VideosPage", "MediaViewPage"]) {
                root.warmComponents.push(Qt.createComponent("org.kde.koko", name, Component.Asynchronous, root));
            }
        }
    }

    // Material 3 window size classes
    readonly property bool isCompact: width < 600
    readonly property bool isMedium: width >= 600 && width < 840
    readonly property bool isExpanded: width >= 840
    readonly property string sizeClass: isCompact ? "compact" : (isMedium ? "medium" : "expanded")

    // Currently selected top level destination (0 Pictures, 1 Folders, 2 Collections)
    property int currentDestination: 0

    property var picturesPage: null
    property var foldersPage: null
    property var collectionsPage: null

    function createDestinationPage(name: string, pageTitle: string, initialProperties: var): Kirigami.Page {
        const component = Qt.createComponent("org.kde.koko", name);
        if (component.status === Component.Error) {
            console.error(component.errorString());
            return null;
        }
        const page = component.createObject(root, Object.assign({ title: pageTitle }, initialProperties ?? {}));
        if (!page) {
            return null;
        }
        // These are optional: only assigned when the page declares them
        if ("navigationActions" in page) {
            page.navigationActions = root.navigationActions;
        }
        if ("mainWindow" in page) {
            page.mainWindow = root;
        }
        return page as Kirigami.Page;
    }

    function openDestination(destination: int): void {
        switch (destination) {
        case 0: // Pictures
            if (root.picturesPage === null) {
                root.picturesPage = root.createDestinationPage("PicturesPage", i18nc("@title", "Pictures"), {
                    navigationActions: root.navigationActions,
                    mainWindow: root
                });
            }
            if (root.picturesPage) {
                root.picturesPage = root.switchApplicationPage(root.picturesPage);
            }
            break;
        case 1: // Folders
            if (root.foldersPage === null) {
                root.foldersPage = root.createDestinationPage("FoldersPage", i18nc("@title", "Folders"), {});
            }
            if (root.foldersPage) {
                root.foldersPage = root.switchApplicationPage(root.foldersPage);
            }
            break;
        case 2: // Collections
            if (root.collectionsPage === null) {
                root.collectionsPage = root.createDestinationPage("CollectionsPage", i18nc("@title", "Collections"), {});
            }
            if (root.collectionsPage) {
                root.collectionsPage = root.switchApplicationPage(root.collectionsPage);
            }
            break;
        default:
            return;
        }
        root.currentDestination = destination;
    }

    signal settingsOpened(bool isPage)

    property var galleryPage: null

    Connections {
        target: root.navigationActions

        function onNavigate(modelType, path) : void {
            root.navigate(modelType, path);
        }
    }

    // Each of these reads the whole library, and again after every change to it, so none is
    // made before something asks for it
    property var galleryModels: new Map()

    function galleryModelFor(component: Component): var {
        let model = root.galleryModels.get(component);
        if (!model) {
            model = component.createObject(root);
            root.galleryModels.set(component, model);
        }
        return model;
    }

    function navigate(modelType, path): void {
        let targetModel;

        // Keep the navigation highlight in sync with what is shown
        switch (modelType) {
            case Koko.NavigationActions.FolderModel:
                // Trash is opened from Collections, the other folders belong to Folders
                root.currentDestination = String(path).startsWith("trash:") ? 2 : 1;
                break;
            case Koko.NavigationActions.FavoritesModel:
            case Koko.NavigationActions.LocationModel:
            case Koko.NavigationActions.TagsModel:
                root.currentDestination = 2;
                break;
            default:
                root.currentDestination = 0;
        }

        switch (modelType) {
            case Koko.NavigationActions.OpenModel:
                targetModel = Koko.GalleryOpenModel;
                break;
            case Koko.NavigationActions.FolderModel:
                targetModel = root.galleryModelFor(galleryFolderModel);
                break;
            case Koko.NavigationActions.FavoritesModel:
                targetModel = root.galleryModelFor(galleryFavoritesModel);
                break;
            case Koko.NavigationActions.AllImagesModel:
                targetModel = root.galleryModelFor(galleryAllImagesModel);
                break;
            case Koko.NavigationActions.LocationModel:
                targetModel = root.galleryModelFor(galleryLocationModel);
                break;
            case Koko.NavigationActions.TimeModel:
                targetModel = root.galleryModelFor(galleryTimeModel);
                break;
            case Koko.NavigationActions.TagsModel:
                targetModel = root.galleryModelFor(galleryTagsModel);
                break;
            default:
                return;
        }

        if (root.galleryPage === null || root.galleryPage !== pageStack.currentItem || root.galleryPage.galleryModel !== targetModel) {
            // Create a new page

            if (targetModel instanceof Koko.AbstractNavigableGalleryModel) {
                targetModel.path = path;
            }

            const component = Qt.createComponent("org.kde.koko", "GalleryPage");
            if (component.status === Component.Error) {
                console.error(component.errorString());
                return;
            }

            root.galleryPage = component.createObject(root, {
                navigationActions: root.navigationActions,
                mainWindow: root,
                galleryModel: targetModel
            })

            root.galleryPage = switchApplicationPage(root.galleryPage);
            // Give an arbitrary size to the album view:
            // Otherwise it won't get laid out when invisible when the app is started with an image
            // as parameter and its size will stay 0,0
            // When this happen, seems that GridView is trying to instantiate every single
            // delegate, leading to possible long freezes in the app
            root.galleryPage.width = 200
            root.galleryPage.height = 200
        } else {
            // Use existing page

            // Do not preserve history for OpenModel, which will have changed
            let preserveHistory = (modelType === Koko.NavigationActions.OpenModel);

            root.galleryPage.navigate(path, preserveHistory);
        }

        root.galleryPage.gridViewItem.forceActiveFocus();
    }

    function openWith(): void {
        switch (Koko.GalleryOpenModel.mode) {
            case Koko.GalleryOpenModel.OpenNone:
                return;

            case Koko.GalleryOpenModel.OpenFolder:
                root.navigate(Koko.NavigationActions.FolderModel, Koko.GalleryOpenModel.urlToOpen);
                return;

            case Koko.GalleryOpenModel.OpenImage:
                root.navigate(Koko.NavigationActions.FolderModel, Koko.DirModelUtils.directoryOfUrl(Koko.GalleryOpenModel.urlToOpen));
                root.galleryPage.openMediaViewPage(Koko.GalleryOpenModel.urlToOpen);
                return;

            case Koko.GalleryOpenModel.OpenMultiple:
                root.navigate(Koko.NavigationActions.OpenModel, []);
                return;
        }
    }

    Component {
        id: galleryFolderModel
        Koko.GalleryFolderModel {}
    }

    Component {
        id: galleryFavoritesModel
        Koko.GalleryFavoritesModel {}
    }

    Component {
        id: galleryAllImagesModel
        Koko.GalleryAllImagesModel {}
    }

    Component {
        id: galleryLocationModel
        Koko.GalleryLocationModel {}
    }

    Component {
        id: galleryTimeModel
        Koko.GalleryTimeModel {}
    }

    Component {
        id: galleryTagsModel
        Koko.GalleryTagsModel {}
    }

    Connections {
        target: Koko.GalleryOpenModel
        function onUpdated(): void {
            root.openWith();
        }
    }

    // Navigation is handled by the adaptive Sidebar (rail/drawer) and BottomNavBar
    contextDrawer: null
    wideScreen: isExpanded

    Loader {
        id: sidebarLoader
        // Also while a layer covers it: making it again on the way back moved the whole window
        active: !root.isCompact
        onItemChanged: root.globalDrawer = item
        sourceComponent: Sidebar {
            mainWindow: root
            navigationActions: root.navigationActions
            sidebarWidth: root.sidebarWidth
            expanded: root.isExpanded && !root.sidebarCollapsed
            iconOnly: root.sidebarCollapsed
        }
    }

    footer: BottomNavBar {
        mainWindow: root
    }

    Koko.NotificationManager {
        id: notificationManager
    }

    KQA.Clipboard {
        id: clipboard
    }

    Component.onCompleted: {
        // Initialize window or config
        root.visibility = Koko.Config.visibility
        root.controlsVisible = Koko.Config.controlsVisible
        pageStack.contentItem.columnResizeMode = Kirigami.ColumnView.SingleColumn

        // move mobile handles to toolbar
        pageStack.globalToolBar.canContainHandles = true;

        root.pageStack.clear();
        root.pageStack.layers.clear();

        // Suppress layer pushEnter animation whilst pushing initial content…
        pageStack.layers.pushEnter.enabled = false;

        if (Koko.GalleryOpenModel.mode === Koko.GalleryOpenModel.OpenNone) {
            root.openDestination(0);
        } else {
            root.openWith();
        }

        // …and restore it
        pageStack.layers.pushEnter.enabled = true;
    }
}
