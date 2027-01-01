#!/bin/bash
# Temporary: speed and memory on a library of 28,500 pictures
export PATH=$PATH:/usr/bin/vendor_perl QT_QPA_PLATFORMTHEME=kde QT_FORCE_STDERR_LOGGING=1
P=$HOME/Pictures; OUT=/tmp/shots; mkdir -p $OUT $P $HOME/.config
cp /usr/share/color-schemes/BreezeDark.colors $HOME/.config/kdeglobals
nproc; time python3 -I ci/genlib.py $P
Xvfb :99 -screen 0 1400x900x24 >/dev/null 2>&1 & sleep 2; export DISPLAY=:99
openbox >/dev/null 2>&1 & sleep 2
now() { date +%s%3N; }
db() { sqlite3 $HOME/.local/share/koko/imageData.sqlite3 "$1" 2>/dev/null; }
cpu() { awk '{print int(($14+$15)/100)}' /proc/$APP/stat; }
mem() { awk '/VmHWM|VmRSS|RssAnon/{printf "%s %d MB  ", $1, $2/1024}' /proc/$APP/status; echo; }
start() {
  echo "MARK $1-launch $(now)"
  dbus-run-session -- env QT_QPA_PLATFORM=xcb koko > /tmp/$1.log 2>&1 &
  RUN=$!
  for i in $(seq 100); do APP=$(pgrep -x koko | head -1); [ -n "$APP" ] && break; sleep 0.1; done
  WID=$(timeout 60 xdotool search --sync --onlyvisible --pid $APP 2>/dev/null | head -1); echo "MARK $1-window $(now)"
  xdotool windowsize $WID 1280 800; xdotool windowmove $WID 0 0
}
idle() { # until the app uses under half a core for 10 s
  local last=$(cpu) n
  for i in $(seq 360); do sleep 10; n=$(cpu); echo "  cpu ${n}s  sizes $(db 'select count(*) from sizes')  positions $(db 'select count(*) from positions')  $(mem)"; [ $((n-last)) -lt 5 ] && break; last=$n; done
  echo "MARK $1-idle $(now) cpu $(cpu)s"; mem
}
stop() { kill -TERM $APP; sleep 5; kill -KILL $APP 2>/dev/null; sleep 2; }

echo "##### first scan"; start scan; idle scan; stop
echo "##### warm start"; start warm; sleep 5; idle warm
echo "##### scroll"
echo "MARK wheel $(now)"; c=$(cpu); xdotool mousemove 700 500; for i in $(seq 150); do xdotool click 5; sleep 0.05; done; sleep 3
echo "MARK drag $(now) wheel-cpu $(($(cpu)-c))s"; c=$(cpu); xdotool mousemove 1276 90 mousedown 1; for y in $(seq 100 10 780); do xdotool mousemove 1276 $y; sleep 0.08; done; xdotool mouseup 1; sleep 5
echo "MARK scrolled $(now) drag-cpu $(($(cpu)-c))s"; mem; import -window root $OUT/s1-scrolled.png
echo "##### map"
xdotool mousemove 100 175 click 1; sleep 5; echo "MARK collections-shot $(now)"; import -window root $OUT/s2-collections.png
echo "MARK map $(now)"; xdotool mousemove 670 155 click 1; sleep 12; echo "MARK map-end $(now)"; mem; import -window root $OUT/s3-map.png
stop
echo "##### open a picture from outside"
dbus-run-session -- env QT_QPA_PLATFORM=xcb koko $P/2016/p00001.jpg > /tmp/open.log 2>&1 &
sleep 15; import -window root $OUT/s4-open.png; pkill -TERM -x koko; sleep 3
echo "===== open"; grep "qrc:\|TypeError\|Error" /tmp/open.log | sort | uniq -c | head
for f in scan warm; do echo "===== PERF $f"; grep -h "PERF" /tmp/$f.log | sed 's/^qml: //' | awk '{n[$2]++; s[$2]+=$3; if($3>m[$2])m[$2]=$3} END{for(k in n) printf "%-12s count %d total %d ms max %d ms\n", k, n[k], s[k], m[k]}'; done
echo "===== warm events"; grep -h PERF /tmp/warm.log | sed 's/^qml: //' | awk '$3>40 || $2=="start"' | head -150
grep -h "qrc:\|TypeError" /tmp/warm.log | sort | uniq -c | head
for f in $OUT/*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -crop 1280x800+0+0 -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
