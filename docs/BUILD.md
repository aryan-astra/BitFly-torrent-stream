# Build

Use the Qt kit's matching compiler/runtime. Do not mix the machine's arbitrary
MinGW installation with the Qt MinGW kit. Local development uses Qt 6.8.3,
MinGW 13.1, CMake 3.24+, Ninja, Boost 1.86.0 headers and libtorrent 2.0.11.
MSVC 2022 and vcpkg are used by the Windows CI matrix. Dependencies must match
the target architecture. No JavaScript or Python runtime is used by the app.

Install **Qt Shader Tools** for the same 6.8.3 kit. CMake uses the kit's
`qsb.exe` to compile shaders into Qt resources. For an existing MinGW kit
under `C:\Qt`, add the module with [aqtinstall 3.3.0](https://aqtinstall.readthedocs.io/en/v3.3.0/cli.html).
Omit `--noarchives` when installing a fresh Qt kit.

```powershell
python -m aqt install-qt windows desktop 6.8.3 win64_mingw `
  --noarchives --modules qtshadertools --outputdir C:\Qt
```

Local source-dependency build, after obtaining the official dependencies:

```powershell
$env:PATH="C:\Qt\Tools\mingw1310_64\bin;C:\Qt\6.8.3\mingw_64\bin;$env:PATH"
qsb --version  # Expected output is qsb 6.8.3
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.8.3/mingw_64 `
  -DBITFLY_LIBTORRENT_SOURCE=C:/deps/libtorrent `
  -DBITFLY_BOOST_ROOT=C:/deps/boost_1_86_0 `
  -DOPENSSL_ROOT_DIR=C:/deps/openssl
cmake --build build --parallel 4
ctest --test-dir build --output-on-failure
.\build\BitFly.exe
```

Alternatively, provide installed LibtorrentRasterbar through CMAKE_PREFIX_PATH
or the vcpkg toolchain and omit BITFLY_LIBTORRENT_SOURCE/BITFLY_BOOST_ROOT.
Use libtorrent v2.0.11 commit `9d7443f467147d1784fb7516d2a882db1abb5a8b`
with its pinned submodules. OpenSSL enables HTTPS trackers; Qt Network can use
Windows Schannel. Packaging must deploy all discovered DLL dependencies and Qt
plugins. See scripts/package.ps1 and the release guide.

For a local MinGW source build, CMake generates a build-only copy of
libtorrent's `random.cpp` when it finds the affected seed initialization.
The generator stays thread-local, but its seed is destroyed immediately after
initialization to avoid a crash during worker teardown. The dependency checkout
stays unchanged. The MSVC/vcpkg builds do not use this adjustment. MinGW strips
symbols from the Release and MinSizeRel app executables. Use RelWithDebInfo for
debugging.
