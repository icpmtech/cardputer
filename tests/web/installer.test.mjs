import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import test from "node:test";
import vm from "node:vm";

const source = (await readFile(new URL("../../docs/flash/installer.js", import.meta.url), "utf8"))
  .replace('import("https://unpkg.com/esp-web-tools@10.5.2/dist/web/install-button.js?module")', "globalThis.loadInstaller()")
  .replace("initialize();", "globalThis.done = initialize();");

async function run(response, supported = true, search = "") {
  const elements = {
    status: { textContent: "" },
    consent: { disabled: false, checked: false, addEventListener(_type, callback) { this.change = callback; } },
    installer: { hidden: true, setAttribute(name, value) { this[name] = value; } },
    connect: { disabled: true },
    "full-description": { hidden: false },
    "os-description": { hidden: true },
    "mesh-instructions": { hidden: false },
  };
  const requests = [];
  const context = {
    document: { querySelector: (selector) => elements[selector.slice(1)] },
    navigator: supported ? { serial: {} } : {},
    isSecureContext: true,
    location: { search },
    URLSearchParams,
    fetch: async (url) => { requests.push(url); return response; },
    loadInstaller: async () => {},
    customElements: { whenDefined: async () => {} },
    console: { error() {} },
  };
  vm.runInNewContext(source, context);
  await context.done;
  return { ...elements, requests };
}

function firmware(size) {
  const bytes = new Uint8Array(size);
  bytes[0] = 0xe9;
  return bytes;
}

test("valid full response requires consent before connecting", async () => {
  const elements = await run(new Response(firmware(0x10000 + 24)));
  assert.deepEqual(elements.requests, ["./firmware.bin"]);
  assert.equal(elements.installer.manifest, "./manifest.json");
  assert.equal(elements.installer.hidden, false);
  assert.equal(elements.connect.disabled, true);
  elements.consent.checked = true;
  elements.consent.change();
  assert.equal(elements.connect.disabled, false);
});

test("OS-only selects the matching binary and manifest", async () => {
  const elements = await run(new Response(firmware(0x10000 + 24)), true, "?versao=os");
  assert.deepEqual(elements.requests, ["./firmware-os.bin"]);
  assert.equal(elements.installer.manifest, "./manifest-os.json");
  assert.equal(elements["os-description"].hidden, false);
  assert.equal(elements["mesh-instructions"].hidden, true);
  assert.equal(elements.installer.hidden, false);
});

test("missing OS-only image cannot fall back to the full version", async () => {
  const elements = await run(new Response("<!DOCTYPE html>pagina inexistente"), true, "?versao=os");
  assert.deepEqual(elements.requests, ["./firmware-os.bin"]);
  assert.equal(elements.installer.manifest, "./manifest-os.json");
  assert.equal(elements.installer.hidden, true);
  assert.equal(elements.consent.disabled, true);
});

test("unknown versions cannot enable installation", async () => {
  const elements = await run(null, true, "?versao=desconhecida");
  assert.equal(elements.installer.hidden, true);
  assert.equal(elements.consent.disabled, true);
  assert.deepEqual(elements.requests, []);
});

test("valid partial response uses total size from Content-Range", async () => {
  const response = new Response(firmware(24), {
    status: 206,
    headers: { "Content-Range": "bytes 0-23/65560" },
  });
  assert.equal((await run(response)).installer.hidden, false);
});

test("HTML fallback, missing range size and truncated firmware remain disabled", async () => {
  const responses = [
    new Response("<!DOCTYPE html>pagina inexistente"),
    new Response(firmware(24), { status: 206 }),
    new Response(firmware(24), { status: 206, headers: { "Content-Range": "bytes 0-23/24" } }),
    new Response(firmware(24)),
    new Response(null, { status: 404 }),
  ];
  for (const response of responses) {
    const elements = await run(response);
    assert.equal(elements.installer.hidden, true);
    assert.equal(elements.consent.disabled, true);
  }
});

test("unsupported browsers cannot connect", async () => {
  const elements = await run(null, false);
  assert.equal(elements.installer.hidden, true);
  assert.equal(elements.consent.disabled, true);
});
