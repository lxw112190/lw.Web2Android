package com.lw.web2android.runtime;

import java.nio.charset.StandardCharsets;
import java.util.regex.Pattern;

final class FileExportPolicy {
    static final int MAX_BYTES = 32 * 1024 * 1024;
    static final int CHUNK_BYTES = 48 * 1024;
    static final int MAX_MESSAGE_CHARS = 66 * 1024;
    private static final Pattern MIME = Pattern.compile("[a-zA-Z0-9!#$&^_.+-]+/[a-zA-Z0-9!#$&^_.+-]+");
    private static final Pattern INVALID_NAME = Pattern.compile("[\\\\/:*?\"<>|\\p{Cc}\\p{Cf}]");

    private FileExportPolicy() {}

    static boolean validName(String name) {
        return !name.isEmpty() && !name.startsWith(".") && !name.endsWith(".")
                && name.equals(name.trim()) && name.getBytes(StandardCharsets.UTF_8).length <= 200
                && !INVALID_NAME.matcher(name).find();
    }

    static boolean validMime(String mime) {
        return mime.length() <= 127 && MIME.matcher(mime).matches();
    }

    static boolean fitsChunk(int bytes, long written, long declared) {
        return bytes > 0 && bytes <= CHUNK_BYTES && written >= 0 && written <= declared
                && bytes <= declared - written;
    }
}
