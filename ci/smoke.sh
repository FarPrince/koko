#!/bin/bash
# Starts Koko on a virtual display with generated sample photos and takes screenshots of each view.
set -x
export PATH=$PATH:/usr/bin/vendor_perl
OUT=${OUT:-/tmp/shots}; mkdir -p "$OUT" ~/Pictures/Trips/Munich ~/Pictures/Trips/Lisbon ~/Pictures/Family
i=0
mk() { # file date lat lon w h color
  magick -size ${5}x${6} gradient:"$7"-"#223355" -fill white -pointsize 60 -gravity center -annotate 0 "$(basename $1)" "$1"
  exiftool -q -overwrite_original -DateTimeOriginal="$2" -Model="Pixel 9 Pro" -FNumber=1.7 -ISO=50 \
    ${3:+-GPSLatitude=$3 -GPSLatitudeRef=N -GPSLongitude=$4 -GPSLongitudeRef=E} "$1"
}
mk ~/Pictures/Trips/Munich/a.jpg "2026:12:28 16:32:00" 48.137 11.575 1200 800 "#f6a04d"
mk ~/Pictures/Trips/Munich/b.jpg "2026:12:28 16:40:00" 48.138 11.576 800 1200 "#7ec4cf"
mk ~/Pictures/Trips/Munich/c.jpg "2026:12:28 17:02:00" 48.139 11.574 1200 800 "#a8d5ba"
mk ~/Pictures/Trips/Lisbon/d.jpg "2026:11:09 11:20:00" 38.722 -9.139 1200 800 "#f7c6d9"
mk ~/Pictures/Trips/Lisbon/e.jpg "2026:11:09 12:15:00" 38.723 -9.140 1200 800 "#ffd166"
mk ~/Pictures/Family/f.jpg "2026:12:24 19:10:00" 53.551 9.993 1200 800 "#b8b8ff"
ffmpeg -loglevel error -y -f lavfi -i testsrc=size=640x360:rate=30 -t 5 ~/Pictures/Family/clip.mp4
mk ~/Pictures/Family/g.jpg "2026:12:24 19:18:00" "" "" 800 800 "#cde7b0"
export QT_QUICK_CONTROLS_STYLE=org.kde.desktop QT_FORCE_STDERR_LOGGING=1 QT_LOGGING_RULES="qt.qml.*=true;*.debug=false"
Xvfb :99 -screen 0 1400x900x24 & sleep 2; export DISPLAY=:99
(dbus-run-session -- /usr/bin/env QT_QPA_PLATFORM=xcb gdb -batch -ex "handle SIGPIPE nostop noprint" -ex run -ex "bt 30" --args "$(command -v koko)" > "$OUT/koko.log" 2>&1 &)
sleep 25; xwininfo -root -tree | head -30; ps aux | grep -c '[k]oko'; head -80 "$OUT/koko.log"
WID=$(xdotool search --onlyvisible --name "." | head -1)
echo "window: $WID" ; xdotool windowsize "$WID" 1280 800 2>/dev/null; xdotool windowmove "$WID" 0 0 2>/dev/null; sleep 2
shot() { import -window root "$OUT/$1.png"; pgrep -x koko >/dev/null && echo "alive after $1" || echo "APP DIED before $1"; }
click() { xdotool mousemove $1 $2 click 1; sleep 3; }
shot 01-pictures-expanded
click 100 135; shot 02-folders
click 100 193; shot 03-collections
click 755 147; sleep 4; shot 04-locations
click 21 22
click 416 147; shot 05-people
click 21 22
click 100 77; click 320 390; sleep 4; shot 06-viewer
xdotool key i; sleep 3; shot 06b-details
xdotool mousemove 640 400; sleep 1; shot 06c-controls
click 21 22
sleep 2
WID=$(xdotool search --onlyvisible --name "." | head -1)
xdotool windowsize "$WID" 700 800; sleep 3; shot 07-medium
xdotool windowsize "$WID" 480 800; sleep 3; shot 08-compact
cp "$OUT/koko.log" /tmp/koko.log 2>/dev/null; grep -v "binding.removal" "$OUT/koko.log" | tail -n 80

for f in "$OUT"/0*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 60 jpg:- | base64; echo "=====END"; done
