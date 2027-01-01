#!/bin/bash
# Temporary: details panel, wheel scrolling, tile shapes, map pins, offline map, naming
export PATH=$PATH:/usr/bin/vendor_perl QT_QPA_PLATFORMTHEME=kde QT_FORCE_STDERR_LOGGING=1
OUT=/tmp/shots; D=$HOME/.local/share/koko; mkdir -p $OUT $HOME/.config
cp /usr/share/color-schemes/BreezeDark.colors $HOME/.config/kdeglobals
python3 -I ci/round.py lib
Xvfb :99 -screen 0 1400x900x24 >/dev/null 2>&1 & sleep 2; export DISPLAY=:99
openbox >/dev/null 2>&1 & sleep 2
click() { xdotool mousemove $1 $2 click 1; sleep ${3:-3}; }
shot() { import -window root $OUT/$1.png; kill -0 $APP 2>/dev/null && echo "alive after $1" || echo "APP DIED before $1"; }
start() {
  dbus-run-session -- env QT_QPA_PLATFORM=xcb koko > /tmp/$1.log 2>&1 &
  sleep ${2:-20}
  APP=$(pgrep -x koko | head -1); WID=$(xdotool search --onlyvisible --pid $APP | head -1); xdotool windowsize $WID 1280 800; xdotool windowmove $WID 0 0; sleep 4
}
stop() { kill -TERM $APP; sleep 4; kill -KILL $APP 2>/dev/null; sleep 2; echo "===== QML $1"; grep -E "qrc:|TypeError|ReferenceError|Unable to assign|localmap" /tmp/$1.log | sort | uniq -c | head -15; }

start a 30; shot g1-grid
xdotool mousemove 700 500; xdotool click 5; sleep 2; shot g2-one-notch
for i in 1 2 3 4 5 6; do xdotool click 4; done; sleep 2
xdotool keydown ctrl; xdotool click 5 click 5 click 5; xdotool keyup ctrl; sleep 3; shot g3-ctrl-wheel
# open the first picture, show details, drag the panel's edge
click 250 130 5; xdotool key i; sleep 3; shot d1-details
xdotool mousemove 919 400; sleep 1; xdotool mousedown 1; for x in 880 820 760 700; do xdotool mousemove $x 400; sleep 0.3; done; xdotool mouseup 1; sleep 2; shot d2-wider
grep -i detailsWidth $HOME/.config/kokorc
stop a
# a person with one face, to name from the People page
sqlite3 $D/faces.sqlite3 "insert into people(id,name) values(1,''); insert into faces(imageUrl,bx,by,bw,bh,embedding,personId) values('$HOME/Pictures/Trips/n00.jpg',0.2,0.2,0.5,0.5,zeroblob(512),1)"; sqlite3 $D/faces.sqlite3 "select * from people; select count(*) from faces"
echo "127.0.0.1 tile.openstreetmap.org" >> /etc/hosts; rm -rf $HOME/.cache/QtLocation
start m 15; click 100 175 4; shot c1-collections
click 260 155 8; click 104 229 3; shot n1-people; xdotool type "Test Person"; xdotool key Return; sleep 3; shot n2-named; sqlite3 $D/faces.sqlite3 "select id, name from people"
stop m
ls -l /usr/local/share/koko/world.pmtiles /usr/share/koko/world.pmtiles 2>/dev/null
start n 15; click 100 175 4; click 670 155 8; shot m2-map-live-off
click 822 111 2; click 822 111 5; shot m3-map-local-out
for i in 1 2 3 4; do click 822 70 1; done; xdotool mousemove 400 400; sleep 5; shot m4-map-local-in
stop n
sed -i '/tile.openstreetmap.org/d' /etc/hosts 2>/dev/null || { grep -v tile.openstreetmap /etc/hosts > /tmp/h; cat /tmp/h > /etc/hosts; }
rm -rf $HOME/.cache/QtLocation
start o 15; click 100 175 4; click 670 155 10; shot m5-map-live-on
stop o
cat $HOME/.config/kokorc | head -20
echo "=====SHOTS"; for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
