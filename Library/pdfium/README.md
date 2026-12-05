# PDFium

Prebuilt PDFium libraries, used by ConPianist to draw PDF scores (`Source/Main/PdfDocument.cpp`).
Only the Windows (x64) and iOS (device, arm64) builds are included; on the other platforms the
program is built without PDF support (`CONPIANIST_PDFIUM` is not defined there).

- Source: [bblanchon/pdfium-binaries](https://github.com/bblanchon/pdfium-binaries), release
  chromium/8193 (PDFium 160.0.8193.0), without V8 and XFA.
- `include/` – the public headers (identical in both archives).
- `win-x64/` – `pdfium.dll` and its import library `pdfium.dll.lib` (from `pdfium-win-x64.tgz`).
  The post-build step of the Visual Studio exporter copies the DLL next to the program.
- `ios-arm64/pdfium.framework` – from `pdfium-ios-device-arm64.tgz` (`lib/pdfium.framework`).
  The iOS exporter links it (Extra Custom Frameworks), and its post-build script copies it into
  the app (and signs it when the build is signed). Projucer's Embedded Frameworks option is not
  used: the signing step it adds expects the macOS folder layout (`Versions`), which an iOS
  framework does not have.
- `LICENSE` – the license of pdfium-binaries (MIT); `licenses/` – the licenses of PDFium (BSD)
  and of the libraries built into it.

## Updating

1. Download `pdfium-win-x64.tgz` and `pdfium-ios-device-arm64.tgz` of the same release.
2. Replace `include/`, `win-x64/` (`bin/pdfium.dll`, `lib/pdfium.dll.lib`),
   `ios-arm64/pdfium.framework`, `LICENSE` and `licenses/` with the files of the archives.
3. Update the release number above, then rebuild on Windows and run the iOS build.
