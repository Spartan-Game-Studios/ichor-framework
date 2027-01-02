#!/bin/sh
# Installs the example's package on a system that has nothing for it, uses it and takes it away.
# It changes the system, so run it in a container:
#   docker run --rm -v "$PWD:/w" ubuntu:24.04 sh /w/packages/cli/install.sh /w/PACKAGE.deb [PICTURE.png]
set -eu
export DEBIAN_FRONTEND=noninteractive
id=com.ichorframework.hello
ok() { echo "ok    $1"; }

apt-get update -qq
! find / -xdev -name 'libwgpu_native*' 2>/dev/null | grep -q . || { echo "this system has wgpu already"; exit 1; }
apt-get install -yqq "$1" >/tmp/apt.log 2>&1 || { tail -30 /tmp/apt.log; exit 1; }
ok "it installs, with what it needs"
! ldd /usr/lib/$id/bin/app | grep 'not found' || exit 1
ok "every library is there"
# Another account than the one that installed it.
apt-get install -yqq --no-install-recommends xvfb xauth desktop-file-utils imagemagick >/dev/null 2>&1
desktop-file-validate /usr/share/applications/$id.desktop
ok "the menu entry is good"
useradd -m person
cat >/tmp/use.sh <<'USE'
"$(sed -n 's/^Exec=//p' /usr/share/applications/com.ichorframework.hello.desktop)" & app=$!
sleep 8
kill -0 $app || { echo "the app stopped"; exit 1; }
import -window root /tmp/picture.png
kill $app
USE
su person -c "cd && xvfb-run -a -s '-screen 0 800x800x24' sh /tmp/use.sh"
ok "it runs"
colors=$(identify -format %k /tmp/picture.png)
[ "$colors" -gt 50 ] || { echo "the window is empty: $colors colours"; exit 1; }
ok "it draws: $colors colours"
[ -z "${2:-}" ] || cp /tmp/picture.png "$2"
apt-get purge -yqq $id >/dev/null 2>&1
[ ! -e /usr/lib/$id ] && [ ! -e /usr/share/applications/$id.desktop ]
ok "nothing is left after"
