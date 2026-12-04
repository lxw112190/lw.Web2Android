const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const { test } = require("node:test");

const source = fs.readFileSync(require.resolve("./web/lw-file-save.js"), "utf8");

function makeClient(commit) {
    const requests = [];
    const chunks = [];
    const channel = {
        postMessage(raw) {
            const request = JSON.parse(raw);
            requests.push(request);
            let result = { status: "ready" };
            if (request.op === "begin") result.token = "transfer-id";
            else if (request.op === "chunk") {
                assert.equal(request.token, "transfer-id");
                chunks.push(Buffer.from(request.data, "base64"));
            } else if (request.op === "commit") result = commit;
            queueMicrotask(() => channel.onmessage({
                data: JSON.stringify({ ...result, id: request.id })
            }));
        }
    };
    const window = { LwFileExport: channel };
    vm.runInNewContext(source, { window, Blob, btoa, setTimeout, clearTimeout });
    return { client: window.LwFileSave, requests, chunks };
}

test("UTF-8 backup is split into bounded chunks and reconstructed byte for byte", async () => {
    const { client, requests, chunks } = makeClient({ status: "saved", fileName: "备份 (1).json" });
    const text = JSON.stringify({ 数据: "备份测试".repeat(174760) });
    const expected = Buffer.from(text, "utf8");
    const result = await client.saveText(text, {
        fileName: "备份.json", mime: "application/json", destination: "downloads"
    });
    assert.equal(result.status, "saved");
    assert.equal(result.fileName, "备份 (1).json");
    assert.equal(requests[0].destination, "downloads");
    assert.equal(requests[0].bytes, expected.length);
    assert.ok(chunks.length > 1 && chunks.every(chunk => chunk.length <= 48 * 1024));
    assert.deepEqual(Buffer.concat(chunks), expected);
});

test("binary bytes are preserved and cancellation reaches the page", async () => {
    const { client, requests, chunks } = makeClient({ status: "canceled" });
    const bytes = Uint8Array.of(0, 128, 255, 10);
    const result = await client.saveFile(new Blob([bytes], { type: "image/png" }), {
        fileName: "test.png"
    });
    assert.equal(requests[0].destination, "saveAs");
    assert.equal(requests[0].mime, "image/png");
    assert.deepEqual(Buffer.concat(chunks), Buffer.from(bytes));
    assert.equal(result.status, "canceled");
});

test("failure is reported instead of reporting a successful download", async () => {
    const { client } = makeClient({ status: "failed", code: "write_failed" });
    const result = await client.saveText("data", { fileName: "test.txt" });
    assert.equal(result.status, "failed");
    assert.equal(result.code, "write_failed");
});
