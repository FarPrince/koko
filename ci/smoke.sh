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

index() { echo "== indexed after $1"; sqlite3 $HOME/.local/share/koko/fstracker.sqlite3 "select url from files order by url"; echo "== config"; grep -A3 "^\[General\]" $HOME/.config/kokorc; }

mkdir -p $P/Many
for i in $(seq 1 12); do magick -size 2000x1500 plasma:fractal -gravity center -pointsize 300 -annotate 0 $i /tmp/c$i.jpg; done
for i in $(seq 1 3000); do d=$P/Many/set$((i%30)); mkdir -p $d; cp /tmp/c$((i%12+1)).jpg $d/p$i.jpg; done
openbox >/dev/null 2>&1 & sleep 2
stored() { sqlite3 $HOME/.local/share/koko/imageData.sqlite3 "select count(*) from files"; }
close_app() { t0=$(date +%s%N); wmctrl -c Gallery || echo "wmctrl failed"; for n in $(seq 1 150); do kill -0 $APP 2>/dev/null || break; sleep 0.2; done; kill -0 $APP 2>/dev/null && echo "STILL RUNNING after 30s" || echo "closed in $(( ($(date +%s%N)-t0)/1000000 )) ms"; }

start k 5
echo "stored at first close: $(stored)"; wmctrl -l
close_app; echo "stored after close: $(stored)"
stop k
start l 5
echo "stored 8s after restart: $(stored)"; sleep 10; echo "stored 18s after restart: $(stored)"
for n in $(seq 1 40); do [ "$(stored)" -ge 3000 ] && break; sleep 3; done; echo "stored at the end: $(stored), waited $((n*3))s more"
click 100 175 4; shot k1-collections
click 72 779 4; click 24 779 3; shot k2-collapsed
xdotool windowsize $WID 700 800; sleep 4; shot k3-medium
close_app
stop l

for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
