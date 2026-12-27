# Android N (API 24+) application

This is a native Android application project with a Java Canvas frontend and a shared C++11 simulation engine connected through JNI.

## Build

Install Android SDK, NDK, CMake 3.22.1 and Gradle 8.7, then:

```sh
gradle -PgitCommit=local assembleDebug
```

The APK is written to `app/build/outputs/apk/debug/app-debug.apk`. The GitHub Actions workflow builds the APK for ARM64, ARMv7, x86 and x86-64.

## Included

- Touch controls for two logic inputs.
- Run/pause, single-step, reverse-step and reset.
- Circuit rendering and tick/status display.
- Startup release check against the repository's latest GitHub release.
- User-confirmed APK download, SHA-256 verification and Android package-installer handoff.

Android's package installer may require the user to grant permission to install apps from CPUSim. The app never silently installs an update. CI enables the updater only for APKs signed with a stable release key. Configure the repository Actions secrets `ANDROID_KEYSTORE_BASE64`, `ANDROID_KEYSTORE_PASSWORD`, `ANDROID_KEY_ALIAS`, and `ANDROID_KEY_PASSWORD`. Without them, CI emits a debug-only artifact and suppresses release publishing; this avoids offering an update signed by a different ephemeral debug key.

## Remaining work

The current screen is a starter circuit demonstration, not yet a full canvas editor. Drag/drop placement, wire drawing, custom-chip hierarchy UI, save/load, a rolling SPS meter and debugger watchpoints remain to be implemented.
