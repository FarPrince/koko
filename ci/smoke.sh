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

X=$HOME/elsewhere/a/b/Holiday
mkdir -p $X/Beach $P/Many
magick -size 800x600 gradient:"#aa33aa-#111111" $X/one.jpg
magick -size 800x600 gradient:"#3366cc-#eeeeee" $X/Beach/two.jpg
# many made-up pictures with numbers on them, spread over days, to scroll through
for i in $(seq 1 12); do magick -size 400x300 xc:"hsl($((i*29)),60%,45%)" -gravity center -pointsize 90 -annotate 0 $i /tmp/c$i.jpg; done
for i in $(seq 1 1500); do d=$P/Many/set$((i%30)); mkdir -p $d; cp /tmp/c$((i%12+1)).jpg $d/p$i.jpg; exiftool -v0 >/dev/null 2>&1; touch -d "2026-12-$((i%28+1)) 12:00" $d/p$i.jpg; done
printf '[General]\nAddedFolders=%s\n' "$X" > $HOME/.config/kokorc
wheel() { xdotool mousemove 700 500; for n in $(seq 1 $1); do xdotool click 5; sleep 0.1; done; }
count() { sqlite3 $HOME/.local/share/koko/fstracker.sqlite3 "select count(*) from files"; }

start s 12
wheel 25; sleep 1; echo "count $(count)"; shot j1-scrolled-while-indexing
sleep 12; echo "count $(count)"; shot j2-twelve-seconds-later
sleep 90
cp /tmp/c1.jpg $P/Many/set1/new.jpg; sleep 8; shot j3-after-new-file
click 100 125; wheel 8; sleep 2; shot j4-folders-scrolled
cp /tmp/c2.jpg $P/Many/set2/new.jpg; sleep 8; shot j5-folders-after-new-file
click 40 775 3; shot j6-collapsed
click 24 775 3; shot j7-expanded
click 40 775 3; stop s
start s2 15; shot j8-collapsed-after-restart; stop s2

for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
