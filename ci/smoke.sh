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
  grep "ZOOM" $OUT/$1.log | tail -12; echo "===== LOG $1"; grep -v "binding.removal\|conflicting anchors\|object.connect" $OUT/$1.log | grep -v "^\[New Thread\|^\[Thread" | tail -5
}

index() { echo "== indexed after $1"; sqlite3 $HOME/.local/share/koko/fstracker.sqlite3 "select url from files order by url"; echo "== config"; grep -A3 "^\[General\]" $HOME/.config/kokorc; }

openbox >/dev/null 2>&1 & sleep 2
# Invented pictures of several shapes, a day each in groups of eight
shape() { case $(($1 % 5)) in 0) echo 600x400;; 1) echo 400x600;; 2) echo 500x500;; 3) echo 1200x300;; 4) echo 450x800;; esac; }
for i in $(seq 10 99); do
  f=$P/Trips/d$i.jpg
  magick -size $(shape $i) xc:"hsl($((i*14)),60%,40%)" -gravity center -pointsize 90 -fill white -annotate 0 $i -fill none -stroke white -strokewidth 16 -draw "rectangle 0,0 %[fx:w-1],%[fx:h-1]" $f 2>/dev/null || magick -size $(shape $i) xc:"hsl($((i*14)),60%,40%)" -gravity center -pointsize 90 -fill white -annotate 0 $i -shave 8x8 -bordercolor white -border 8x8 $f
  exiftool -q -overwrite_original -DateTimeOriginal="20$((18 + i/15)):0$((1 + i/12 % 9)):1$((i/8 % 9)) 12:00:$((i % 60))" -GPSLatitude=53.5$i -GPSLatitudeRef=N -GPSLongitude=9.99 -GPSLongitudeRef=E $f
done
db() { sqlite3 $HOME/.local/share/koko/imageData.sqlite3 "$1"; }

export START_ARG=
start p 25; shot p1-pictures
echo "sizes $(db 'select count(*) from sizes') positions $(db 'select count(*) from positions') files $(db 'select count(*) from files') version $(db 'PRAGMA user_version')"
# Hold the scroll handle half way down, on the handle and beside it
n=2; for x in 1262 1273; do
  echo "before $x: $(xdotool getwindowgeometry $WID | tr '\n' ' ')"
  xdotool mousemove $x 90 mousedown 1; for d in 100 200 300 400; do xdotool mousemove $x $d; sleep 0.3; done; sleep 1; shot p$n-scrolling; xdotool mouseup 1; sleep 2
  echo "after $x: $(xdotool getwindowgeometry $WID | tr '\n' ' ')"
  xdotool windowmove $WID 0 0; xdotool mousemove 700 400; for w in $(seq 40); do xdotool click 4; done; sleep 2; n=4
done
click 100 175 4; click 670 155 8; shot p3-map
stop p

# No tiles can be fetched: only the built in map is there
echo "127.0.0.1 tile.openstreetmap.org" >> /etc/hosts; rm -rf $HOME/.cache/QtLocation
start o 15; click 100 175 4; click 670 155 6; shot o1-map-offline
for i in 1 2 3; do click 822 111 2; done; sleep 4; shot o2-map-offline-out
stop o

for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
