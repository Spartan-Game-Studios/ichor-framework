---
title: iOS
description: Build for the Simulator and for a device.
---

You need a Mac with Xcode. Ichor aims for iOS 17.4 and later.

```sh
ichor build ios-sim
xcrun simctl install booted "target/ichor/ios-sim/My App.app"
xcrun simctl launch booted com.example.myapp
```

`ichor build ios` makes the same for a device. It is not signed: sign it with your own identity and provisioning profile before you
install it.

## How it works

The app becomes a static library, and Blood's `BloodViewController` draws it with Metal. The command line writes the code that connects
the two, so an app has no code of its own for iOS.
