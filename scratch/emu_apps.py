import json, urllib.request, re
URL = "http://127.0.0.1:4181/action"
def send(b):
    r = urllib.request.Request(URL, data=json.dumps(b).encode(), headers={"Content-Type":"application/json"})
    return json.loads(urllib.request.urlopen(r, timeout=60).read().decode())
def textos(st): return [o["text"] for o in st.get("ops",[]) if o.get("kind")=="text" and o.get("text")]
def key(c): return send({"type":"key","value":c})
def special(v): return send({"type":"special","value":v})
def tick(n=300): return send({"type":"tick","value":n})
def volta_menu():
    for v in ["DEL", "FN_DEL", "DEL", "FN_DEL"]:
        st = special(v); tick()
        if st.get("screen") == "Menu": return st
    return st
teclas = list("12345678" "vmtqe9gcjroxhdanusbpkz")
linhas = []
volta_menu()
for t in teclas:
    volta_menu()
    st = key(t); tick(500)
    ecra = st.get("screen"); txt = " | ".join(textos(st))
    erro = re.search(r"erro|falh|panic|nao disponivel|indispon", txt, re.I)
    back = volta_menu().get("screen") == "Menu"
    linhas.append((t, ecra, bool(erro), back, txt[:90]))
for t, ecra, erro, back, txt in linhas:
    print(f"{t}  {ecra:<14} {'ERRO?' if erro else 'ok   '} {'volta-menu' if back else 'NAO VOLTA'}  {txt if (erro or ecra=='Menu') else ''}")
