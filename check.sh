#!/usr/bin/env bash
# Runs every check that this computer can run: ./check.sh
#
# A check whose tools are missing is skipped and named at the end. Everything it prints goes to
# target/checks/<name>.log, and no window opens. It does not start the phone and Windows
# apps, nor the Mac app on Linux; CI does that for the iOS Simulator and Windows. On Windows, see the steps in .github/workflows/ci.yml.
#
# BLOODY=/path/to/bloody says where Bloody is, when it is not on the PATH.
set -uo pipefail
cd "$(dirname "$0")" || exit 1

root=$PWD
logs=$root/target/checks
cli=$root/target/ichor-cli
bloody=${BLOODY:-bloody}
os=$(uname -s)
failed=() skipped=() names=() pids=()

has() { command -v "$1" >/dev/null 2>&1; }

has blood || { echo "blood is not on the PATH: https://blood-lang.org/"; exit 1; }
case $os in Darwin | Linux) ;; *) echo "This script is for macOS and Linux."; exit 1 ;; esac
rm -rf "$logs" && mkdir -p "$logs" || exit 1

# --- What is checked. Each of these runs in a shell of its own, which stops at the first error.

compiles() { blood check .; }
tests() { blood test; }
build_cli() { blood build ichor.cli.main -o "$cli"; }

# The networking code, against a server that misbehaves on purpose, and one real site.
requests() {
    cd packages/native/check
    local flags="-std=c23 -Wall -Wextra -Werror -fsanitize=address,undefined"
    if [ "$os" = Darwin ]; then
        clang $flags -fobjc-arc ../host/apple.m -x c check.c -framework Foundation -framework AppKit -framework UniformTypeIdentifiers -o "$logs/requests"
    else
        clang $flags ../host/linux.c check.c -lpthread -ldl -o "$logs/requests"
    fi
    python3 server.py &
    server=$!
    trap 'kill $server 2>/dev/null' EXIT
    sleep 2
    kill -0 $server || { echo "the test server did not start; is port 4431 in use?"; exit 1; }
    "$logs/requests" https://blood-lang.org/
}

docs() {
    cd docs
    "$bloody" check --strict
    "$bloody" build --out "$logs/docs"
}

# Compares with the file as it was, not with Git, so that it also works before a commit.
settings() {
    local app
    for app in hello notes; do
        cd "$root/examples/$app"
        cp config.gen.blood "$logs/config.before"
        "$cli" sync
        diff "$logs/config.before" config.gen.blood || {
            echo "config.gen.blood of $app was behind ichor.json. It is up to date now; keep the change."
            exit 1
        }
    done
}

# What `ichor new` writes, with Ichor as it is here, also before a commit.
new_app() {
    local from=$logs/new/ichor version
    version=$(sed -nE 's/^const VERSION: str = "(.*)"$/\1/p' packages/cli/main.blood)
    mkdir -p "$from"
    git ls-files -co --exclude-standard | while IFS= read -r f; do if [ -e "$f" ]; then printf '%s\n' "$f"; fi; done | tar -cf - -T - | tar -xf - -C "$from"
    cd "$from"
    git init -q && git add . && git -c user.name=check -c user.email=check@example.invalid -c commit.gpgsign=false commit -qm check
    git -c tag.gpgsign=false tag "v$version"
    cd ..
    export ICHOR_SOURCE=$from BLOOD_PKG_ALLOW_LOCAL=1
    "$cli" new trial
    cd trial
    blood pkg lock
    blood test
    "$cli" build
}

macos() {
    cd examples/hello
    "$cli" build macos --installer
    # Opened where no window shows it. The app in it has to be whole.
    local at=$logs/dmg
    hdiutil attach -quiet -nobrowse -readonly -noautoopen -mountpoint "$at" "target/ichor/macos-installer/Ichor Hello 0.1.0.dmg"
    trap 'hdiutil detach -quiet "$logs/dmg"' EXIT
    test "$(readlink "$at/Applications")" = /Applications
    codesign --verify --deep --strict "$at/Ichor Hello.app"
    "$at/Ichor Hello.app/Contents/MacOS/app" --headless-render "$logs/macos.png" --frames 30
    test -s "$logs/macos.png"
}

linux() {
    cd examples/hello
    if has dpkg-shlibdeps; then "$cli" build linux --installer; else "$cli" build linux; fi
    test -s target/ichor/linux/com.ichorframework.hello/lib/libwgpu_native.so
    # It has to be still running when the time is up, which `timeout` reports as 124.
    local code=0
    xvfb-run -a timeout 8 target/ichor/linux/com.ichorframework.hello/bin/app || code=$?
    test $code = 124
}

macos_from_linux() {
    cd examples/hello
    "$cli" build macos
    test -s "target/ichor/macos/Ichor Hello.app/Contents/_CodeSignature/CodeResources"
}

windows() {
    cd examples/hello
    "$cli" build windows
    test -s "target/ichor/windows/Ichor Hello.exe"
    if has makensis; then "$cli" build windows --installer; else echo "no installer, because NSIS is not here"; fi
}

ios() { cd examples/hello && "$cli" build ios-sim; }
android() { cd examples/hello && "$cli" build android; }

web() {
    cd examples/hello
    "$cli" build web --release
    python3 "$root/packages/web/check.py" "$chrome" target/ichor/web 'Open the vault'
    # Its buttons show once the answer about its file has come, from the browser's own storage.
    cd ../notes
    "$cli" build web --release
    python3 "$root/packages/web/check.py" "$chrome" target/ichor/web 'Import'
}

# --- Running them.

report() { # name, exit code, seconds
    if [ "$2" = 0 ]; then
        printf 'ok    %-10s %4ss\n' "$1" "$3"
    else
        printf 'FAIL  %-10s %4ss   target/checks/%s.log\n' "$1" "$3" "$1"
        tail -n 25 "$logs/$1.log" | sed 's/^/      /'
        failed+=("$1")
    fi
}

# Not called in an `if` or with `||`: Bash would then ignore `set -e` inside.
run() { # name, function
    local start=$SECONDS
    (set -e; "$2") >"$logs/$1.log" 2>&1
    report "$1" $? $((SECONDS - start))
}

behind() { # name, function: runs next to the others
    (
        start=$SECONDS
        (set -e; "$2")
        code=$?
        echo $((SECONDS - start)) >"$logs/$1.seconds"
        exit $code
    ) >"$logs/$1.log" 2>&1 &
    names+=("$1") pids+=($!)
}

skip() { # name, why
    printf 'skip  %-10s         %s\n' "$1" "$2"
    skipped+=("$1")
}

# Stops a process and all that it started.
stop() {
    local child
    for child in $(pgrep -P "$1"); do stop "$child"; done
    kill "$1" 2>/dev/null
}
interrupted() {
    local pid
    for pid in ${pids[@]+"${pids[@]}"}; do stop "$pid"; done
    echo "Stopped."
    exit 130
}
trap interrupted INT TERM

# These two do not use Blood's build folder, so they run next to the rest.
if ! has clang || ! has python3; then skip requests "needs clang and python3"
else behind requests requests; fi
if ! has "$bloody"; then skip docs "needs Bloody: https://bloodydocs.com/ (or set BLOODY)"
else behind docs docs; fi

# Blood's commands share a build folder, so these run one after the other.
run check compiles
run test tests
run cli build_cli

if [ ${#failed[@]} = 0 ]; then
    run settings settings
    # It has a build folder of its own, so it runs next to the rest.
    if has git; then behind new new_app
    else skip new "needs git"; fi

    if [ "$os" = Darwin ]; then
        run macos macos
        if xcrun --sdk iphonesimulator --show-sdk-path >/dev/null 2>&1; then run ios ios
        else skip ios "needs Xcode with the iOS SDK"; fi
    elif has xvfb-run; then run linux linux
    else skip linux "needs xvfb-run"; fi

    if [ "$os" != Darwin ]; then
        if [ -n "${ICHOR_MACOS_SDK:-}" ] && has rcodesign; then run macos macos_from_linux
        else skip macos "needs Apple's SDK (set ICHOR_MACOS_SDK) and rcodesign"; fi
    fi

    if [ -n "${ICHOR_WINDOWS_SDK:-}" ]; then run windows windows
    else skip windows "needs Microsoft's SDK (set ICHOR_WINDOWS_SDK)"; fi

    if [ -z "${ANDROID_HOME:-${ANDROID_SDK_ROOT:-}}" ] && [ ! -d "$HOME/Library/Android/sdk" ]; then
        skip android "needs the Android SDK (set ANDROID_HOME)"
    elif [ ! -f "$HOME/.android/debug.keystore" ]; then
        skip android "needs ~/.android/debug.keystore"
    else run android android; fi

    chrome=""
    for name in google-chrome chromium chromium-browser "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"; do
        if has "$name"; then chrome=$name; break; fi
    done
    if [ -z "$chrome" ] || ! has python3; then skip web "needs Chrome or Chromium, and python3"
    else run web web; fi
else
    skip example "fix the failures above first"
fi

i=0
while [ $i -lt ${#pids[@]} ]; do
    wait "${pids[$i]}"
    report "${names[$i]}" $? "$(cat "$logs/${names[$i]}.seconds")"
    i=$((i + 1))
done

echo
[ ${#skipped[@]} = 0 ] || echo "Not checked: ${skipped[*]}"
if [ ${#failed[@]} != 0 ]; then echo "Failed: ${failed[*]}"; exit 1; fi
echo "Everything that ran passed, in ${SECONDS}s."
