import io
p='D:/cardputer/tools/emulador/test/voz.test.js'
s=io.open(p,encoding='utf-8').read()
old="""test('rotas do aparelho nao respondem com o host publico', async () => {
  const r = await fetch(`${BASE}/voz/aparelho/sinal`, { headers: { host: 'voz.sabemos.app' } });
  assert.equal(r.status, 401, 'sem token, o host publico recusa');
});"""
new="""// fetch nao deixa mudar o cabecalho Host: usa-se o modulo http.
function pedidoComHost(caminho, host) {
  return new Promise((resolve, reject) => {
    const req = http.request({ host: '127.0.0.1', port: PORTA, path: caminho, method: 'GET', headers: { Host: host } }, (res) => {
      res.resume();
      resolve(res.statusCode);
    });
    req.on('error', reject);
    req.end();
  });
}

test('host publico sem token: a rota do aparelho nao responde (401)', async () => {
  assert.equal(await pedidoComHost('/voz/aparelho/sinal', 'voz.sabemos.app'), 401);
});"""
assert s.count(old)==1
s=s.replace(old,new)
s=s.replace("const os = require('node:os');","const os = require('node:os');\nconst http = require('node:http');")
io.open(p,'w',encoding='utf-8',newline='').write(s)
print('ok')
