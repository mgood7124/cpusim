# Native Windows build

The Windows application is a native x64 Win32/C++ executable. It links the same portable simulator core used by the Android, PSP, and desktop targets; no .NET or WPF runtime is required.

## Build

From a Visual Studio 2022 Developer PowerShell:

```powershell
cmake -S . -B build -A x64 -DCPUSIM_BUILD_TESTS=ON -DCPUSIM_BUILD_DESKTOP=OFF -DCPUSIM_BUILD_WINDOWS=ON
cmake --build build --config Release --parallel
```

The executable is `build/Release/CPUSim.exe`. The build uses the static MSVC runtime so the executable does not require a separately installed Visual C++ redistributable.

The app provides Open/Save project dialogs, Run/Pause, Step, Reset, simulation/memory metrics, a resizable circuit viewport, and Desktop/PSP/Android window presets. Middle/right mouse drag and wheel navigation can be added as the native editor evolves; the current native shell focuses on stable simulation controls and rendering.
