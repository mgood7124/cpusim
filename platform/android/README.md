# Android N (API 24) port

Target Android 7.0/API 24. The portable simulation engine is shared from `../../core`; build it as a CMake NDK library and provide a Java Canvas frontend for touch editing and status/debug controls.

The current branch does not yet include the Android Activity, JNI bridge, or APK packaging. Those are explicit remaining tasks; the core itself avoids APIs newer than C++11 and uses fixed-size storage for older devices.

Recommended Android Studio configuration: `minSdk 24`, `targetSdk` appropriate to the installed build tools, NDK CMake, and Java Canvas rendering (no Vulkan dependency).
