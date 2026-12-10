const status = document.querySelector("#status");
const consent = document.querySelector("#consent");
const installer = document.querySelector("#installer");
const connect = document.querySelector("#connect");

async function initialize() {
  if (!globalThis.isSecureContext || !("serial" in navigator)) {
    status.textContent = "Web Serial indisponivel. Use Chrome de computador em http://localhost:8090 ou HTTPS.";
    consent.disabled = true;
    return;
  }

  try {
    const response = await fetch("./firmware.bin", { method: "HEAD", cache: "no-store" });
    if (!response.ok) {
      throw new Error("Firmware em falta. Execute scripts\\Prepare-WebFlash.ps1 depois de compilar.");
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
