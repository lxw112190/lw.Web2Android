package com.lw.web2android.runtime;

import android.annotation.TargetApi;
import android.app.Activity;
import android.content.ContentResolver;
import android.content.ContentValues;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.os.Build;
import android.os.Environment;
import android.os.Handler;
import android.os.Looper;
import android.provider.DocumentsContract;
import android.provider.MediaStore;
import android.provider.OpenableColumns;
import android.util.Base64;
import android.webkit.WebView;

import androidx.webkit.JavaScriptReplyProxy;
import androidx.webkit.WebMessageCompat;
import androidx.webkit.WebViewCompat;
import androidx.webkit.WebViewFeature;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.OutputStream;
import java.util.Collections;
import java.util.UUID;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

/** Bounded, acknowledged transfer from an opted-in packaged page. */
final class RuntimeFileExport {
    static final String LOCAL_ORIGIN = "https://appassets.androidplatform.net";
    private static final String CHANNEL = "LwFileExport";
    private static final int PICK_DOCUMENT = 5301;
    private static final long IDLE_MILLIS = 60_000;
    private static final String TEMP_PREFIX = "lw-export-";

    private final MainActivity activity;
    private final WebView webView;
    private final ExecutorService worker = Executors.newSingleThreadExecutor();
    private final Handler ui = new Handler(Looper.getMainLooper());
    private final Runnable timeout = () -> clearTransfer("timed_out");
    private Transfer active;
    private boolean pickerOpen;
    private boolean closed;

    RuntimeFileExport(MainActivity activity, WebView webView) {
        this.activity = activity;
        this.webView = webView;
        WebViewCompat.addWebMessageListener(webView, CHANNEL, Collections.singleton(LOCAL_ORIGIN),
                this::onMessage);
        worker.execute(this::cleanStaleCache);
        RuntimeLog.info("File export enabled; protocol=1");
    }

    private static final class Transfer {
        final String token = UUID.randomUUID().toString();
        final File file;
        final String name;
        final String mime;
        final long bytes;
        final boolean publicDownload;
        long written;
        boolean busy;
        JavaScriptReplyProxy commitReply;
        String commitId;

        Transfer(File file, String name, String mime, long bytes, boolean publicDownload) {
            this.file = file;
            this.name = name;
            this.mime = mime;
            this.bytes = bytes;
            this.publicDownload = publicDownload;
        }
    }

    private void onMessage(WebView view, WebMessageCompat message, Uri origin, boolean mainFrame,
                           JavaScriptReplyProxy reply) {
        if (closed || !mainFrame || view != webView || !LOCAL_ORIGIN.equals(origin.toString())
                || !MainActivity.isTrustedLocalPage(view.getUrl())) return;
        if (message.getType() != WebMessageCompat.TYPE_STRING) return;
        String raw = message.getData();
        if (raw == null || raw.length() > FileExportPolicy.MAX_MESSAGE_CHARS) return;
        String id = "";
        try {
            JSONObject request = new JSONObject(raw);
            id = request.getString("id");
            if (!id.matches("[0-9]{1,16}")) return;
            String operation = request.getString("op");
            if ("begin".equals(operation)) {
                begin(request, id, reply);
            } else if (active != null && active.token.equals(request.optString("token"))
                    && !active.busy && active.commitReply == null) {
                if ("chunk".equals(operation)) append(request, id, reply);
                else if ("commit".equals(operation)) commit(id, reply);
                else if ("abort".equals(operation)) {
                    clearTransfer("aborted");
                    send(reply, id, "canceled", null, null, null);
                } else send(reply, id, "failed", "invalid_request", null, null);
            } else send(reply, id, "failed", "invalid_transfer", null, null);
        } catch (JSONException | IllegalArgumentException error) {
            send(reply, id, "failed", "invalid_request", null, null);
        }
    }

    private void begin(JSONObject request, String id, JavaScriptReplyProxy reply) throws JSONException {
        if (active != null || pickerOpen) {
            send(reply, id, "failed", "busy", null, null);
            return;
        }
        String name = request.getString("fileName");
        String mime = request.getString("mime");
        long bytes = request.getLong("bytes");
        String destination = request.getString("destination");
        if (request.optInt("version") != 1 || !FileExportPolicy.validName(name)
                || !FileExportPolicy.validMime(mime)
                || !("downloads".equals(destination) || "saveAs".equals(destination))
                || bytes < 0 || bytes > FileExportPolicy.MAX_BYTES) {
            send(reply, id, "failed", "invalid_options", null, null);
            return;
        }
        File file = new File(activity.getCacheDir(), TEMP_PREFIX + UUID.randomUUID());
        Transfer transfer = new Transfer(file, name, mime, bytes,
                Build.VERSION.SDK_INT >= 29 && "downloads".equals(destination));
        active = transfer;
        transfer.busy = true;
        armTimeout();
        worker.execute(() -> {
            boolean created = false;
            try {
                created = transfer.file.createNewFile();
            } catch (IOException | SecurityException ignored) {
                // Reply through the same failure path as a false result.
            }
            boolean success = created;
            ui.post(() -> {
                if (active != transfer) return;
                transfer.busy = false;
                if (success) {
                    armTimeout();
                    send(reply, id, "ready", null, transfer.token, null);
                } else {
                    clearTransfer("cache_failed");
                    send(reply, id, "failed", "cache_failed", null, null);
                }
            });
        });
    }

    private void append(JSONObject request, String id, JavaScriptReplyProxy reply) throws JSONException {
        Transfer transfer = active;
        byte[] data = Base64.decode(request.getString("data"), Base64.NO_WRAP);
        if (!FileExportPolicy.fitsChunk(data.length, transfer.written, transfer.bytes)) {
            clearTransfer("invalid_chunk");
            send(reply, id, "failed", "invalid_chunk", null, null);
            return;
        }
        transfer.busy = true;
        armTimeout();
        worker.execute(() -> {
            boolean success = false;
            try (FileOutputStream output = new FileOutputStream(transfer.file, true)) {
                output.write(data);
                output.flush();
                success = true;
            } catch (IOException | SecurityException ignored) {
                success = false;
            }
            boolean stored = success;
            ui.post(() -> {
                if (active != transfer) return;
                transfer.busy = false;
                if (stored) {
                    transfer.written += data.length;
                    armTimeout();
                    send(reply, id, "ready", null, null, null);
                } else {
                    clearTransfer("cache_failed");
                    send(reply, id, "failed", "cache_failed", null, null);
                }
            });
        });
    }

    @SuppressWarnings("deprecation")
    private void commit(String id, JavaScriptReplyProxy reply) {
        Transfer transfer = active;
        if (transfer.written != transfer.bytes) {
            clearTransfer("incomplete");
            send(reply, id, "failed", "incomplete", null, null);
            return;
        }
        ui.removeCallbacks(timeout);
        transfer.commitReply = reply;
        transfer.commitId = id;
        if (transfer.publicDownload) {
            persist(transfer, null);
            return;
        }
        Intent intent = new Intent(Intent.ACTION_CREATE_DOCUMENT)
                .addCategory(Intent.CATEGORY_OPENABLE)
                .setType(transfer.mime)
                .putExtra(Intent.EXTRA_TITLE, transfer.name);
        try {
            activity.startActivityForResult(intent, PICK_DOCUMENT);
            pickerOpen = true;
        } catch (RuntimeException error) {
            finish(transfer, "failed", "picker_unavailable", null);
        }
    }

    boolean onActivityResult(int requestCode, int resultCode, Intent data) {
        if (requestCode != PICK_DOCUMENT) return false;
        if (!pickerOpen) return true;
        pickerOpen = false;
        Transfer transfer = active;
        Uri uri = data == null ? null : data.getData();
        if (transfer == null || transfer.commitReply == null) {
            if (!closed && resultCode == Activity.RESULT_OK && isContent(uri)) {
                worker.execute(() -> deleteDocument(uri));
            }
        } else if (resultCode == Activity.RESULT_CANCELED) {
            finish(transfer, "canceled", null, null);
        } else if (resultCode != Activity.RESULT_OK || !isContent(uri)) {
            finish(transfer, "failed", "invalid_destination", null);
        } else {
            persist(transfer, uri);
        }
        return true;
    }

    private static boolean isContent(Uri uri) {
        return uri != null && "content".equals(uri.getScheme());
    }

    private void persist(Transfer transfer, Uri document) {
        transfer.busy = true;
        worker.execute(() -> {
            String name = null;
            try {
                name = transfer.publicDownload && Build.VERSION.SDK_INT >= 29
                        ? saveToDownloads(transfer) : saveDocument(transfer, document);
            } catch (IOException | RuntimeException error) {
                RuntimeLog.warn("File export write failed; exception=" + error.getClass().getSimpleName());
            }
            String savedName = name;
            ui.post(() -> finish(transfer, savedName == null ? "failed" : "saved",
                    savedName == null ? "write_failed" : null, savedName));
        });
    }

    @TargetApi(29)
    private String saveToDownloads(Transfer transfer) throws IOException {
        ContentResolver resolver = activity.getContentResolver();
        ContentValues fields = new ContentValues();
        fields.put(MediaStore.Downloads.DISPLAY_NAME, transfer.name);
        fields.put(MediaStore.Downloads.MIME_TYPE, transfer.mime);
        fields.put(MediaStore.Downloads.RELATIVE_PATH, Environment.DIRECTORY_DOWNLOADS + "/");
        fields.put(MediaStore.Downloads.IS_PENDING, 1);
        Uri uri = resolver.insert(MediaStore.Downloads.EXTERNAL_CONTENT_URI, fields);
        if (uri == null) throw new IOException("Downloads insert failed");
        boolean published = false;
        try {
            copyFile(transfer, uri);
            fields.clear();
            fields.put(MediaStore.Downloads.IS_PENDING, 0);
            if (resolver.update(uri, fields, null, null) != 1) throw new IOException("Publishing failed");
            published = true;
            return displayName(uri, transfer.name);
        } finally {
            if (!published) {
                try {
                    resolver.delete(uri, null, null);
                } catch (RuntimeException error) {
                    RuntimeLog.warn("File export pending entry cleanup failed");
                }
            }
        }
    }

    private String saveDocument(Transfer transfer, Uri uri) throws IOException {
        try {
            copyFile(transfer, uri);
        } catch (IOException | RuntimeException error) {
            deleteDocument(uri);
            throw error;
        }
        return displayName(uri, transfer.name);
    }

    private void copyFile(Transfer transfer, Uri uri) throws IOException {
        try (FileInputStream input = new FileInputStream(transfer.file);
             OutputStream output = activity.getContentResolver().openOutputStream(uri, "wt")) {
            if (output == null) throw new IOException("No output stream");
            byte[] buffer = new byte[FileExportPolicy.CHUNK_BYTES];
            long copied = 0;
            for (int read; (read = input.read(buffer)) != -1; ) {
                output.write(buffer, 0, read);
                copied += read;
            }
            if (copied != transfer.bytes) throw new IOException("Export size mismatch");
        }
    }

    private String displayName(Uri uri, String fallback) {
        try (Cursor cursor = activity.getContentResolver().query(uri,
                new String[] {OpenableColumns.DISPLAY_NAME}, null, null, null)) {
            if (cursor != null && cursor.moveToFirst()) {
                String name = cursor.getString(0);
                if (name != null && !name.isEmpty()) return name;
            }
        } catch (RuntimeException ignored) {
            // The write has already completed. Some document providers omit a name.
        }
        return fallback;
    }

    private void deleteDocument(Uri uri) {
        try {
            if (!DocumentsContract.deleteDocument(activity.getContentResolver(), uri)) {
                RuntimeLog.warn("File export incomplete document cleanup failed");
            }
        } catch (Exception error) {
            RuntimeLog.warn("File export incomplete document cleanup failed");
        }
    }

    private void finish(Transfer transfer, String status, String reason, String name) {
        RuntimeLog.info("File export finished; status=" + status + ", bytes=" + transfer.bytes
                + ", destination=" + (transfer.publicDownload ? "downloads" : "saveAs")
                + (reason == null ? "" : ", reason=" + reason));
        if (active != transfer) return;
        clearTransfer(null);
        send(transfer.commitReply, transfer.commitId, status, reason, null, name);
    }

    private void armTimeout() {
        ui.removeCallbacks(timeout);
        ui.postDelayed(timeout, IDLE_MILLIS);
    }

    private void clearTransfer(String reason) {
        ui.removeCallbacks(timeout);
        Transfer transfer = active;
        active = null;
        if (transfer != null) {
            worker.execute(() -> removeCache(transfer.file));
            if (reason != null) RuntimeLog.debug("File export transfer cleared; reason=" + reason);
        }
    }

    private void cleanStaleCache() {
        long cutoff = System.currentTimeMillis() - 24L * 60 * 60 * 1000;
        File[] files = activity.getCacheDir().listFiles(
                (dir, name) -> name.startsWith(TEMP_PREFIX));
        if (files == null) return;
        for (File file : files) {
            if (file.isFile() && file.lastModified() < cutoff) removeCache(file);
        }
    }

    private static void removeCache(File file) {
        if (file.exists() && !file.delete()) RuntimeLog.warn("File export cache cleanup failed");
    }

    void onNavigation() {
        clearTransfer("navigation");
    }

    void close() {
        closed = true;
        clearTransfer("destroyed");
        worker.shutdown();
        if (WebViewFeature.isFeatureSupported(WebViewFeature.WEB_MESSAGE_LISTENER)) {
            WebViewCompat.removeWebMessageListener(webView, CHANNEL);
        }
    }

    private static void send(JavaScriptReplyProxy reply, String id, String status,
                             String reason, String token, String fileName) {
        try {
            JSONObject result = new JSONObject().put("id", id).put("status", status);
            if (reason != null) result.put("code", reason);
            if (token != null) result.put("token", token);
            if (fileName != null) result.put("fileName", fileName);
            reply.postMessage(result.toString());
        } catch (JSONException | RuntimeException error) {
            RuntimeLog.debug("File export reply unavailable");
        }
    }
}
