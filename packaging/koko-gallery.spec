# Side-by-side build of this Koko fork. Everything lives in /opt/koko-gallery, so it has
# no file conflicts with Fedora's koko package and a Fedora update cannot replace it.
%global appprefix /opt/koko-gallery
%global __provides_exclude_from ^%{appprefix}/.*$

Name:           koko-gallery
Version:        26.12.0
Release:        11%{?dist}
Summary:        Samsung-style photo gallery based on KDE Koko
License:        LGPL-2.1-or-later AND LGPL-2.0-or-later AND (GPL-2.0-only OR GPL-3.0-only) AND BSD-2-Clause AND CC-BY-4.0 AND CC0-1.0 AND ODbL-1.0
URL:            https://github.com/FarPrince/koko
Source0:        %{name}-%{version}.tar.gz

BuildRequires:  cmake
BuildRequires:  gcc-c++
BuildRequires:  extra-cmake-modules
BuildRequires:  desktop-file-utils
BuildRequires:  qt6-qtbase-devel
BuildRequires:  qt6-qtbase-private-devel
BuildRequires:  cmake(Qt6Quick)
BuildRequires:  cmake(Qt6Svg)
BuildRequires:  cmake(Qt6Positioning)
BuildRequires:  cmake(Qt6QuickControls2)
BuildRequires:  cmake(KF6I18n)
BuildRequires:  cmake(KF6Declarative)
BuildRequires:  cmake(KF6Config)
BuildRequires:  cmake(KF6ConfigWidgets)
BuildRequires:  cmake(KF6KIO)
BuildRequires:  cmake(KF6CoreAddons)
BuildRequires:  cmake(KF6Crash)
BuildRequires:  cmake(KF6Notifications)
BuildRequires:  cmake(KF6FileMetaData)
BuildRequires:  cmake(KF6DBusAddons)
BuildRequires:  cmake(KF6Kirigami)
BuildRequires:  cmake(KF6Purpose)
BuildRequires:  cmake(KF6GuiAddons)
BuildRequires:  cmake(KF6KirigamiAddons)
BuildRequires:  cmake(KF6KirigamiAppComponents)
BuildRequires:  cmake(KQuickImageEditor)
BuildRequires:  cmake(exiv2)
BuildRequires:  opencv-devel
BuildRequires:  zlib-devel
BuildRequires:  cmake(KPim6Akonadi)
BuildRequires:  cmake(KF6Contacts)
BuildRequires:  libxcb-devel
BuildRequires:  xcb-util-devel

# OpenCV's libraries are picked up automatically from the linked binary. These are the
# QML modules and plugins loaded at run time.
Requires:       qt6-qtmultimedia
Requires:       kf6-kirigami
Requires:       kf6-kirigami-addons
Requires:       kirigami-app-components
Requires:       kf6-kitemmodels
Requires:       kf6-qqc2-desktop-style
Requires:       kf6-ki18n
Requires:       kquickimageeditor-qt6

%description
A fork of KDE Koko with date-grouped pictures, a folders view, collections with
face grouping, places on an OpenStreetMap map and favorites. The face recognition
models are not included; the app downloads them when asked.

%prep
%autosetup

%build
%cmake -DCMAKE_INSTALL_PREFIX=%{appprefix} -DBUILD_TESTING=OFF -DCMAKE_SKIP_INSTALL_RPATH=ON -DKOKO_DBUS_DOMAIN=gallery.farprince.github.io
%cmake_build

%install
%cmake_install
mkdir -p %{buildroot}%{_bindir} %{buildroot}%{_datadir}/applications
cat > %{buildroot}%{_bindir}/koko-gallery <<'EOF'
#!/bin/sh
export XDG_DATA_DIRS="%{appprefix}/share:${XDG_DATA_DIRS:-/usr/local/share:/usr/share}"
exec %{appprefix}/bin/koko "$@"
EOF
chmod 755 %{buildroot}%{_bindir}/koko-gallery
desktop=%{buildroot}%{_datadir}/applications/koko-gallery.desktop
cp %{buildroot}%{appprefix}/share/applications/org.kde.koko.desktop $desktop
sed -i -e 's/^Name\(\[[^]]*\]\)\?=.*/Name\1=Gallery/' -e 's/^Icon=.*/Icon=koko-gallery/' -e 's/^Exec=koko/Exec=koko-gallery/' -e '/^DBusActivatable/d' $desktop
desktop-file-validate $desktop
# The launcher does not search /opt, so the icon also goes to the system theme
install -Dm644 icons/koko-gallery.svg %{buildroot}%{_datadir}/icons/hicolor/scalable/apps/koko-gallery.svg

%files
%license LICENSES/*
%{appprefix}
%{_bindir}/koko-gallery
%{_datadir}/applications/koko-gallery.desktop
%{_datadir}/icons/hicolor/scalable/apps/koko-gallery.svg

%changelog
* Sat Jan 02 2027 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-11
- Map names are in English where OpenStreetMap has them, and stay sharp at every zoom
- Flat round buttons over the map and the viewer
- A clearer Collections icon

* Sat Jan 02 2027 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-10
- The map zooms smoothly at the pointer, and no longer fills the memory
- Thumbnails load several at a time; camera raw files appear about as fast as JPEG
- The sidebar stays in place between pages, and the contents of a page appear together
- Opening an old picture no longer loads every picture before it

* Fri Jan 01 2027 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-9
- A dark offline world map is installed with the app, under the live tiles
- The details panel can be resized
- Map pins stay in place while pictures load
- Wheel and touchpad scrolling as in other KDE programs
- Tiles take the shape of each picture and video
- People can be named from the People page

* Thu Dec 31 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-8
- Names from your contacts are suggested when naming a person
- Faster start and library scanning

* Thu Dec 31 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-7
- A built-in world map shows under the map tiles while they load
- Map markers are ready when the map opens
- The scroll bar no longer covers pictures and shows the date while scrolling
- Whole pictures in rows, without cropping
- The size slider for Pictures is in the header
- Thumbnails kept in memory are limited to 256 MB
- Zooming out on the photo map no longer snaps back

* Thu Dec 31 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-6
- Pictures and the viewer follow the same order
- Files without a date are dated by their name or modification time, not the day they were copied
- Previews on every map marker
- Places nearest the middle of the map are listed first
- Videos shows every video in the library
- Faster map zooming

* Thu Dec 31 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-5
- Drag to resize the thumbnails under a picture
- Show picture times in their recorded time zone, not UTC
- The small map opens the Gallery map at that spot
- Progress bar while pictures are being read
- Include hidden subfolders, except trash, thumbnails and caches

* Thu Dec 31 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-4
- The Folders view starts at the added folders
- Views keep their scroll position while pictures are being indexed
- The sidebar can be collapsed to icons
- Faster indexing, a Pictures grid that stays responsive with thousands of pictures a day,
  closing works, and Collections cards have padding
* Thu Dec 31 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-3
- Name and icon "Gallery", add and remove folders, standard KDE backgrounds, readable sidebar
* Wed Dec 30 2026 FarPrince <128195764+FarPrince@users.noreply.github.com> - 26.12.0-1
- First side-by-side build
