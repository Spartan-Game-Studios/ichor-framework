#!/bin/sh
# Writes ../ichor.dex from IchorActivity.java, so that building an app needs no Java compiler.
# With --check it only says whether the file is up to date. Needs a JDK and ANDROID_HOME.
set -eu
cd "$(dirname "$0")"
sdk=${ANDROID_HOME:-$HOME/Library/Android/sdk}
tools="$sdk/build-tools/36.1.0"
jar="$sdk/platforms/android-36/android.jar"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
"${JAVAC:-javac}" -nowarn -source 8 -target 8 -g:none -bootclasspath "$jar" -d "$out" com/ichorframework/IchorActivity.java 2>"$out/log" || { cat "$out/log"; exit 1; }
"$tools/d8" --release --min-api 28 --lib "$jar" --output "$out" "$out"/com/ichorframework/*.class
if [ "${1:-}" = --check ]; then cmp "$out/classes.dex" ../ichor.dex; else cp "$out/classes.dex" ../ichor.dex; fi
