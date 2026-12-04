# lw.Web2Android

[English](README_EN.md) | 简体中文

将本地 HTML、Vue、React、Vite 等静态 Web 项目，或一个在线 URL，打包为可安装的 Android APK。

`lw.Web2Android` 面向 Windows 10/11 x64，提供原生 GUI 和 CLI。最终用户不需要安装 Android Studio、Gradle、完整 Android SDK 或完整 JDK；首次使用时确认 Android SDK License，程序会从官方源下载锁定版本的最小组件，并保存在应用程序目录中供后续复用。

## 界面预览

<p align="center">
  <img src="assets/lw-Web2Android-GUI.jpg" alt="lw.Web2Android GUI" width="680">
</p>

## 主要能力

- 本地静态网站和在线 URL 两种模式；
- 原生 Windows GUI，支持高 DPI、后台构建和固定尺寸双栏布局；
- 网页来源与应用设置采用左右双栏，左侧内嵌项目支持二维码且不依赖外部图片；
- Windows EXE 和 GUI 标题栏使用统一的产品图标，二维码下方可直接访问 GitHub 项目主页和最新 Release；
- 预编译 Android Runtime DEX，无需为每个项目重新编译 Java；
- AAPT2 资源生成、ZIP 组装、`zipalign` 和 `apksigner` 完整流水线；
- 每个 Package Name 独立且可复用的 RSA 3072 签名身份；
- Windows DPAPI 加密私钥，以及密码保护的 PFX/P12 备份；
- APK、证书和工具链版本的机器可读发行元数据；
- Runtime 配置 Schema、DEX 大小和 SHA-256 一致性校验，旧版或混合 Runtime 会在打包前被拒绝；
- 工具链初始化采用可读临时工作目录，长路径时自动使用临时短盘符，并记录分阶段诊断信息；
- Packer 与 Android Runtime 轮转日志；
- 标准 `<input type="file">` 系统文件选择器、`capture` 全尺寸拍照和 Android `DownloadManager`；
- 可选启用网页离线导出，在公共「下载」保存文本或 Blob，也可使用系统「另存为」。网络下载可单独选择公共目录。[HTML 接入示例](samples/file-transfer/README.md)
- HTML5 视频全屏播放，支持返回键退出与横竖屏切换；
- 对没有移动端 viewport 的固定宽度老式网页启用 Wide Viewport 与 Overview Mode，采用 fit-to-width 整体缩放，不重新排版；
- CLI/project.json 支持正方形 PNG 应用图标，自动生成五档 Android Launcher mipmap 资源；GUI 未指定时使用内置默认图标；
- Custom Scheme 外部应用跳转失败时保留当前 WebView；
- 本地 Web 应用可接收其他 App 分享的文本，并可注册为 Android 文本、配置文件及代码文件的“打开方式”；
- GitHub Actions 自动构建 Runtime、Packer、GUI 和真实 React/Vite Demo。

当前版本：`v0.2.16`<br>
Android：`minSdk 23`，`targetSdk 35`

## v0.2.16 更新

- 本地网页可通过 `LwFileSave` 导出 UTF-8 文本或 Blob，支持公共「下载」和系统「另存为」。
- HTTP/HTTPS 下载可单独启用公共「下载」，并在应用内提示完成或失败。
- 中文 JSON、PNG 另存为和网络下载已通过真机测试。发行包内含测试 APK 和 [HTML 接入示例](samples/file-transfer/README.md)。
- 升级请使用新版随附的 `toolchain/runtime/` 和 `runtime-v6.zip`。

## v0.2.15 更新

- 针对 [Issue #3](https://github.com/lxw112190/lw.Web2Android/issues/3) 的返回键反馈，Android 13+ 接入系统返回回调，旧系统保留兼容处理；
- 统一为“退出视频全屏 → 返回 WebView 历史 → 首页交给系统”，移除重复的按键拦截；
- 随页面历史、SPA History/Hash 路由和全屏状态变化动态更新回调，并记录返回来源、处理分支与历史索引；不注入或伪造前端历史；
- 防止新 Manifest 与旧 DEX 混用，升级必须同步替换本次发行的 `toolchain/runtime/` 和 `runtime-v6.zip`，其他未变更工具链组件可复用；
- 新增 8 项返回策略测试、Manifest/Runtime 兼容性回归，以及 `samples/back-navigation/` 测试 APK；CI 已通过，Issue 原场景仍请反馈者复测。

## v0.2.14 更新

- 修复部分 Android 系统选择手机图片后网页无反应的问题：Runtime 同时读取 `Intent.data` 和 `ClipData`，兼容多选模式下只选择一张图片；
- 两个结果通道合并去重，保留最多 20 个 `content://` 文件的安全限制，无需客户修改 HTML 或移除 `multiple`；
- 选图日志区分成功、取消、非成功返回、空结果和 URI 被过滤，不记录完整文件路径或图片内容；
- 新增 9 项选图结果回归测试；修复已通过 CI 和 OPPO Android 16 真机多图选择验证；
- 升级时请同步替换 `toolchain/runtime/` 和 `toolchain/runtime-v6.zip`。Runtime Version 仍为 6，不能仅按版本号判断 DEX 是否更新；其余未变更的锁定工具链组件可直接复用，无需重新下载。

## v0.2.13 更新

- 初始化工作目录改为 `%TEMP%\lw.Web2Android\toolchain-xxxxxxxx`，不再使用冗长的完整 GUID 目录名；
- 临时路径偏长时自动尝试 `subst` 短盘符，初始化结束后解除映射；企业环境禁用映射时会安全回退到原路径；
- JRE 和 Android Command Line Tools 解压后立即校验 `java.exe` 与 `sdkmanager.bat`，错误更早、更明确；
- 日志新增初始化阶段、Windows/PowerShell 环境、物理路径、实际 I/O 路径和路径长度；
- 命令行新增 `-KeepWorkDirectoryOnFailure`，可在排障时保留下载和解压现场；GUI 默认仍自动清理；
- CI 新增全部 PowerShell 工具脚本的语法检查。

## 下载与首次使用

从 [GitHub Releases](https://github.com/lxw112190/lw.Web2Android/releases) 下载 Windows x64 ZIP 并完整解压，然后运行：

```text
bin/lw.Web2Android.GUI.exe
```

公开发行包包含：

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

公开包不会重新分发 Android SDK 或 Google Build Tools。首次点击 GUI 中的“初始化工具链”，阅读并接受 [Android SDK License](https://developer.android.com/studio/terms) 后，程序会下载并校验锁定版本的命令行工具、Android Platform 和 Build Tools，最终放在当前应用目录：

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

也可以在 PowerShell 中初始化：

```powershell
./tools/install-minimal-toolchain.ps1 -AcceptAndroidSdkLicense
```

下载文件会进行 SHA-256 校验，临时文件会自动清理。初始化器使用 `%TEMP%\lw.Web2Android\toolchain-xxxxxxxx` 作为可读的临时工作目录；当路径偏长时，会自动尝试使用临时盘符缩短深层解压路径，完成后立即解除映射。临时盘符不可用时只记录警告并继续使用原路径。初始化完成后不依赖系统的 `ANDROID_SDK_ROOT` 或 `JAVA_HOME`。

如果初始化失败且需要保留下载、解压现场用于排查，可在 PowerShell 中运行：

```powershell
./tools/install-minimal-toolchain.ps1 `
    -AcceptAndroidSdkLicense `
    -KeepWorkDirectoryOnFailure
```

该选项仅建议用于故障诊断，失败现场可能占用较多磁盘空间。日志会给出失败阶段、物理工作目录、实际 I/O 路径、临时盘符及路径长度。GUI 初始化仍默认自动清理临时文件。

在部分企业网络、代理或暂时无法访问证书吊销服务器的 Windows 环境中，Schannel 可能返回 `CRYPT_E_REVOCATION_OFFLINE`。`v0.2.10` 会仅针对这个明确错误自动使用 `curl --ssl-no-revoke` 重试；TLS 证书链与主机名校验仍保持启用，下载文件也仍必须通过 `toolchain.lock.json` 中锁定的 SHA-256，否则初始化立即失败。其他 TLS 错误不会触发该回退。

## 使用 GUI 生成 APK

1. 选择“本地网页”或“在线网址”。
2. 本地模式选择包含 `index.html` 的构建输出目录，例如 Vite 的 `dist`。
3. 填写应用名称、Package Name、Version Name 和 Version Code。
4. 可选：选择正方形 PNG 应用图标；不选择时使用内置默认图标。
5. 可选：本地项目可在“系统集成”中启用分享文本或文本/配置文件打开方式。
6. 选择屏幕方向、全屏选项和输出目录。
7. 点击“生成 Android APK”；成功后会自动打开输出文件夹并选中生成的 APK。

本地 Web 资源必须使用相对 URL。Vite 项目推荐配置：

```ts
import { defineConfig } from "vite";

export default defineConfig({
  base: "./",
});
```

也可以在 CI 或命令行构建时覆盖：

```bash
npm run build -- --base=./
```

否则 `/assets/...` 会指向 Android 应用域名根目录，而不是 APK 内的 `assets/www/`。

## CLI

示例 `project.json`：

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

构建和签名身份管理：

```powershell
./bin/lw.Web2Android.exe validate project.json
./bin/lw.Web2Android.exe build project.json
./bin/lw.Web2Android.exe signing info com.example.mywebapp
./bin/lw.Web2Android.exe signing export com.example.mywebapp D:\backup\mywebapp.pfx
```

路径相对于 `project.json` 解析。`entry` 相对于 `source`；打包后会自动转换为 APK 内的 `assets/www/<entry>`。远程模式使用 `mode: "remote"` 和 `url`，HTTP 只有在 `allowHttp: true` 时允许。

完整 CLI 参数见 [packer/README.md](packer/README.md)。

## 使用其他 App 打开文本 / 配置文件

`v0.2.8` 新增外部文本与配置文件系统集成。例如，把 Vue 文本编辑器打包成 APK 后，用户在微信、QQ 或文件管理器中收到一个文本文件，可以选择“用其他应用打开”并选中该 APK；Android Runtime 会读取用户明确选择的文件，将安全的只读文本副本交给 Vue 页面。也可以把其他 App 中选中的文字通过“分享”发送给 APK。

### 使用前准备

1. 使用当前发行版的程序和 Runtime。旧版完整工具链可继续复用 Android Build Tools，但必须保留当前发行包中的 `toolchain/runtime/` 和 `runtime-v6.zip`；不要用旧工具链覆盖这两个位置。最简单的方式是完整解压当前发行包后重新初始化工具链。
2. 该能力只支持“本地静态目录”，不支持“在线网址”。Vue、React 或其他前端项目应先构建为包含 `index.html` 的目录，例如 Vite 的 `dist`。
3. 本地资源必须使用相对路径；Vite 项目请设置 `base: "./"`。
4. Web 应用必须接入下方的队列和事件代码，把接收到的 `payload.text` 交给编辑器。未接入时，APK 会收到文件，但页面不会自动显示内容。
5. 当前能力是“导入只读副本”，不会直接修改微信或文件管理器提供的原文件。编辑后的内容应由 Web 应用通过下载、导出或另存功能保存。

### GUI 选项

| 选项 | 作用 |
| --- | --- |
| 接收分享文本 | 接收其他 App 通过 Android `ACTION_SEND` 分享的纯文本，例如在微信或浏览器中选中文字后点击“分享”。 |
| 打开文本 / 配置文件 | 将 APK 注册为 Android 文件打开方式，接收用户通过“用其他应用打开”选择的单个文件。 |

“文件类型”预设控制 APK 向 Android 注册的类型以及 Runtime 允许读取的扩展名：

| 预设 | 适合场景 | 主要类型 |
| --- | --- | --- |
| 常用文本文档 | 普通记事本、Markdown 阅读或编辑 | `txt`、`log`、`md`、`markdown`、`csv`、`README`、`LICENSE` |
| 文本与配置文件（推荐） | 文本编辑器、配置查看器 | 上述类型，以及 `json`、`jsonc`、`yaml`、`yml`、`toml`、`xml`、`ini`、`conf`、`cfg`、`properties`、`env`、`.env`、`Dockerfile`、`Makefile`、`CMakeLists.txt` 等 |
| 代码、文本与配置文件 | 代码查看器或轻量代码编辑器 | 上述类型，以及 `vue`、`js`、`ts`、`tsx`、`jsx`、`html`、`css`、`sql`、`py`、`sh`、`c/cpp`、`java`、`kt`、`go`、`rs`、`lua`、`gradle` 等 |

预设只决定 Android 文件关联和安全允许列表，不会自动为 Web 编辑器增加语法高亮、格式化或文件解析能力。在线网址模式会清空并禁用这些选项。

### Vue / Web 页面接入

Runtime 使用固定事件 `lw:external-content` 传递内容。冷启动时 Runtime 可能早于 Vue 初始化，所以页面必须先消费 `window.__lwExternalContentQueue`，再监听事件。Vue 3 `<script setup>` 示例：

```vue
<script setup>
import { onBeforeUnmount, onMounted, ref } from "vue";

const content = ref("");
const currentName = ref("");

function applyExternalContent(payload) {
  content.value = payload.text;
  currentName.value = payload.name || "分享文本";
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

如果使用 Monaco、CodeMirror 等编辑器，请在 `applyExternalContent()` 中调用对应的 `setValue(payload.text)`，不要同时再用 `v-model` 覆盖编辑器状态。

Payload schema 1 字段：

| 字段 | 含义 |
| --- | --- |
| `kind` | `text` 或 `file` |
| `sourceAction` | `share` 或 `view` |
| `name` / `extension` | 文件显示名称和扩展名；分享文本可能为空 |
| `mimeType` | 来源 App 提供的 MIME 类型 |
| `size` / `encoding` | 文本字节数和检测到的编码 |
| `text` | 提供给 Web 编辑器的文本内容 |

### 在手机上使用

1. 在 GUI 选择本地 `dist`，勾选所需的系统集成选项并生成 APK。
2. 安装 APK，建议先正常启动一次，确认页面可用。
3. 在微信、QQ 或文件管理器中打开收到的文件，选择“其他应用打开”或“用其他应用打开”。
4. 在 Android 应用列表中选择打包后的应用；可按需选择“仅此一次”或“始终”。
5. 应用启动或切换到前台后，Vue 页面会收到 `lw:external-content`。

若要发送一段文字，则在来源 App 中选中文字，点击“分享”，再选择打包后的应用。

应用是否出现在“打开方式”列表中，取决于来源 App 是否使用标准 Android `ACTION_VIEW` / `ACTION_SEND`，以及它提供的 MIME 类型是否匹配。`.txt` 和标准 `text/plain` 通常可以正常关联；部分 App 会把配置或代码文件统一标记为 `application/octet-stream`。出于安全考虑，GUI 默认不注册这种过于宽泛的类型，因此此时应用可能不会出现在列表中。这不是文件内容解析失败，而是 Android 在启动应用之前就没有匹配到文件关联。

默认最大文本为 8 MiB，支持严格 UTF-8、UTF-8 BOM、UTF-16LE/BE BOM。一次只接收一个文件；多文件、二进制、未允许类型及其他编码会被拒绝并显示轻量提示。可运行示例见 [samples/external-content-editor](samples/external-content-editor)。

> 该能力只把用户明确选择或分享的内容单向交给本地 Web 页面，不提供通用 Native Bridge，不会自动获得整个手机文件系统权限，也不会写回原始 `content://` URI。Runtime 日志不记录正文、完整 URI 或文件名。

## 企业内网与 HTTP

GUI 提供“允许 HTTP（仅建议可信内网）”选项。在线网址以 `http://` 开头时会自动勾选；本地 Vue/React 项目请求 HTTP API 时需要手动勾选。该选项会为 APK 启用明文流量 [Network Security Config](https://developer.android.com/privacy-and-security/security-config) 和 [WebView mixed-content](https://developer.android.com/reference/android/webkit/WebSettings) 允许模式。HTTP 流量可被同网络中的人监听或篡改，生产环境优先使用 HTTPS。

前端已部署在内网服务器时，选择“在线网址”，填入实际地址：

```text
http://intranet.example.test:9000/
```

`intranet.example.test` 仅为文档示例，请替换为手机通过公司 Wi-Fi、专网或 VPN 能访问的内网主机。同时确认服务器监听可访问网卡，防火墙已放行对应端口。

本地 Vue `dist` 打入 APK、Spring Boot 在内网服务器时：

1. 构建 Vue 前设置 API Base URL，例如 `http://api.intranet.example.test:9001`；
2. GUI 选择“本地静态目录”并勾选“允许 HTTP”；
3. Spring Boot CORS 允许 Origin `https://appassets.androidplatform.net`；
4. 使用 Cookie/Session 时显式允许该 Origin 和 credentials，不要使用通配符 `*`。

`WebViewAssetLoader` 使本地页面保持标准 Web Origin/CORS 行为，lw.Web2Android 不使用 Native Bridge 绕过同源策略。如果能把前端和 API 部署在同一个 HTTPS Origin，优先采用同源方案。

## 输出、签名与日志

每次成功构建会生成：

```text
<应用名>-<版本>-android.apk
<APK>.sha256
<APK名称>.release.json
<APK名称>-RELEASE.md
```

同一个 Package Name 会复用同一个证书，使新 APK 能覆盖安装旧版本。默认签名身份保存在：

```text
%LOCALAPPDATA%\lw.Web2Android\keys\<Package Name>\
```

请导出并离线保存 PFX/P12 备份。签名身份丢失后，无法再发布可覆盖安装的更新。

Packer 日志：

```text
<发布包目录>\logs\packer.log
```

工具链初始化日志：

```text
<发布包目录>\logs\toolchain-init.log
```

Android Runtime 日志：

```text
/sdcard/Android/data/<Package Name>/files/logs/runtime.log
/sdcard/Android/data/<Package Name>/files/logs/device-info.log
```

网页通过标准 `<input type="file">` 选择文件时，Runtime 会调用 Android 系统文件选择器，只把用户明确选择的 `content://` URI 返回给 WebView，不开启文件系统访问。图片单选输入带有 `capture` 时会直接调用系统相机，照片通过受限的应用私有缓存与 `FileProvider` 以全尺寸 `content://` URI 返回；普通 `accept="image/*"` 仍进入相册/文件选择器。Runtime 不声明 `CAMERA` 权限，相机不可用时会安全回退到文件选择器。HTTP/HTTPS 下载由系统 `DownloadManager` 在后台执行，保存到：

```html
<input type="file" accept="image/*">                       <!-- 相册/文件选择器 -->
<input type="file" accept="image/*" capture="environment"> <!-- 拍照 -->
```

```text
/sdcard/Android/data/<Package Name>/files/Download/
```

下载会沿用 WebView 会话所需的 Cookie 和 User-Agent，日志会省略这些请求头。

### 网页保存与公共下载

- 本地网页在「系统集成」勾选「允许网页导出文件」，或在 `project.json` 设置 `"exportFiles": true`。把 `lw-file-save.js` 放进网页目录，通过 `<script src="./lw-file-save.js"></script>` 引入。
- 用 `LwFileSave.saveText(text, options)` 保存 UTF-8 文本，或用 `LwFileSave.saveFile(blob, options)` 保存图片、PDF 等文件。单文件上限 32 MiB，返回 `saved`、`canceled` 或 `failed`。
- `destination: "saveAs"` 打开系统「另存为」。`destination: "downloads"` 在 Android 10+ 写入公共「下载」，旧系统使用「另存为」。
- HTTP/HTTPS 链接沿用原写法。勾选「网络文件存入公共下载」，或设置 `"publicDownloads": true`，可在 Android 10+ 改用公共目录。
- 使用含文件导出功能的 CI 构建时，请保留配套的新版 Runtime。CI 产物中的 `samples/file-transfer/` 包含样例 APK 和网页源码。

[完整 HTML 示例和打包步骤](samples/file-transfer/README.md)

Packer 和工具链初始化器会在发布包当前目录自动创建 `logs` 文件夹。初始化日志记录 PowerShell/Windows 环境、工作目录和目标目录长度、当前初始化阶段、下载地址、SHA-256 校验、JRE 选择、`sdkmanager` 输出、短路径映射、工具链组装、临时目录清理和完整失败原因。所有日志文件均按单文件 2 MiB 轮转，最多保留 5 个归档。Packer 日志使用带 BOM 的 UTF-8，确保中文应用名可由 Windows 日志查看器正确识别。

`runtime.log` 使用手机本地时间并带 UTC 偏移，例如 `2026-08-18 17:16:49.955 +08:00`，记录 Activity 生命周期、页面加载、HTTP/SSL、WebView renderer、WebResourceError、JavaScript Console 和未捕获异常。`device-info.log` 每次启动同时记录本地时间、UTC、时区，以及应用、设备、WebView Provider、网络传输类型、Allow HTTP、Mixed Content 模式和 Runtime 配置摘要。日志会对常见 Password、Token、Authorization、Cookie 内容脱敏，也不采集 IMEI、Android ID、MAC、SSID或手机本机 IP；启动 URL 会移除 query 和 fragment。发行元数据中的构建时间继续使用 UTC。

Runtime 还会记录最终生效的 WebView 视口策略、屏幕像素/密度，以及页面完成后的实际 Web viewport 指标（inner/scroll 尺寸与 DPR），帮助区分固定宽度页面的 fit-to-width 缩放和响应式重排。

## 真实 Web Demo 与 CI

统一的 `lw.Web2Android CI` 会：

1. 编译并检查 Android Runtime；
2. 组装锁定版本的最小工具链；
3. 编译和测试 C++ Packer/GUI；
4. 检出 [wechat-article-formatter](https://github.com/lxw112190/wechat-article-formatter) 的固定提交；
5. 执行 `npm ci` 和 `npm run build -- --base=./`；
6. 将真实 React/Vite `dist` 打包为签名 APK；
7. 构建中文目录/文件名样例，并验证所有 Web Assets 都是 UTF-8、正斜杠且无重复的 APK 条目；
8. 验证 APK 对齐、签名、内部资源、Runtime 入口、发行元数据和签名身份复用；
9. 上传一个统一的 Windows x64 Artifact。

该 Demo 已在 Android 真机验证通过。固定源码提交记录在 [.github/workflows/ci.yml](.github/workflows/ci.yml)，发行包中的 `samples/wechat-article-formatter/SOURCE.md` 记录来源、版本和构建命令。

推送 `v*` 标签时，完整 CI 成功后会自动创建 GitHub Release：

```bash
git tag -a v0.2.16 -m "lw.Web2Android v0.2.16"
git push origin v0.2.16
```

## 架构

```text
Manifest + res/ ── AAPT2 ── resources.apk ─┐
                                           │
assets/lw-config.json ─────────────────────┤
assets/www/**/* (local only, UTF-8) ───────┼─ ApkAssembler ─ zipalign ─ apksigner ─ Signed APK
Precompiled classes*.dex ──────────────────┘
```

AAPT2 只处理 Android Manifest、`res/`、`android.jar` 和资源表，不再通过 `-A` 接触 Web 项目。ApkAssembler 使用 Windows Unicode 路径读取网页文件，并以 UTF-8、正斜杠的规范 ZIP Entry 原样注入 APK，因此中文、日文、空格及其他 Unicode 文件名不会交给 Android Resource 工具解释。

Android Runtime 使用 `WebViewAssetLoader` 通过 HTTPS 风格的应用内 URL 加载本地资源，不使用 `file://`，也不提供 `addJavascriptInterface` Native Bridge。

## 从源码构建

只修改 C++ Packer/GUI 时，安装 Visual Studio 2022 的“使用 C++ 的桌面开发”即可。根目录的 [lw.Web2Android.sln](lw.Web2Android.sln) 是原生 VS2022 多工程解决方案，选择 `Release | x64` 后可直接生成，不调用 PowerShell、CMake 或 Ninja。完整私有开发包已包含解压好的离线 spdlog 头文件。详细步骤见 [DEVELOPMENT.md](DEVELOPMENT.md)。

CMake 构建继续保留给 CI 和命令行开发者：

```powershell
cmake --preset vs2022-x64
cmake --build --preset vs2022-release
ctest --preset vs2022-release-tests
```

重新编译 Android Java Runtime 才需要 JDK 17、Gradle 8.9 和锁定版本的 Android SDK。普通用户不需要这些开发依赖。

```powershell
gradle -p runtime clean :app:lintRelease :app:assembleRelease
./tools/package-runtime.ps1
```

仓库不提交预编译 Runtime 或 APK；这些文件由 CI 从源码生成。主要目录：

```text
packer/       C++17 Packer、Win32 GUI 与测试
runtime/      Android Java Runtime
samples/      Remote 与 Unicode Assets 回归配置
tools/        Runtime、工具链与发行打包脚本
.github/      统一 CI 与 Release 流程
```

`tools/package-vs2022-development.ps1` 可在本机生成包含源码、离线依赖、预编译程序、Runtime v6 和完整最小工具链的私有 VS2022 开发包。Android SDK 组件受其许可约束，该完整包不要上传为公开 Release。

## 当前限制

- 仅支持 Windows 10/11 x64 主机；
- 当前输出 APK，不输出 AAB；
- 自定义 Launcher Icon 当前只接受 192×192 至 4096×4096 的正方形 PNG，不提供 Adaptive Icon 前景/背景编辑；
- 页面生成的文件请调用 `LwFileSave`。`blob:` 和 `data:` 下载链接不会触发导出接口；
- 不提供 Native Bridge。

## License

[MIT License](LICENSE)，作者：天天代码码天天。

第三方组件及许可见 [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)。Android SDK 与 Google Build Tools 受其各自许可约束，不属于本项目 MIT License 的授权范围。

## 联系与支持

- 作者：天天代码码天天
- QQ：819069052
- QQ Group：C# 人工智能实践（群号：758616458）

如果项目对你有帮助，可以扫码支持维护：

<p align="left">
  <img src="assets/sponsor.jpg" alt="微信赞助" width="320">
</p>
