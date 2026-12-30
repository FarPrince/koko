#!/bin/bash
# Temporary: exercises the parts of the app not covered yet. Lives only on the test branch.
export PATH=$PATH:/usr/bin/vendor_perl
OUT=/tmp/shots; P=$HOME/Pictures; mkdir -p $OUT $P/People $P/Trips/Munich $HOME/.config $HOME/.local/share/Trash/{files,info}

# --- sample faces: public domain / freely licensed portraits from Wikimedia Commons ---
python3 -I ci/faces.py $P/People
ls -la $P/People

magick -size 1200x800 gradient:"#f6a04d-#223355" $P/Trips/Munich/a.jpg
exiftool -q -overwrite_original -DateTimeOriginal="2026:12:28 16:32:00" -Model="Pixel 9 Pro" -GPSLatitude=48.137 -GPSLatitudeRef=N -GPSLongitude=11.575 -GPSLongitudeRef=E $P/Trips/Munich/a.jpg
ffmpeg -loglevel error -y -f lavfi -i testsrc=size=640x360:rate=30 -f lavfi -i sine=frequency=440 -t 5 -c:v libx264 -pix_fmt yuv420p -c:a aac $P/Trips/clip.mp4
magick -size 600x400 gradient:"#aa3333-#111111" $HOME/.local/share/Trash/files/deleted.jpg
printf '[Trash Info]\nPath=%s\nDeletionDate=2026-12-29T10:00:00\n' "$P/deleted.jpg" > $HOME/.local/share/Trash/info/deleted.jpg.trashinfo
printf '[General]\nSavedFolders=file:%s\n' "$P/Trips/Munich" > $HOME/.config/kokorc

export QT_FORCE_STDERR_LOGGING=1
Xvfb :99 -screen 0 1400x900x24 >/dev/null 2>&1 & sleep 2; export DISPLAY=:99
click() { xdotool mousemove $1 $2 click 1; sleep ${3:-3}; }
shot() { import -window root $OUT/$1.png; kill -0 $APP 2>/dev/null && echo "alive after $1" || echo "APP DIED before $1"; }
start() {
  dbus-run-session -- env QT_QPA_PLATFORM=xcb gdb -batch -ex "handle SIGPIPE nostop noprint" -ex run -ex "bt 25" --args "$(command -v koko)" > $OUT/$1.log 2>&1 &
  RUN=$!
  sleep ${2:-25}
  GDB=$(pgrep -P $RUN -x gdb); APP=$(pgrep -P $GDB -x koko)
  WID=$(xdotool search --onlyvisible --name . | head -1); xdotool windowsize $WID 1280 800; xdotool windowmove $WID 0 0; sleep 3
}
stop() {
  kill -TERM $APP; sleep 3; kill -KILL $APP 2>/dev/null; sleep 1
  echo "===== LOG $1"; grep -v "binding.removal\|conflicting anchors\|object.connect" $OUT/$1.log | grep -v "^\[New Thread\|^\[Thread" | tail -40
}

# 1. face model download and grouping
start faces
click 100 193; click 416 147; shot f1-people-before
click 1180 66; shot f2-dialog
click 1082 421 2; shot f3-after-click
sleep 150; shot f4-after-scan
ls -la $HOME/.local/share/koko/models
python3 -I ci/db.py
click 105 180 5; shot f5-person
click 100 160 5; shot f6-person-viewer
click 21 22 4; shot f7-back-to-person
stop faces

# 2. trash, favorites with bookmarks
start trash 15
click 100 193; click 755 317 6; shot t1-trash
xdotool mousemove 310 128 click 3; sleep 3; shot t2-trash-menu
stop trash
start fav 15
click 100 193; click 1095 147 4; shot b1-favorites
click 80 66 4; shot b2-bookmark-opened
stop fav

# 3. settings window
start settings 15
click 21 22; shot s1-menu
xdotool key Escape; sleep 1; xdotool key ctrl+shift+comma; sleep 5; shot s2-settings
stop settings

# 4. video details, narrow viewer
start video 15
click 100 77; click 330 180 6; shot v1-video
xdotool key i; sleep 5; shot v2-video-details
click 21 22 4; shot v3-back-from-viewer
stop video
start narrow 15
click 250 390 5; shot n0-viewer
xdotool windowsize $WID 700 800; sleep 3; shot n1-viewer-700
xdotool key i; sleep 4; shot n2-details-700
xdotool key i; sleep 2
xdotool windowsize $WID 480 800; sleep 3; shot n3-viewer-480
xdotool key i; sleep 4; shot n4-details-480
click 60 350 3; shot n5-viewer-480-drawer-closed
xdotool key Escape; sleep 4; shot n6-back-at-480
stop narrow

for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
