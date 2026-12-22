import json, sys, urllib.request
URL = "http://127.0.0.1:4181/action"
def send(body):
    req = urllib.request.Request(URL, data=json.dumps(body).encode(), headers={"Content-Type": "application/json"})
    return json.loads(urllib.request.urlopen(req, timeout=20).read().decode())
def textos(st):
    return [o["text"] for o in st.get("ops", []) if o.get("kind") == "text" and o.get("text")]
def key(c): return send({"type": "key", "value": c})
def special(v): return send({"type": "special", "value": v})
steps = sys.argv[1:]
for s in steps:
    if s.startswith("k:"):
        for c in s[2:]: st = key(c)
    elif s == "ENTER": st = special("ENTER")
    elif s == "BACK": st = special("BACKSPACE")
    elif s.startswith("tick"): st = send({"type": "tick", "value": 300})
    elif s == "state": st = send({"type": "state"})
    print(f"[{s}] ecra={st.get('screen')} :: " + " | ".join(textos(st)))
