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
- Save and load buttons for the current circuit in app-private storage. The portable file format preserves gate layout, connections, values and debugger markers.
- Startup release check against the repository's latest GitHub release.
- User-confirmed APK download, repository-host URL restriction, SHA-256 verification and Android package-installer handoff. The update prompt identifies `mgood7124/cpusim` as the claimed publisher and explains that a checksum from the same release is not independent authenticity proof.

Android's package installer may require the user to grant permission to install apps from CPUSim. The app never silently installs an update. CI enables the updater only for APKs signed with a stable release key. Configure the single repository Actions secret `CPUSIM_KEYSTORE_PASSWORD` with a strong, persistent password. On first use, CI generates an RSA keystore and stores an GPG AES-256 encrypted backup in the dedicated prerelease `cpusim-signing-key` as `cpusim-signing-keystore.jks.gpg`. Future builds restore the same key; if the release asset is absent, CI generates a replacement and uploads a new encrypted backup. Keep the password stable and securely backed up. A replacement signing key cannot update APKs installed with the previous key. The password must remain a GitHub secret and must not be committed to source. Without the secret, CI emits a debug-only artifact and suppresses release publishing.

## Known limitations shown in the app UI

- The Android editor is a basic circuit demo; it has no full drag-and-drop palette or visual nested-chip hierarchy editor.
- The PSP build is a controller-driven demo, not feature-parity with Android.
- SHA-256 verifies that the downloaded APK matches the release manifest, not that the publisher or build process is independently authenticated.

## Remaining work

The current screen is a starter circuit demonstration, not yet a full canvas editor. Drag/drop palette placement, custom-chip hierarchy UI and a richer watchpoint editor remain to be implemented.
