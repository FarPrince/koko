#!/bin/bash
# Temporary: exercises the parts of the app not covered yet. Lives only on the test branch.
export PATH=$PATH:/usr/bin/vendor_perl
OUT=/tmp/shots; P=$HOME/Pictures; mkdir -p $OUT $P/People $P/Trips/Munich $HOME/.config $P/Screenshots $HOME/Extra $HOME/Extra2

# --- sample faces: public domain / freely licensed portraits from Wikimedia Commons ---
python3 -I ci/faces.py $P/People
ls -la $P/People

magick -size 1200x800 gradient:"#f6a04d-#223355" $P/Trips/Munich/a.jpg
exiftool -q -overwrite_original -DateTimeOriginal="2026:12:28 16:32:00" -GPSLatitude=48.137 -GPSLatitudeRef=N -GPSLongitude=11.575 -GPSLongitudeRef=E $P/Trips/Munich/a.jpg
magick -size 800x600 gradient:"#33aa66-#112233" $P/Screenshots/shot.png
magick -size 800x600 gradient:"#aa33aa-#111111" $HOME/Extra/extra.jpg
magick -size 800x600 gradient:"#3366cc-#eeeeee" $HOME/Extra2/second.jpg
cp /usr/share/color-schemes/BreezeDark.colors $HOME/.config/kdeglobals
printf '[General]\nAddedFolders=%s\n' "$HOME/Extra" > $HOME/.config/kokorc
export QT_QPA_PLATFORMTHEME=kde
export QT_FORCE_STDERR_LOGGING=1
Xvfb :99 -screen 0 1400x900x24 >/dev/null 2>&1 & sleep 2; export DISPLAY=:99
click() { xdotool mousemove $1 $2 click 1; sleep ${3:-3}; }
shot() { import -window root $OUT/$1.png; kill -0 $APP 2>/dev/null && echo "alive after $1" || echo "APP DIED before $1"; }
start() {
  dbus-run-session -- env QT_QPA_PLATFORM=xcb gdb -batch -ex "handle SIGPIPE nostop noprint" -ex run -ex "thread apply all bt 14" --args "$(command -v koko)" $START_ARG > $OUT/$1.log 2>&1 &
  RUN=$!
  sleep ${2:-25}
  GDB=$(pgrep -P $RUN -x gdb); APP=$(pgrep -P $GDB -x koko)
  WID=$(xdotool search --onlyvisible --name . | head -1); xdotool windowsize $WID 1280 800; xdotool windowmove $WID 0 0; sleep 3
}
stop() {
  kill -TERM $APP; sleep 3; kill -KILL $APP 2>/dev/null; sleep 1
  echo "===== QML $1"; grep -iE "qrc:|TypeError|ReferenceError|Unable to assign" $OUT/$1.log | sort | uniq -c | head -20
  echo "===== LOG $1"; grep -v "binding.removal\|conflicting anchors\|object.connect" $OUT/$1.log | grep -v "^\[New Thread\|^\[Thread" | tail -5
}

index() { echo "== indexed after $1"; sqlite3 $HOME/.local/share/koko/fstracker.sqlite3 "select url from files order by url"; echo "== config"; grep -A3 "^\[General\]" $HOME/.config/kokorc; }

openbox >/dev/null 2>&1 & sleep 2
exiftool -q -overwrite_original -OffsetTimeOriginal="+01:00" $P/Trips/Munich/a.jpg
# Invented sample files: dated pictures around Hamburg, and files with no date inside
for i in $(seq 10 27); do
  magick -size 600x400 xc:"hsl($((i*14)),70%,45%)" -gravity center -pointsize 160 -fill white -annotate 0 $i $P/Trips/d$i.jpg
  exiftool -q -overwrite_original -DateTimeOriginal="2026:11:30 12:$i:00" -GPSLatitude=53.5$i -GPSLatitudeRef=N -GPSLongitude=9.99 -GPSLongitudeRef=E $P/Trips/d$i.jpg
done
magick -size 600x400 xc:gray $P/Trips/sample-without-date.jpg
touch -d "2022-05-14 21:05:09" $P/Trips/sample-without-date.jpg
magick -size 600x400 xc:brown $P/Trips/IMG-20180401-WA0001.jpg
ffmpeg -v error -f lavfi -i testsrc=duration=2:size=320x240:rate=10 -pix_fmt yuv420p $P/Screenshots/20180312_101500.mp4
db() { sqlite3 $HOME/.local/share/koko/imageData.sqlite3 "$1"; }
dates() { echo "== dates $1 (version $(db 'PRAGMA user_version'))"; db "select replace(url,'$HOME/',''), dateTime from files order by dateTime desc"; }

export START_ARG=
start d 25; shot d1-pictures; dates first
click 330 180 8; shot d2-viewer
xdotool key Right Right; sleep 4; shot d3-viewer-next
click 21 22 5
stop d
# A database from the version before: wrong date, no version
db "update files set dateTime='2000-01-01T00:00:00'; PRAGMA user_version=0"
start e 25; dates "after upgrade"
click 100 175 4; shot e1-collections
click 415 340 8; shot e2-videos
stop e
export START_ARG=$P/Trips/Munich/a.jpg
start v 20; xdotool key i; sleep 6
click 1100 340 14; shot v1-map
xdotool mousemove 400 300 mousedown 1; for d in 100 200 300 400 500 600; do xdotool mousemove 400 $((300 + d)); sleep 0.2; done; xdotool mouseup 1; sleep 2
for i in 1 2 3 4 5 6 7 8; do click 822 111 1; done; sleep 10; shot v2-map-zoomed-out
du -sh $HOME/.cache/QtLocation/* 2>/dev/null
stop v

for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
