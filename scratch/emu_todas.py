import json, urllib.request, re
URL = "http://127.0.0.1:4181/action"
def send(b):
    r = urllib.request.Request(URL, data=json.dumps(b).encode(), headers={"Content-Type":"application/json"})
    return json.loads(urllib.request.urlopen(r, timeout=30).read().decode())
def textos(st): return [o["text"] for o in st.get("ops",[]) if o.get("kind")=="text" and o.get("text")]
def key(c): return send({"type":"key","value":c})
def special(v): return send({"type":"special","value":v})
def tick(): return send({"type":"tick","value":300})
# Coleta os atalhos de cada pagina do menu
atalhos = {}
for pagina in range(6):
    st = special("DEL"); st = tick()
    t = textos(st)
    if st.get("screen") != "Menu": print("menu inesperado", st.get("screen")); break
    for i,x in enumerate(t[:-1]):
        if re.fullmatch(r"[0-9a-z]", t[i+1] if i+1 < len(t) else "") and x not in ("CARDPUTER OS",):
            atalhos.setdefault(x, t[i+1])
    key("e") if False else None
    # proxima pagina
    before = t
    st = key("e"); st = tick()
    if textos(st) == before: break
print("atalhos encontrados:", len(atalhos))
resultados = []
for nome, tecla in atalhos.items():
    special("DEL"); tick()
    st = key(tecla); tick()
    ecra = st.get("screen")
    txt = " | ".join(textos(st))
    erro = bool(re.search(r"erro|falh|panic", txt, re.I))
    resultados.append((nome, tecla, ecra, erro))
    special("DEL"); tick()
for n,t,e,er in resultados:
    print(f"{t}  {n:<22} -> {e:<14} {'ERRO no texto' if er else 'ok'}")
st = special("DEL"); print("fim, ecra:", st.get("screen"))
