# FutoXBoard Linux port (R01)

This fork is being modified for non-commercial research on ParallaXis / Plasma Mobile. Original FUTO notices, payment functionality and LICENSE.md remain intact. No upstream submission is intended. Distribution must comply with the FUTO Source First License and individual dependency/model licenses; do not distribute an incomplete payment integration as a replacement for the original application.

## Existing portable code

- `native/jni/CMakeLists.txt`: EXT_BUILD=ON builds jni_latinime_common_static with a host JDK/JNI headers.
- `native/jni/NativeFileList.cmake`: dictionary, typing and legacy gesture suggestion code, GGML/Whisper/language model and SentencePiece.
- `java/assets/futo-swipe`: separate model submodule; its actual runtime/API and license require verification. Do not confuse legacy gesture code with the new FUTO Swipe engine.
- `java/assets/layouts`: existing layout submodule, to be parsed rather than redrawn.
- Android application and Compose UI remain unchanged. The host static library is not yet a usable keyboard.

## First build gate

On a Linux host with CMake >=3.22, C/C++ compiler and JDK:

    export JAVA_HOME=/path/to/host/jdk
    cmake -S native/jni -B build/linux-core -DEXT_BUILD=ON -DCMAKE_BUILD_TYPE=Release
    cmake --build build/linux-core --target jni_latinime_common_static --parallel 2

CI attempts this gate on x86_64 and native ARM64. No APK or model download is necessary for the initial source compilation gate, unless a build failure demonstrates otherwise. No release artifacts are published.

## Architecture (proposed, not implemented)

1. Portable engine facade: dictionary and suggestion API, UTF-8/Unicode conversion, no Java VM dependency at runtime; audit JNI references and link a real host executable.
2. Linux input method: Qt Quick frontend and compositor-supported Wayland input-method integration for Plasma Mobile. Confirm installed KWin protocol support and activation lifecycle before selecting the exact backend. No privileged global input injection or keyboard capture.
3. Original FUTO layout, gesture engine, multilingual RU/UK/EN and model loading with explicit dependency provenance. Benchmark CPU-first on Snapdragon 855; voice input after microphone support is validated.
4. Privacy: no typed-text telemetry, no password-field suggestions/history, no unnecessary network calls, no unsolicited clipboard reads.
5. Preserve original payment functionality and legal notices; resolve native equivalent before distributing modified application.

## Acceptance

R01 is a build-probe only. R02: linked native engine and deterministic dictionary tests. R03: Qt/Wayland test client and activation/deactivation, Unicode commit, deletion, cursor and sensitive-field tests. R04: actual FUTO Swipe and language-model integration. R05: Pixel 4 XL acceptance, memory/latency and comparison with original FUTO on Android. Existing keyboard remains installed until the replacement passes acceptance.
