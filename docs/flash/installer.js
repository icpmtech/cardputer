const status = document.querySelector("#status");
const consent = document.querySelector("#consent");
const installer = document.querySelector("#installer");
const connect = document.querySelector("#connect");

async function initialize() {
  const variant = new URLSearchParams(location.search).get("versao");
  if (variant !== null && variant !== "os") {
    status.textContent = "Versao desconhecida. Escolha uma das versoes acima.";
    consent.disabled = true;
    return;
  }
  const osOnly = variant === "os";
  document.querySelector("#full-description").hidden = osOnly;
  document.querySelector("#os-description").hidden = !osOnly;
  document.querySelector("#mesh-instructions").hidden = osOnly;
  const firmware = osOnly ? "./firmware-os.bin" : "./firmware.bin";
  installer.setAttribute("manifest", osOnly ? "./manifest-os.json" : "./manifest.json");
  if (!globalThis.isSecureContext || !("serial" in navigator)) {
    status.textContent = "Web Serial indisponivel. Use Chrome de computador em http://localhost:8090 ou HTTPS.";
    consent.disabled = true;
    return;
  }

  try {
    const response = await fetch(firmware, {
      headers: { Range: "bytes=0-23" },
      cache: "no-store",
    });
    if (!response.ok) {
      throw new Error("Firmware indisponivel. Nao e possivel iniciar a gravacao.");
    }
    const header = new Uint8Array(await response.arrayBuffer());
    const range = response.headers.get("content-range");
    const rangeMatch = range && /^bytes 0-23\/(\d+)$/.exec(range);
    const size = response.status === 206 ? (rangeMatch ? Number(rangeMatch[1]) : 0) : header.length;
    if (size < 0x10000 + 24 || header.length < 24 || header[0] !== 0xe9) {
      throw new Error("Firmware invalido ou incompleto. Nao e possivel iniciar a gravacao.");
    }
    await import("https://unpkg.com/esp-web-tools@10.5.2/dist/web/install-button.js?module");
    await customElements.whenDefined("esp-web-install-button");
    installer.hidden = false;
    connect.disabled = !consent.checked;
    status.textContent = "Pronto. Confirme o aviso para ativar a ligacao USB.";
    consent.addEventListener("change", () => {
      connect.disabled = !consent.checked;
    });
  } catch (error) {
    consent.disabled = true;
    status.textContent = `Nao foi possivel preparar o instalador: ${error.message}`;
    console.error(error);
  }
}

initialize();
