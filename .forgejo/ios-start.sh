#!/usr/bin/env bash
# Starts the built example in a simulator of its own, without a window, and removes that again.
# It fails when the app does not keep running.
set -euo pipefail
runtime=$(xcrun simctl list runtimes available -j | jq -r '[.runtimes[] | select(.platform == "iOS")][-1].identifier')
type=$(xcrun simctl list runtimes available -j | jq -r --arg r "$runtime" '[.runtimes[] | select(.identifier == $r).supportedDeviceTypes[] | select(.productFamily == "iPhone")][-1].identifier')
id=$(xcrun simctl create ichor-ci "$type" "$runtime")
trap 'xcrun simctl shutdown "$id" 2>/dev/null || true; xcrun simctl delete "$id"' EXIT
xcrun simctl bootstatus "$id" -b >/dev/null
xcrun simctl install "$id" "target/ichor/ios-sim/Ichor Hello.app"
xcrun simctl launch "$id" com.ichorframework.hello
sleep 5
xcrun simctl io "$id" screenshot target/ios.png
xcrun simctl terminate "$id" com.ichorframework.hello
echo "the example kept running"
