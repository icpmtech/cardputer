import math, struct, wave, sys
RATE=8000; BLOCK=256
VOZ,RUIDO,EXPL,SIL=1,2,3,0
T={
 'a':(VOZ,800,1300,2600,110,100),'e':(VOZ,500,1900,2500,100,100),'i':(VOZ,300,2300,3000,90,95),
 'o':(VOZ,500,900,2400,110,100),'u':(VOZ,320,800,2300,90,95),'m':(VOZ,250,1000,2300,80,70),
 'n':(VOZ,250,1600,2500,70,70),'l':(VOZ,350,1100,2500,70,75),'r':(VOZ,400,1300,1600,60,75),
 's':(RUIDO,5000,0,0,90,60),'#':(RUIDO,2800,0,0,110,55),'f':(RUIDO,3000,0,0,80,45),
 'z':(RUIDO,4000,0,0,80,45),'v':(RUIDO,1500,0,0,70,40),'p':(EXPL,1500,0,0,60,60),
 'k':(EXPL,1500,0,0,60,60),'t':(EXPL,1500,0,0,60,60),'b':(EXPL,800,0,0,60,60),
 'd':(EXPL,800,0,0,60,60),'g':(EXPL,800,0,0,60,60),'j':(VOZ,0,0,0,0,0),
}
for d,v in zip('0123456789',['o','u','e','i','a','e','o','u','i','a']): T[d]=T[v]
T[' ']=(SIL,0,0,0,120,0); T['.']=T['!']=T['?']=(SIL,0,0,0,300,0); T[',']=(SIL,0,0,0,150,0)
T['j']=T['z']

def normaliza(s):
    out=[]; base=[]
    for ch in s.lower():
        if ch.isalpha() or ch.isdigit() or ch in '.,!?': base.append(ch)
        else: base.append(' ')
    n=len(base); i=0; res=[]
    while i<n:
        ch=base[i]; nxt=base[i+1] if i+1<n else ''
        o=''
        if ch=='c':
            if nxt=='h': o='#'; i+=1
            else: o='s' if nxt in ('e','i') else 'k'
        elif ch=='g': o='j' if nxt in ('e','i') else 'g'
        elif ch=='h': o=''
        elif ch=='x': o='s'
        elif ch=='q': o='k'
        elif ch=='w': o='u'
        elif ch=='y': o='i'
        elif ch=='j': o='z'
        elif ch==' ':
            o='' if (not res or res[-1]==' ') else ' '
        elif ch in T: o=ch
        if o: res.append(o)
        i+=1
    return res[:160]

def sintetiza(texto, pitch=120.0, ganho_v=0.05, ganho_r=0.12, ganho_e=0.12):
    seq=normaliza(texto)
    st={'y1':[0,0,0],'y2':[0,0,0],'a':[1,1,1],'b':[0,0,0],'c':[0,0,0]}
    semente=0x2545F491; pc=0; periodo=RATE//pitch  # RATE/120 integer in C
    periodo=int(RATE/120)
    def ruido():
        nonlocal semente
        semente^=(semente<<13)&0xFFFFFFFF; semente^=semente>>17; semente^=(semente<<5)&0xFFFFFFFF
        return (semente&0xFFFF)/32768.0-1.0
    def define(k,f,bw):
        r=math.exp(-math.pi*bw/RATE); st['b'][k]=2*r*math.cos(2*math.pi*f/RATE); st['c'][k]=-r*r
        st['a'][k]=1-st['b'][k]-st['c'][k]
    def passa(k): st['a'][k]=1; st['b'][k]=0; st['c'][k]=0
    idx=0; atual=None; restam=0
    def prox():
        nonlocal idx,atual,restam
        if idx>=len(seq): return False
        f=T[seq[idx]]; idx+=1
        atual=f; restam=f[4]*RATE//1000
        if f[0]==VOZ:
            define(0,f[1],90); define(1,f[2],110); define(2,f[3],170)
        else:
            define(0,f[1],1200); passa(1); passa(2)
        return True
    out=[]; fim=False
    total=0
    while True:
        if fim: break
        for i in range(BLOCK):
            if restam==0 and not prox():
                fim=True; out.extend([0]*(BLOCK-i)); break
            x=0.0; g=0.0
            if atual[0]==VOZ:
                pc+=1
                if pc>=periodo: pc=0; x=1.0
                g=ganho_v
            elif atual[0]==RUIDO:
                x=ruido(); g=ganho_r
            elif atual[0]==EXPL:
                frac=restam/(atual[4]*RATE/1000.0); x=ruido()*frac; g=ganho_e
            y=x
            for k in range(3):
                s=st['a'][k]*y+st['b'][k]*st['y1'][k]+st['c'][k]*st['y2'][k]
                st['y2'][k]=st['y1'][k]; st['y1'][k]=s; y=s
            if atual[0]==SIL: y=0.0
            v=y*g*(atual[5]/100.0)*32767.0
            v=max(-32767.0,min(32767.0,v))
            out.append(int(v)); restam-=1
        if fim: break
    return seq,out

if __name__=='__main__':
    texto=sys.argv[1] if len(sys.argv)>1 else 'mensagem enviada'
    seq,s=sintetiza(texto)
    peak=max(abs(v) for v in s); rms=math.sqrt(sum(v*v for v in s)/len(s))
    clip=sum(1 for v in s if abs(v)>=32767)
    print('fonemas:',''.join(seq))
    print('amostras:',len(s),'duracao_s: %.2f'%(len(s)/RATE))
    print('pico: %d (%.0f%% do maximo)'%(peak,100*peak/32767),' rms: %.0f'%rms,' amostras cortadas:',clip)
    print('ativas (>1000):', sum(1 for v in s if abs(v)>1000),'de',len(s))
