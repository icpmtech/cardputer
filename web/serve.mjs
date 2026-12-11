import { createServer } from "node:http";
import { stat, readFile } from "node:fs/promises";

const files = new Map([
  ["/", ["index.html", "text/html; charset=utf-8"]],
  ["/index.html", ["index.html", "text/html; charset=utf-8"]],
  ["/installer.js", ["installer.js", "text/javascript; charset=utf-8"]],
  ["/manifest.json", ["manifest.json", "application/json"]],
  ["/manifest-os.json", ["manifest-os.json", "application/json"]],
  ["/firmware.bin", ["firmware.bin", "application/octet-stream"]],
  ["/firmware-os.bin", ["firmware-os.bin", "application/octet-stream"]],
]);

const server = createServer(async (request, response) => {
  if (request.method !== "GET" && request.method !== "HEAD") {
    response.writeHead(405, { Allow: "GET, HEAD" }).end("Method not allowed");
    return;
  }
  const file = files.get(request.url.split("?")[0]);
  if (!file) {
    response.writeHead(404).end("Not found");
    return;
  }
  try {
    const path = new URL(`../docs/flash/${file[0]}`, import.meta.url);
    const metadata = await stat(path);
    const content = request.method === "HEAD" ? null : await readFile(path);
    response.writeHead(200, {
      "Content-Type": file[1],
      "Content-Length": metadata.size,
      "Cache-Control": "no-store",
      "X-Content-Type-Options": "nosniff",
    }).end(content);
  } catch (error) {
    if (error.code === "ENOENT") {
      response.writeHead(404).end("File missing. Prepare the web firmware first.");
    } else {
      console.error(error);
      response.writeHead(500).end("Unable to read file");
    }
  }
});

server.on("error", (error) => {
  console.error(`Nao foi possivel iniciar o servidor: ${error.message}`);
  process.exitCode = 1;
});
server.listen(8090, "127.0.0.1", () => {
  console.log("Instalador: http://localhost:8090 (Ctrl+C para parar)");
});
