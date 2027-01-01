cmake_minimum_required(VERSION 3.10)
if(POLICY CMP0091)
 cmake_policy(SET CMP0091 NEW)
endif()
project(cpusim_core C CXX)
# clang-cl uses the MSVC ABI and UCRT. Apply one consistent static CRT
# selection to every target, including the shared core library, so objects
# never mix DLL-import CRT references with static-runtime executables.
if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
 set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_library(cpusim_core STATIC core/sim.cpp)
target_include_directories(cpusim_core PUBLIC core)
option(CPUSIM_BUILD_TESTS "Build core tests" ON)
if(CPUSIM_BUILD_TESTS)
 enable_testing()
 add_executable(cpusim_test tests/sim_test.cpp)
 target_link_libraries(cpusim_test cpusim_core)
 add_test(NAME cpusim_test COMMAND cpusim_test)

 add_executable(cpusim_help_test tests/help_test.cpp)
 target_include_directories(cpusim_help_test PRIVATE core)
 add_test(NAME cpusim_help_test COMMAND cpusim_help_test)
endif()

option(CPUSIM_BUILD_DESKTOP "Build the portable desktop command-line application" ON)
if(CPUSIM_BUILD_DESKTOP)
 add_executable(cpusim_desktop platform/desktop/main.cpp)
 target_link_libraries(cpusim_desktop PRIVATE cpusim_core)
 set_target_properties(cpusim_desktop PROPERTIES OUTPUT_NAME cpusim)
endif()

option(CPUSIM_BUILD_WPF_NATIVE "Build the native core bridge used by the WPF frontend" OFF)
if(WIN32 AND CPUSIM_BUILD_WPF_NATIVE)
 add_library(cpusim_native SHARED core/sim.cpp platform/windows/native/NativeBridge.cpp)
 target_include_directories(cpusim_native PUBLIC core)
 # Keep the native bridge self-contained: end users should not need to install
 # the Visual C++ redistributable just to load cpusim_native.dll.
 if(MSVC)
  set_property(TARGET cpusim_native PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
 endif()
 set_target_properties(cpusim_native PROPERTIES OUTPUT_NAME cpusim_native)
endif()

option(CPUSIM_BUILD_WINDOWS "Build the native Windows GUI application" OFF)
set(CPUSIM_BUILD_COMMIT "unknown" CACHE STRING "Git commit embedded in the application")
if(WIN32 AND CPUSIM_BUILD_WINDOWS)
 add_executable(CPUSim WIN32 platform/windows/native/WinMain.cpp)
 target_compile_definitions(CPUSim PRIVATE CPUSIM_BUILD_COMMIT="${CPUSIM_BUILD_COMMIT}")
 target_link_libraries(CPUSim PRIVATE cpusim_core comdlg32 gdi32 user32 wininet urlmon bcrypt shell32)
 target_compile_definitions(CPUSim PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
 # Clang-cl uses the Windows/MSVC ABI and CRT, with the static runtime selected
 # for a self-contained executable. No MinGW startup objects or linker flags.
 if(CMAKE_CXX_COMPILER_FRONTEND_VARIANT STREQUAL "MSVC")
  set_property(TARGET CPUSim PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
 endif()
endif()
