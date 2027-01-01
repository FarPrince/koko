#!/bin/bash
# Temporary: reads invented contacts through a real Akonadi server
export QT_QPA_PLATFORMTHEME=kde QT_FORCE_STDERR_LOGGING=1
OUT=/tmp/shots; mkdir -p $OUT ~/.config/akonadi ~/.local/share/contacts
printf '[%%General]\nDriver=QSQLITE\n' > ~/.config/akonadi/akonadiserverrc
i=0; for n in "Ada Example" "Adam Sample" "Grace Placeholder" "Alan Madeup"; do i=$((i+1)); printf 'BEGIN:VCARD\r\nVERSION:3.0\r\nUID:t%s\r\nFN:%s\r\nN:%s;%s;;;\r\nEND:VCARD\r\n' $i "$n" "${n#* }" "${n% *}" > ~/.local/share/contacts/t$i.vcf; done
Xvfb :98 -screen 0 1280x800x24 >/dev/null 2>&1 & sleep 2; export DISPLAY=:98
cat > /tmp/inner.sh <<'IN'
akonadictl start >/tmp/akonadi.log 2>&1; sleep 15; akonadictl status
qdbus6 org.freedesktop.Akonadi.Control /AgentManager org.freedesktop.Akonadi.AgentManager.createAgentInstance akonadi_contacts_resource; echo "create=$?"
sleep 15
qdbus6 org.freedesktop.Akonadi.Control /AgentManager org.freedesktop.Akonadi.AgentManager.agentInstances
qdbus6 org.freedesktop.Akonadi.Resource.akonadi_contacts_resource_0 /Settings | grep -i path
qdbus6 org.freedesktop.Akonadi.Resource.akonadi_contacts_resource_0 /Settings org.kde.Akonadi.Contacts.Settings.path
qdbus6 org.freedesktop.Akonadi.Control /AgentManager org.freedesktop.Akonadi.AgentManager.agentInstanceSynchronize akonadi_contacts_resource_0
sleep 10
KOKO_CONTACT_PROBE=1 timeout 30 koko > /tmp/probe.log 2>&1 &
sleep 20; import -window root /tmp/shots/c1-names.png; wait
akonadictl stop; sleep 5
# Without Akonadi the field still opens, with nothing suggested
KOKO_CONTACT_PROBE=1 timeout 20 koko > /tmp/probe2.log 2>&1 &
sleep 14; import -window root /tmp/shots/c2-no-akonadi.png; wait
IN
dbus-run-session -- bash /tmp/inner.sh 2>/dev/null > /tmp/inner.out
echo "===== setup"; head -30 /tmp/inner.out
echo "===== with akonadi"; grep "CONTACTS\|qrc:" /tmp/probe.log
echo "===== without"; grep "CONTACTS\|qrc:" /tmp/probe2.log; pgrep -a akonadiserver || echo "no akonadi server left"
grep -i "error\|fail" /tmp/akonadi.log | head -5
for f in $OUT/c*.png; do echo "=====IMG $(basename $f .png)"; magick "$f" -resize 800x -quality 55 jpg:- | base64; echo "=====END"; done
