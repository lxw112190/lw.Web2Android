(() => {
    "use strict";
    const channel = window.LwFileExport;
    const maxBytes = 32 * 1024 * 1024;
    const chunkBytes = 48 * 1024;
    let busy = false;
    let nextId = 0;
    const pending = new Map();

    if (channel && typeof channel.postMessage === "function") {
        channel.onmessage = event => {
            let result;
            try {
                result = JSON.parse(event.data);
            } catch {
                return;
            }
            const respond = result && pending.get(result.id);
            if (respond) respond(result);
        };
    }

    const failed = code => ({ status: "failed", code });

    function send(op, payload, timeout = 45_000) {
        const id = String(++nextId);
        return new Promise(resolve => {
            const timer = timeout ? setTimeout(() => done(failed("timed_out")), timeout) : null;
            function done(result) {
                clearTimeout(timer);
                pending.delete(id);
                resolve(result);
            }
            pending.set(id, done);
            try {
                channel.postMessage(JSON.stringify({ ...payload, id, op }));
            } catch {
                done(failed("transport_error"));
            }
        });
    }

    async function encodeChunk(blob) {
        const bytes = new Uint8Array(await blob.arrayBuffer());
        let binary = "";
        for (let offset = 0; offset < bytes.length; offset += 8192) {
            binary += String.fromCharCode(...bytes.subarray(offset, offset + 8192));
        }
        return btoa(binary);
    }

    async function saveFile(blob, { fileName, mime, destination = "saveAs" } = {}) {
        if (!channel || typeof channel.postMessage !== "function") return failed("unsupported");
        if (!(blob instanceof Blob) || typeof fileName !== "string" || !fileName) {
            return failed("invalid_options");
        }
        if (blob.size > maxBytes) return failed("too_large");
        if (busy) return failed("busy");
        busy = true;
        let token;
        try {
            const started = await send("begin", {
                version: 1, fileName, destination, bytes: blob.size,
                mime: (mime || blob.type || "application/octet-stream").split(";")[0].trim()
            });
            if (started.status !== "ready") return started;
            token = started.token;
            for (let offset = 0; offset < blob.size; offset += chunkBytes) {
                const data = await encodeChunk(blob.slice(offset, offset + chunkBytes));
                const result = await send("chunk", { token, data });
                if (result.status !== "ready") return result;
            }
            // Keep the request pending until the user closes the system document picker.
            const saved = await send("commit", { token }, 0);
            if (saved.status === "saved" || saved.status === "canceled") token = undefined;
            return saved;
        } catch {
            return failed("transport_error");
        } finally {
            if (token) {
                // Best-effort cleanup. Commit and failure already release completed transfers.
                void send("abort", { token }, 2000);
            }
            busy = false;
        }
    }

    window.LwFileSave = Object.freeze({
        available: Boolean(channel && typeof channel.postMessage === "function"),
        saveFile,
        saveText(text, options = {}) {
            if (typeof text !== "string") return Promise.resolve(failed("invalid_options"));
            const mime = options.mime || "text/plain";
            return saveFile(new Blob([text], { type: mime }), { ...options, mime });
        }
    });
})();
