# Windows x64 · Experimental preview

**Verification** · A Windows x86-64 PE built with Clang/MinGW, Qt 6.12.1 and SDL 3.4.22 passed `mirrors.exe --smoke` under isolated Wine/Xvfb. Native Windows, MSVC and CI artifact deployment remain unverified.

[CI and portable ZIP](https://github.com/Niyaziutku/Mirrors/actions/workflows/windows.yml) · Use an artifact from a **successful** run. Extract the whole directory before opening mirrors.exe. The ZIP contains dynamic Qt and SDL libraries. The Microsoft Visual C++ 2015–2022 x64 runtime may be required. No registry or EXE association changes are made. Library data is saved under the Windows user’s local app data folder.

Choose **+ EXE** for a trusted native Windows executable. Steam takes a numeric app ID and your steam.exe. GOG and Epic take a game ID and your installed Heroic.exe. Sign in through the client. Enter or A launches, F11 or Start toggles fullscreen. Remove entry only removes metadata. Windows does not yet have the Linux library importer, themes, emulator settings or launch profiles. This is a separate native UI, with no Proton, Wine, UMU, systemd or KDE dependency.

**Windows önizlemesi** için başarılı Actions çalışmasının ZIP dosyasını tamamen aç. **+ EXE** ile yerel Windows uygulaması ekle. Steam oyun kimliği ile steam.exe, GOG ve Epic için oyun kimliği ile Heroic.exe seç. Oturumu istemcide aç. Enter veya A ile başlat, F11 veya Start ile tam ekrana geç. Kaldırma yalnızca liste kaydını siler. Bu ilk portta Linux’taki tema, içe aktarma, emülatör ve profil ekranları yok.

## Build

Use MSVC x64 with CMake, Qt 6 Widgets and SDL 3. Configure with `cmake -S . -B build -A x64` using the Qt and SDL CMake package directories, then `cmake --build build --config Release`. The CI workflow builds and runs `mirrors.exe --smoke` in the staged folder before uploading. The test opens a window, checks deduplication and validates client arguments without executing a game.

[Qt 6.8.3 source](https://download.qt.io/archive/qt/6.8/6.8.3/single/) · [Qt licensing](https://www.qt.io/licensing/open-source-lgpl-obligations) · [SDL 3.2.28 source and license](https://github.com/libsdl-org/SDL/tree/release-3.2.28). Shared libraries may be replaced with compatible builds.
