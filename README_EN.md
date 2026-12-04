# lw.Web2Android

English | [简体中文](README.md)

Package a local static Web project—HTML, Vue, React, Vite, and similar—or a remote URL as an installable Android APK.

`lw.Web2Android` targets Windows 10/11 x64 and provides both a native GUI and a CLI. End users do not need Android Studio, Gradle, a full Android SDK, or a full JDK. After the user accepts the Android SDK License, the first-run initializer downloads a locked minimal toolchain from official sources and keeps it beside the application for reuse.

## GUI preview

<p align="center">
  <img src="assets/lw-Web2Android-GUI.jpg" alt="lw.Web2Android GUI" width="680">
</p>

## Features

- Local static website and remote URL modes;
- native high-DPI Windows GUI with background builds and a fixed-size two-column layout;
- side-by-side source and application settings, with a self-contained project-support QR area in the left column;
- a unified product icon for both Windows executables and the GUI title bar, plus direct GitHub project and latest-release buttons below the QR code;
- precompiled Android Runtime DEX, so Java is not rebuilt per project;
- complete AAPT2, ZIP assembly, `zipalign`, and `apksigner` pipeline;
- independent, reusable RSA-3072 signing identity per package name;
- DPAPI-encrypted private keys and password-protected PFX/P12 backups;
- machine-readable APK, certificate, Runtime, and toolchain metadata;
- Runtime config-schema, DEX-size, and SHA-256 consistency validation, rejecting stale or mixed Runtime files before APK assembly;
- readable toolchain-initialization workspaces, automatic short-drive fallback for long paths, and stage-aware diagnostics;
- rotating logs for both the Windows Packer and Android Runtime;
- standard `<input type="file">` system picker, full-resolution `capture`, and Android `DownloadManager` support;
- optional offline export of text and Blob files to Downloads or the system Save As picker, plus a separate public Downloads option for HTTP/HTTPS. [HTML example](samples/file-transfer/README.md)
- HTML5 video fullscreen with Back-button exit and orientation changes;
- legacy fixed-width pages without a mobile viewport use Wide Viewport and Overview Mode for fit-to-width scaling, without layout reflow;
- CLI/project.json supports square PNG app icons and converts them to five Android Launcher mipmap densities; the bundled default icon is used when the GUI does not specify one;
- non-fatal external custom-scheme handling that preserves the current WebView;
- local Web apps can receive text shared by other apps and register as an Android handler for text, configuration, and source-code files;
- GitHub Actions builds the Runtime, Packer, GUI, and a real React/Vite demo.

Current version: `v0.2.16`<br>
Android: `minSdk 23`, `targetSdk 35`

## What's new in v0.2.16

- Local Web pages can export UTF-8 text or Blobs through `LwFileSave` to public Downloads or the system Save As picker.
- HTTP/HTTPS downloads have a separate public Downloads option and show completion or failure in the app.
- JSON export with Chinese text, PNG Save As, and network downloads passed device testing. The distribution includes a test APK and [HTML examples](samples/file-transfer/README.md).
- Use the matching `toolchain/runtime/` and `runtime-v6.zip` bundled with the upgrade.

## What's new in v0.2.15

- Addresses the system Back compatibility reported in [Issue #3](https://github.com/lxw112190/lw.Web2Android/issues/3): uses platform callbacks on Android 13+ and retains legacy support;
- prioritizes exiting video fullscreen, then WebView history, then default system behavior at the root; removes duplicate key interception;
- updates callbacks as page history, SPA History/Hash routes and fullscreen state change; logs decisions and history indices without inventing frontend history;
- rejects pairing the new Manifest with an old DEX. Replace both `toolchain/runtime/` and `runtime-v6.zip` from this release; other unchanged toolchain components can be reused;
- adds eight navigation-policy tests, Manifest/Runtime compatibility regression coverage, and a `samples/back-navigation/` test APK. CI passed; reporter confirmation of the original scenario is still needed.

## What's new in v0.2.14

- Fixes image selections not reaching the page by reading both `Intent.data` and `ClipData`, including one image selected in multiple mode;
- merges and deduplicates both channels while retaining the 20-file limit and content-URI-only policy; HTML can keep `multiple`;
- distinguishes accepted, canceled, non-success, empty and filtered results without logging full file paths or image contents;
- adds nine picker-result regression tests; the fix passed CI and a multiple-image selection test on a physical OPPO Android 16 device;
- replace both `toolchain/runtime/` and `toolchain/runtime-v6.zip` when upgrading. Runtime Version remains 6, so the number alone cannot identify the new DEX. Other unchanged locked toolchain components can be reused without downloading again.

## What's new in v0.2.13

- Initialization workspaces now use `%TEMP%\lw.Web2Android\toolchain-xxxxxxxx` instead of long full-GUID directory names;
- relatively long temporary paths automatically try a short `subst` drive and remove it afterward, while restricted enterprise environments safely fall back to the original path;
- extracted JRE and Android Command Line Tools are immediately checked for `java.exe` and `sdkmanager.bat`, producing earlier and clearer failures;
- logs now include the initialization stage, Windows/PowerShell environment, physical path, effective I/O path, and path lengths;
- the CLI adds `-KeepWorkDirectoryOnFailure` for preserving downloads and extracted files during diagnostics, while the GUI still cleans up by default;
- CI now parses every PowerShell tool script for syntax errors.

## Download and first run

Download the Windows x64 ZIP from [GitHub Releases](https://github.com/lxw112190/lw.Web2Android/releases), extract the complete archive, and run:

```text
bin/lw.Web2Android.GUI.exe
```

The public distribution contains:

```text
lw-Web2Android-v0.2.16-windows-x64/
├── bin/
│   ├── lw.Web2Android.GUI.exe
│   └── lw.Web2Android.exe
├── toolchain/
│   ├── jre/
│   ├── runtime/
│   └── runtime-v6.zip
├── assets/default-app-icon.png
├── tools/
├── samples/wechat-article-formatter/
├── docs/
├── SHA256SUMS.txt
├── LICENSE
└── THIRD-PARTY-NOTICES.md
```

The public package does not redistribute the Android SDK or Google Build Tools. Click **Initialize Toolchain** in the GUI, review and accept the [Android SDK License](https://developer.android.com/studio/terms), and the application will download and verify the locked command-line tools, Android Platform, and Build Tools into its own directory:

```text
toolchain/
├── aapt2.exe
├── zipalign.exe
├── android.jar
├── apksigner/
├── jre/
└── runtime/
    └── classes.dex
```

PowerShell can initialize it as well:

```powershell
./tools/install-minimal-toolchain.ps1 -AcceptAndroidSdkLicense
```

Downloads are checked with SHA-256 and temporary files are removed. The initializer uses `%TEMP%\lw.Web2Android\toolchain-xxxxxxxx` as a readable workspace. When that path is relatively long, it automatically attempts a temporary drive mapping for deep archive extraction and removes the mapping afterward. An unavailable mapping is only a warning; initialization continues with the original path. Once initialized, the application does not depend on system `ANDROID_SDK_ROOT` or `JAVA_HOME` settings.

To preserve downloads and extracted files after a failure for troubleshooting, run:

```powershell
./tools/install-minimal-toolchain.ps1 `
    -AcceptAndroidSdkLicense `
    -KeepWorkDirectoryOnFailure
```

Use this option only for diagnostics because the preserved workspace can consume significant disk space. The log records the failing stage, physical workspace, effective I/O path, temporary drive mapping, and path lengths. GUI initialization continues to clean temporary files by default.

On some corporate networks, proxies, or Windows systems that temporarily cannot reach the certificate revocation service, Schannel may return `CRYPT_E_REVOCATION_OFFLINE`. Starting with `v0.2.10`, only this explicit failure triggers an automatic retry with `curl --ssl-no-revoke`. TLS certificate-chain and hostname validation remain enabled, and the archive must still match the SHA-256 pinned in `toolchain.lock.json`; otherwise initialization fails immediately. Other TLS errors do not use this fallback.

## Build an APK with the GUI

1. Choose **Local website** or **Remote URL**.
2. For local mode, select the build output that contains `index.html`, such as a Vite `dist` directory.
3. Enter the app name, package name, version name, and version code.
4. Optionally select a square PNG app icon; the bundled default icon is used otherwise.
5. Optionally enable shared text or text/config-file opening under **System integration** for a local project.
6. Select orientation, fullscreen behavior, and an output directory.
7. Click **Build Android APK**; after a successful build, File Explorer opens the output folder and selects the generated APK.

Local Web assets must use relative URLs. A Vite project should normally set:

```ts
import { defineConfig } from "vite";

export default defineConfig({
  base: "./",
});
```

The build can also override the base path:

```bash
npm run build -- --base=./
```

Without this setting, `/assets/...` points to the Android application origin instead of `assets/www/` inside the APK.

## CLI

Example `project.json`:

```json
{
  "schemaVersion": 1,
  "mode": "local",
  "name": "My Web App",
  "packageName": "com.example.mywebapp",
  "versionName": "1.0.0",
  "versionCode": 1,
  "source": "dist",
  "entry": "index.html",
  "icon": "branding/icon.png",
  "fullscreen": false,
  "orientation": "auto",
  "allowHttp": false,
  "externalContent": {
    "enabled": true,
    "receiveSharedText": true,
    "openFiles": true,
    "preset": "text-config"
  },
  "output": "output"
}
```

Build and manage signing identities:

```powershell
./bin/lw.Web2Android.exe validate project.json
./bin/lw.Web2Android.exe build project.json
./bin/lw.Web2Android.exe signing info com.example.mywebapp
./bin/lw.Web2Android.exe signing export com.example.mywebapp D:\backup\mywebapp.pfx
```

Paths are resolved relative to `project.json`. `entry` is relative to `source` and is converted to `assets/www/<entry>` in the APK. Remote mode uses `mode: "remote"` and `url`; plain HTTP is accepted only with `allowHttp: true`.

See [packer/README.md](packer/README.md) for all CLI options.

## Open text and configuration files from other apps

`v0.2.8` adds Android integration for external text and configuration files. For example, after packaging a Vue text editor, a user can receive a text file in WeChat, QQ, or a file manager, choose **Open with**, and select the generated APK. The Android Runtime reads the file explicitly selected by the user and passes a safe, read-only text copy to the Vue page. Selected text can also be shared to the APK from another app.

### Preparation

1. Use the application and Runtime from the current release. Android Build Tools from an older complete toolchain can be reused, but keep `toolchain/runtime/` and `runtime-v6.zip` from the current package; never overwrite them with an older toolchain. Fully extracting the current package and initializing it again is the simplest option.
2. This feature is available only in **Local website** mode. Build the Vue, React, or other frontend project into a directory that contains `index.html`, such as Vite's `dist`.
3. Local assets must use relative paths. Set `base: "./"` in a Vite project.
4. Integrate the queue and event code below, and pass `payload.text` to the editor. Without this code, Android can deliver the file to the APK but the page will not display it automatically.
5. The feature imports a read-only copy; it does not modify the original file supplied by WeChat or a file manager. Use the Web application's download, export, or save-as function for edited content.

### GUI options

| Option | Purpose |
| --- | --- |
| Receive shared text | Handles plain text sent by other apps through Android `ACTION_SEND`, such as text selected in a browser or messaging app and then shared. |
| Open text/config files | Registers the APK as an Android file handler and accepts one file explicitly selected through **Open with**. |

The file-type preset controls both Android file associations and the Runtime allowlist:

| Preset | Intended use | Main types |
| --- | --- | --- |
| Common text documents | Notes and Markdown viewing/editing | `txt`, `log`, `md`, `markdown`, `csv`, `README`, and `LICENSE` |
| Text and configuration files (recommended) | Text editors and configuration viewers | The types above, plus `json`, `jsonc`, `yaml`, `yml`, `toml`, `xml`, `ini`, `conf`, `cfg`, `properties`, `env`, `.env`, `Dockerfile`, `Makefile`, `CMakeLists.txt`, and similar names |
| Code, text, and configuration files | Source viewers and lightweight code editors | The types above, plus `vue`, `js`, `ts`, `tsx`, `jsx`, `html`, `css`, `sql`, `py`, `sh`, `c/cpp`, `java`, `kt`, `go`, `rs`, `lua`, `gradle`, and related types |

A preset only defines Android associations and the security allowlist. It does not add syntax highlighting, formatting, or parsing support to the Web editor. Remote URL mode clears and disables all these options.

### Vue / Web integration

The Runtime delivers content through the stable `lw:external-content` event. During a cold start, the Runtime may run before Vue is initialized, so the page must drain `window.__lwExternalContentQueue` before listening for new events. Vue 3 `<script setup>` example:

```vue
<script setup>
import { onBeforeUnmount, onMounted, ref } from "vue";

const content = ref("");
const currentName = ref("");

function applyExternalContent(payload) {
  content.value = payload.text;
  currentName.value = payload.name || "Shared text";
}

function onExternalContent(event) {
  applyExternalContent(event.detail);
  const queue = window.__lwExternalContentQueue || [];
  const index = queue.indexOf(event.detail);
  if (index >= 0) queue.splice(index, 1);
}

onMounted(() => {
  const queue = window.__lwExternalContentQueue || [];
  while (queue.length) applyExternalContent(queue.shift());
  window.__lwExternalContentQueue = queue;
  window.addEventListener("lw:external-content", onExternalContent);
});

onBeforeUnmount(() => {
  window.removeEventListener("lw:external-content", onExternalContent);
});
</script>

<template>
  <p>{{ currentName }}</p>
  <textarea v-model="content" />
</template>
```

When using Monaco, CodeMirror, or a similar editor, call its `setValue(payload.text)` method inside `applyExternalContent()` instead of letting `v-model` overwrite the editor state.

Payload schema 1 fields:

| Field | Meaning |
| --- | --- |
| `kind` | `text` or `file` |
| `sourceAction` | `share` or `view` |
| `name` / `extension` | Display name and extension; these may be empty for shared text |
| `mimeType` | MIME type supplied by the source app |
| `size` / `encoding` | Text byte count and detected encoding |
| `text` | Text content delivered to the Web editor |

### Use on an Android device

1. Select a local `dist` directory in the GUI, enable the required system-integration options, and build the APK.
2. Install the APK and open it normally once to verify that the page works.
3. Open a received file in WeChat, QQ, or a file manager, then choose **Open with** or **Other apps**.
4. Select the packaged application from Android's app list, optionally choosing **Just once** or **Always**.
5. After the app starts or returns to the foreground, the Vue page receives `lw:external-content`.

To send selected text, choose **Share** in the source app and then select the packaged application.

Whether the app appears in **Open with** depends on the source app using standard Android `ACTION_VIEW` / `ACTION_SEND` behavior and supplying a matching MIME type. `.txt` and standard `text/plain` normally work. Some apps label configuration or source files as the generic `application/octet-stream`. For security, the GUI does not register this overly broad type by default, so the app may not appear in that case. This happens before the Runtime can inspect the file and is not a content-decoding failure.

The default limit is 8 MiB. Strict UTF-8, UTF-8 BOM, and UTF-16LE/BE BOM are supported. Only one file is accepted at a time; multiple files, binary data, unapproved types, and other encodings are rejected with a lightweight message. A runnable example is available at [samples/external-content-editor](samples/external-content-editor).

> This capability only passes content explicitly selected or shared by the user in one direction to a local Web page. It does not expose a general Native Bridge, obtain broad filesystem access, or write back to the original `content://` URI. Runtime logs never record the body, full URI, or filename.

## Enterprise intranet and HTTP

The GUI provides **Allow HTTP (trusted intranet only)**. It is selected automatically when a remote URL starts with `http://`; select it manually when a packaged Vue/React application calls an HTTP API. This option generates a cleartext [Network Security Config](https://developer.android.com/privacy-and-security/security-config) and enables the [WebView mixed-content](https://developer.android.com/reference/android/webkit/WebSettings) allow mode. HTTP traffic can be observed or modified by other parties on the network, so prefer HTTPS for production deployments.

When the frontend is already hosted on an intranet server, select **Remote URL** and enter the real address, for example:

```text
http://intranet.example.test:9000/
```

`intranet.example.test` is documentation-only. Replace it with an intranet host reachable from the phone over corporate Wi-Fi, a private network, or VPN. The server must listen on a reachable interface and its firewall must allow the selected port.

For a local Vue `dist` packaged in the APK with a Spring Boot backend on the intranet:

1. set the Vue API base URL before building, for example `http://api.intranet.example.test:9001`;
2. select **Local static directory** and enable **Allow HTTP**;
3. allow the Origin `https://appassets.androidplatform.net` in Spring Boot CORS;
4. when using cookies or sessions, explicitly allow that Origin and credentials instead of using the `*` wildcard.

`WebViewAssetLoader` preserves the standard Web Origin and CORS model. lw.Web2Android does not use a Native Bridge to bypass the same-origin policy. Prefer deploying the frontend and API under one HTTPS Origin when possible.

## Output, signing, and logs

Every successful build produces:

```text
<App>-<Version>-android.apk
<APK>.sha256
<APK name>.release.json
<APK name>-RELEASE.md
```

The same package name reuses the same certificate, allowing future APKs to upgrade an installed application. Signing identities are stored by default under:

```text
%LOCALAPPDATA%\lw.Web2Android\keys\<Package Name>\
```

Export and keep an offline PFX/P12 backup. Losing the signing identity means future builds cannot upgrade the existing Android application.

Windows Packer log:

```text
<distribution directory>\logs\packer.log
```

Toolchain initialization log:

```text
<distribution directory>\logs\toolchain-init.log
```

Android Runtime log:

```text
/sdcard/Android/data/<Package Name>/files/logs/runtime.log
/sdcard/Android/data/<Package Name>/files/logs/device-info.log
```

For a standard `<input type="file">`, the Runtime opens the Android system picker and returns only user-selected `content://` URIs to WebView without enabling filesystem access. A single image input with `capture` launches the system camera and returns a full-resolution `content://` URI through a restricted private-cache `FileProvider`; ordinary `accept="image/*"` inputs still use the gallery/file picker. The Runtime does not declare the `CAMERA` permission and safely falls back to the picker when no camera handler is available. HTTP/HTTPS downloads run through the system `DownloadManager` and are stored under:

```html
<input type="file" accept="image/*">                       <!-- gallery/file picker -->
<input type="file" accept="image/*" capture="environment"> <!-- camera -->
```

```text
/sdcard/Android/data/<Package Name>/files/Download/
```

Downloads may reuse the WebView session Cookie and User-Agent. These headers are omitted from logs.

### File export and public Downloads

- Enable web file export under System Integration for a local project, or set `"exportFiles": true` in `project.json`. Include `lw-file-save.js` with `<script src="./lw-file-save.js"></script>`.
- Call `LwFileSave.saveText(text, options)` for UTF-8 text or `LwFileSave.saveFile(blob, options)` for binary files. The limit is 32 MiB per file. The result status is `saved`, `canceled`, or `failed`.
- Use `destination: "saveAs"` for the system picker. Use `destination: "downloads"` for public Downloads on Android 10 and later. Older versions open the system picker.
- Use normal HTTP/HTTPS download links. Enable public network downloads in the GUI, or set `"publicDownloads": true` to use public Downloads on Android 10 and later.
- Keep the matching Runtime when using a CI build with file export. The CI package includes a sample APK and Web source under `samples/file-transfer/`.

[Complete HTML examples and packaging steps](samples/file-transfer/README.md)

The Packer and toolchain initializer create `logs` under the current distribution directory. Initialization logging includes the PowerShell/Windows environment, workspace and destination path lengths, the active initialization stage, download URLs, SHA-256 verification, JRE selection, `sdkmanager` output, short-path mapping, toolchain assembly, temporary-directory cleanup, and complete failure details. Every log file rotates at 2 MiB and retains up to five archives. Packer logs are UTF-8 with a BOM so Windows log viewers recognize Chinese application names correctly.

`runtime.log` uses device-local time with a UTC offset, such as `2026-08-18 17:16:49.955 +08:00`, and records Activity lifecycle, navigation, HTTP/SSL failures, WebView renderer exits, WebResourceError, JavaScript Console output, and uncaught exceptions. At each start, `device-info.log` records local time, UTC, time zone, app, device, WebView provider, network transport, Allow HTTP, Mixed Content mode, and Runtime configuration. Common password, token, Authorization, and Cookie values are redacted. The logs do not collect IMEI, Android ID, MAC address, SSID, or the phone's own IP address; start URLs are recorded without query strings or fragments. Release build timestamps remain UTC.

The Runtime also records the effective WebView viewport policy, display pixels/density, and post-load Web viewport metrics (inner/scroll dimensions and DPR), making it possible to distinguish fit-to-width scaling for fixed-width pages from responsive reflow.

## Real Web demo and CI

The single `lw.Web2Android CI` workflow:

1. builds and validates the Android Runtime;
2. assembles the locked minimal toolchain;
3. builds and tests the C++ Packer and GUI;
4. checks out a pinned revision of [wechat-article-formatter](https://github.com/lxw112190/wechat-article-formatter);
5. runs `npm ci` and `npm run build -- --base=./`;
6. packages the real React/Vite `dist` as a signed APK;
7. builds a Unicode filename fixture and verifies canonical, duplicate-free UTF-8 Web Asset entries;
8. verifies alignment, signatures, internal assets, the Runtime entry, release metadata, and signing identity reuse;
9. uploads one unified Windows x64 artifact.

The demo APK has passed validation on a physical Android device. The pinned source revision is recorded in [.github/workflows/ci.yml](.github/workflows/ci.yml), while `samples/wechat-article-formatter/SOURCE.md` in the distribution records its source, version, and build command.

Pushing a `v*` tag creates a GitHub Release only after the full workflow passes:

```bash
git tag -a v0.2.16 -m "lw.Web2Android v0.2.16"
git push origin v0.2.16
```

## Architecture

```text
Manifest + res/ ── AAPT2 ── resources.apk ─┐
                                           │
assets/lw-config.json ─────────────────────┤
assets/www/**/* (local only, UTF-8) ───────┼─ ApkAssembler ─ zipalign ─ apksigner ─ Signed APK
Precompiled classes*.dex ──────────────────┘
```

AAPT2 now handles only the Android Manifest, `res/`, `android.jar`, and the resource table; Web projects are no longer passed through `-A`. ApkAssembler reads Web files through Windows Unicode paths and injects canonical UTF-8, forward-slash ZIP entries directly, preserving Chinese, Japanese, spaces, and other Unicode filenames without asking Android resource tools to interpret them.

The Android Runtime uses `WebViewAssetLoader` and an HTTPS-style application URL for local assets. It does not use `file://` and does not expose an `addJavascriptInterface` native bridge.

## Build from source

For Packer/GUI development, install the Visual Studio 2022 **Desktop development with C++** workload. The root [lw.Web2Android.sln](lw.Web2Android.sln) is a native multi-project VS2022 solution: select `Release | x64` and build directly, without invoking PowerShell, CMake, or Ninja. The complete private development package includes the extracted offline spdlog headers. See [DEVELOPMENT.md](DEVELOPMENT.md) for the complete workflow.

The CMake build remains available for CI and command-line development:

```powershell
cmake --preset vs2022-x64
cmake --build --preset vs2022-release
ctest --preset vs2022-release-tests
```

JDK 17, Gradle 8.9, and the locked Android SDK are required only when rebuilding the Android Java Runtime. End users do not need these development dependencies.

```powershell
gradle -p runtime clean :app:lintRelease :app:assembleRelease
./tools/package-runtime.ps1
```

Precompiled Runtime files and APKs are not committed; CI generates them from source. Main directories:

```text
packer/       C++17 Packer, Win32 GUI, and tests
runtime/      Android Java Runtime
samples/      Remote-mode and Unicode Assets regression configurations
tools/        Runtime, toolchain, and release scripts
.github/      Unified CI and Release workflow
```

`tools/package-vs2022-development.ps1` creates a private VS2022 development package containing source, offline dependencies, prebuilt programs, Runtime v6, and the complete minimal toolchain. Android SDK components remain subject to their license; do not upload this complete package as a public Release.

## Current limitations

- Windows 10/11 x64 hosts only;
- APK output only; AAB is not supported yet;
- custom Launcher Icons currently accept square PNG files from 192×192 through 4096×4096; Adaptive Icon layer editing is not included;
- use `LwFileSave` for files generated by the page. Direct `blob:` and `data:` links do not invoke the export API;
- no native bridge.

## License

[MIT License](LICENSE). Author: 天天代码码天天.

See [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) for third-party notices. The Android SDK and Google Build Tools are governed by their own licenses and are not covered by this project's MIT License.

## Contact and support

- Author: 天天代码码天天
- QQ: 819069052
- QQ Group: C# 人工智能实践 (758616458)

If this project helps you, you can support its maintenance by scanning the QR code:

<p align="left">
  <img src="assets/sponsor.jpg" alt="WeChat sponsorship" width="320">
</p>
