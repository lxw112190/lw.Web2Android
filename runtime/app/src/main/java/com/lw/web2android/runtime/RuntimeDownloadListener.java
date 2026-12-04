package com.lw.web2android.runtime;

import android.app.DownloadManager;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.webkit.CookieManager;
import android.webkit.DownloadListener;
import android.webkit.URLUtil;
import android.widget.Toast;

import androidx.core.content.ContextCompat;

import java.util.LinkedHashMap;
import java.util.Map;

/** Standard Android DownloadManager integration; no JavaScript or Native Bridge is exposed. */
final class RuntimeDownloadListener implements DownloadListener {
    private final MainActivity activity;
    private final RuntimeConfig config;
    private final Map<Long, Boolean> pending = new LinkedHashMap<>();
    private boolean receiverRegistered;
    private final BroadcastReceiver completion = new BroadcastReceiver() {
        @Override public void onReceive(Context context, Intent intent) {
            if (DownloadManager.ACTION_DOWNLOAD_COMPLETE.equals(intent.getAction())) {
                reportCompletion(intent.getLongExtra(DownloadManager.EXTRA_DOWNLOAD_ID, -1));
            }
        }
    };

    RuntimeDownloadListener(MainActivity activity, RuntimeConfig config) {
        this.activity = activity;
        this.config = config;
    }

    @Override
    public void onDownloadStart(
            String url,
            String userAgent,
            String contentDisposition,
            String mimeType,
            long contentLength) {
        Uri uri;
        try {
            uri = Uri.parse(url);
        } catch (RuntimeException error) {
            RuntimeLog.warn("Download rejected: invalid URL");
            showMessage("无法识别下载地址");
            return;
        }

        if (!DownloadPolicy.isSupportedScheme(uri.getScheme())) {
            RuntimeLog.warn("Unsupported network download scheme: "
                    + NavigationPolicy.externalLogSummary(
                            uri.getScheme(), uri.getHost(), uri.getEncodedPath()));
            showMessage("网页生成的文件请使用网页导出功能");
            return;
        }
        if (!config.allowsNavigation(uri)) {
            RuntimeLog.warn("Blocked cleartext download: " + RuntimeLog.safeUrl(url));
            showMessage("HTTP 下载已被安全设置阻止");
            return;
        }

        try {
            DownloadManager manager =
                    (DownloadManager) activity.getSystemService(Context.DOWNLOAD_SERVICE);
            if (manager == null) throw new IllegalStateException("DownloadManager unavailable");
            String guessedName = URLUtil.guessFileName(url, contentDisposition, mimeType);
            String fileName = DownloadPolicy.destinationFileName(
                    guessedName, System.currentTimeMillis());
            DownloadManager.Request request = new DownloadManager.Request(uri)
                    .setTitle(fileName)
                    .setDescription("lw.Web2Android download")
                    .setNotificationVisibility(
                            DownloadManager.Request.VISIBILITY_VISIBLE_NOTIFY_COMPLETED)
                    .setAllowedOverMetered(true)
                    .setAllowedOverRoaming(false);
            boolean publicDestination = config.publicDownloads && Build.VERSION.SDK_INT >= 29;
            if (publicDestination) {
                request.setDestinationInExternalPublicDir(Environment.DIRECTORY_DOWNLOADS, fileName);
            } else {
                request.setDestinationInExternalFilesDir(activity, Environment.DIRECTORY_DOWNLOADS, fileName);
            }
            if (mimeType != null && !mimeType.isEmpty()) request.setMimeType(mimeType);
            if (safeHeaderValue(userAgent)) request.addRequestHeader("User-Agent", userAgent);
            String cookie = CookieManager.getInstance().getCookie(url);
            if (safeHeaderValue(cookie)) request.addRequestHeader("Cookie", cookie);
            registerCompletion();
            long downloadId = manager.enqueue(request);
            if (receiverRegistered) {
                if (pending.size() == 64) pending.remove(pending.keySet().iterator().next());
                pending.put(downloadId, publicDestination);
            }
            RuntimeLog.info("Download queued: id=" + downloadId
                    + ", file=" + fileName
                    + ", destination=" + (publicDestination ? "downloads" : "app-files")
                    + ", bytes=" + Math.max(contentLength, -1L)
                    + ", url=" + RuntimeLog.safeUrl(url));
            showMessage("已加入下载队列：" + fileName);
            reportCompletion(downloadId);
        } catch (IllegalArgumentException | IllegalStateException | SecurityException error) {
            RuntimeLog.warn("Unable to queue download: " + RuntimeLog.safeUrl(url)
                    + "; exception=" + error.getClass().getSimpleName());
            showMessage("下载任务创建失败");
        }
    }

    private void registerCompletion() {
        if (receiverRegistered) return;
        try {
            ContextCompat.registerReceiver(activity, completion,
                    new IntentFilter(DownloadManager.ACTION_DOWNLOAD_COMPLETE),
                    ContextCompat.RECEIVER_EXPORTED);
            receiverRegistered = true;
        } catch (RuntimeException error) {
            RuntimeLog.warn("Download completion listener unavailable");
        }
    }

    private void reportCompletion(long id) {
        Boolean publicDestination = pending.get(id);
        if (publicDestination == null) return;
        DownloadManager manager = (DownloadManager) activity.getSystemService(Context.DOWNLOAD_SERVICE);
        if (manager == null) return;
        // Only trust the status of an ID we enqueued, as reported by DownloadManager.
        try (Cursor cursor = manager.query(new DownloadManager.Query().setFilterById(id))) {
            if (cursor == null || !cursor.moveToFirst()) return;
            int status = cursor.getInt(cursor.getColumnIndexOrThrow(DownloadManager.COLUMN_STATUS));
            if (status != DownloadManager.STATUS_SUCCESSFUL && status != DownloadManager.STATUS_FAILED) return;
            pending.remove(id);
            int reason = cursor.getInt(cursor.getColumnIndexOrThrow(DownloadManager.COLUMN_REASON));
            boolean saved = status == DownloadManager.STATUS_SUCCESSFUL;
            RuntimeLog.info("Download finished; status=" + (saved ? "saved" : "failed")
                    + ", id=" + id + ", reason=" + reason);
            showMessage(saved ? (publicDestination ? "下载完成，文件已存入公共下载" : "下载完成")
                    : "下载失败（系统错误码 " + reason + "）");
        } catch (RuntimeException error) {
            RuntimeLog.debug("Download status query unavailable");
        }
    }

    void close() {
        pending.clear();
        if (receiverRegistered) {
            activity.unregisterReceiver(completion);
            receiverRegistered = false;
        }
    }

    private static boolean safeHeaderValue(String value) {
        return value != null && !value.isEmpty() &&
                value.indexOf('\r') < 0 && value.indexOf('\n') < 0;
    }

    private void showMessage(String message) {
        activity.runOnUiThread(() ->
                Toast.makeText(activity, message, Toast.LENGTH_SHORT).show());
    }
}
