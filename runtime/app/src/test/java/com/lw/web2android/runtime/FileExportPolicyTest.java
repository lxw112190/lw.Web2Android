package com.lw.web2android.runtime;

import static org.junit.Assert.assertFalse;
import static org.junit.Assert.assertTrue;

import org.junit.Test;

public final class FileExportPolicyTest {
    @Test public void namesAllowChineseButRejectPathsAndControlCharacters() {
        assertTrue(FileExportPolicy.validName("象棋自习室-备份.json"));
        assertFalse(FileExportPolicy.validName("../backup.json"));
        assertFalse(FileExportPolicy.validName("dir\\backup.json"));
        assertFalse(FileExportPolicy.validName("backup\n.json"));
        assertFalse(FileExportPolicy.validName("backup\u202E.json"));
        assertFalse(FileExportPolicy.validName(new String(new char[201]).replace('\0', '中')));
    }

    @Test public void mimeIsAConcreteTypeWithoutParameters() {
        assertTrue(FileExportPolicy.validMime("application/json"));
        assertTrue(FileExportPolicy.validMime("application/octet-stream"));
        assertFalse(FileExportPolicy.validMime("text/*"));
        assertFalse(FileExportPolicy.validMime("text/plain; charset=utf-8"));
    }

    @Test public void chunkMustFitBothTheProtocolAndDeclaredSize() {
        assertTrue(FileExportPolicy.fitsChunk(FileExportPolicy.CHUNK_BYTES, 0, FileExportPolicy.MAX_BYTES));
        assertTrue(FileExportPolicy.fitsChunk(1, 9, 10));
        assertFalse(FileExportPolicy.fitsChunk(2, 9, 10));
        assertFalse(FileExportPolicy.fitsChunk(0, 0, 0));
        assertFalse(FileExportPolicy.fitsChunk(FileExportPolicy.CHUNK_BYTES + 1, 0, FileExportPolicy.MAX_BYTES));
    }
}
