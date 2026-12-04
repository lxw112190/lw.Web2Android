# 网页文件导出与下载

在 GUI 中选择「本地网页」，将「网页目录」指向本样例的 `web/`，勾选「允许网页导出文件」，生成 APK。CLI 可以使用 `lw.Web2Android.exe build samples/file-transfer/project.json`。样例配置需要目录中有新版 Runtime，路径可以按实际位置调整。

把 [lw-file-save.js](web/lw-file-save.js) 放到自己的网页目录，通过 `<script src="lw-file-save.js"></script>` 引用。建议在按钮点击处理函数中调用以下接口。

```js
const backup = JSON.stringify({ title: "象棋自习室", items: [] });
const result = await LwFileSave.saveText(backup, {
    fileName: "象棋自习室-备份.json",
    mime: "application/json",
    destination: "downloads"
});
if (result.status === "saved") {
    console.log("已保存", result.fileName);
} else if (result.status === "failed") {
    console.warn("保存失败", result.code);
}

// 已有 PNG、PDF 或其他二进制 Blob 时
const exportImage = blob => LwFileSave.saveFile(blob, {
    fileName: "截图.png",
    destination: "saveAs"
});
```

- `saveText(text, options)` 按 UTF-8 保存字符串，默认 MIME 为 `text/plain`。`saveFile(blob, options)` 接收浏览器 Blob，默认使用 Blob 自带的 MIME。单文件上限 32 MiB，每次处理一个文件。
- `saveAs` 是默认值，打开系统「另存为」。`downloads` 在 Android 10+ 直接写入公共「下载」，在旧系统弹出系统「另存为」。重复保存保留原文件，由系统管理新文件名称。
- `saved` 表示文件已写完，`fileName` 优先使用系统提供的文件名。`canceled` 表示用户取消。`failed` 带 `code`，例如 `unsupported`、`too_large`、`busy`、`picker_unavailable` 或 `write_failed`。可以通过 `LwFileSave.available` 判断能否调用，桌面浏览器可沿用标准 Blob 下载。
- HTTP/HTTPS 文件继续使用普通链接和服务端的 `Content-Disposition: attachment`。勾选「网络文件存入公共下载」，或设置 `"publicDownloads": true`，可在 Android 10+ 改用公共「下载」。默认及旧系统继续写入应用专属下载目录。

真机检查时，先导出中文 JSON，在文件管理器打开核对内容，然后再次保存同名文件。点「另存为 PNG 图片」时分别测试取消和确认。样例文件在 Android 中实际打开后再确认导出成功。
