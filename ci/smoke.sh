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
magick -size 1200x800 gradient:"#2288cc-#eedd88" $P/Trips/Munich/b.jpg
exiftool -q -overwrite_original -DateTimeOriginal="2026:12:27 09:05:00" -GPSLatitude=53.551 -GPSLatitudeRef=N -GPSLongitude=9.993 -GPSLongitudeRef=E $P/Trips/Munich/b.jpg
mkdir -p $P/Many; magick -size 640x480 gradient:"#444444-#999999" /tmp/tiny.jpg
for i in $(seq 1 15000); do cp $P/Trips/Munich/a.jpg $P/Many/$i.jpg; done

export START_ARG=
count() { echo "read after $1: $(sqlite3 $HOME/.local/share/koko/imageData.sqlite3 "select count(*) from files" 2>&1)"; }
start p 3; shot p1-progress; count p1; sleep 6; shot p2-progress; count p2
click 88 779 2; shot p3-collapsed; click 27 779 2
sleep 240; shot p4-idle; count p4
stop p
ls $HOME/.local/share/koko
rm -rf $P/Many

export START_ARG=$P/Trips/Munich/a.jpg
start v 25; shot v1-viewer
xdotool key i; sleep 6; shot v2-details
eval $(xdotool getwindowgeometry --shell $WID); echo "window at $X,$Y $WIDTH x $HEIGHT"
TOP=$((Y + 800 - 152))
xdotool mousemove 400 $TOP; sleep 1; xdotool mousedown 1; for d in 20 40 60 80; do xdotool mousemove 400 $((TOP + d)); sleep 0.3; done; xdotool mouseup 1; sleep 3
shot v3-small-strip; grep -i filmstrip $HOME/.config/kokorc
click 1100 $((Y + 340)) 12; shot v4-map
click 21 $((Y + 22)) 5; shot v5-back
xdotool key Right; sleep 6; shot v6-no-offset
stop v

for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
