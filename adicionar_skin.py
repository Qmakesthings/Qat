"""Recorta a sprite sheet e gera os frames das animações."""
from pathlib import Path
import numpy as np, cv2
from PIL import Image, ImageDraw
from scipy import ndimage as nd

import sys, argparse, tempfile, struct, hashlib, urllib.request
ap = argparse.ArgumentParser(description='Cria um .qskin e atualiza o skins.txt')
ap.add_argument('png'); ap.add_argument('id', help='letras, números e _ (ex.: Panda)')
ap.add_argument('--en'); ap.add_argument('--pt'); ap.add_argument('--patas', help='cor R,G,B (senão é tirada da imagem)')
ap.add_argument('--lista', help='skins.txt local (senão é descarregado do GitHub)')
ap.add_argument('--separar', action='store_true', help='usar se os gatos a dormir saírem colados')
args = ap.parse_args()
assert args.id.replace('_','').isalnum() and args.id.lower() != 'original', 'identificador inválido'
OUT = tempfile.mkdtemp(); OLHOS = [(508,130),(573,130)]
im0 = Image.open(args.png).convert('RGBA')
assert abs(im0.width/im0.height - 1.5) < .02, 'a folha tem de ter a proporção 1536x1024'
if im0.size != (1536,1024): im0 = im0.resize((1536,1024), Image.LANCZOS)
sheet = np.array(im0); OPACA = sheet[...,3].min() > 250
if sheet[...,3].min() > 250:          # fundo branco/xadrez desenhado: remover
    c = sheet[...,:3].astype(int)
    claro = (c.min(2) > 170) & (c.max(2)-c.min(2) < 14)
    l,k_ = nd.label(claro)
    fora = set(l[0])|set(l[-1])|set(l[:,0])|set(l[:,-1])
    tam = np.bincount(l.ravel()); media = nd.mean(c.min(2), l, np.arange(k_+1)); pass; fora.discard(0)
    fundo = np.isin(l, list(fora))
    m_ = c.min(2); ix = np.arange(k_+1)
    escuros = nd.mean((m_ > 205) & (m_ < 235), l, ix); brancos = nd.mean(m_ > 244, l, ix)
    ids = np.where((tam > 30) & (escuros > .2) & (brancos > .2))[0] ; fundo |= np.isin(l, ids[ids > 0])
    lum, sat = c.mean(2), c.max(2)-c.min(2)
    sheet[fundo] = 0
    zona = fundo.copy()
    for _ in range(4):                 # franja: entra até chegar ao contorno preto
        anel = nd.binary_dilation(zona, np.ones((3,3))) & ~zona
        cinza = anel & (sat < 30) & (lum > 45)
        sheet[...,3][cinza] = np.clip((215-lum[cinza])*255/190, 0, 255)
        sheet[...,:3][cinza] = (8,4,6)
        claro_cor = anel & (sat >= 30) & (c.min(2) > 150)
        sheet[...,3][claro_cor] = 0
        zona |= cinza | claro_cor
if args.patas: PELO = tuple(int(v) for v in args.patas.split(',')) + (255,)
else:                                  # cor das patas: a da pata do gato grande
    q = sheet[372:398, 178:208].reshape(-1,4); q = q[(q[:,3] > 200) & (q[:,:3].max(1) > 30)]
    PELO = tuple(int(v) for v in np.median(q[:,:3], 0)) + (255,) if len(q) else (60,55,60,255)
if OPACA or args.separar:
    for x in (187, 359, 556): sheet[640:795, x-1:x+2] = 0
lab, n = nd.label(nd.binary_dilation(sheet[..., 3] > 40, iterations=1))
boxes = nd.find_objects(lab)
NOMES = dict(sentado=(226,220), neutro=(537,120), feliz=(723,120), esforco=(909,120),
 surpresa=(1094,120), sono=(1250,130), zangado=(1442,115), amor=(555,320), curioso=(730,315),
 cansado=(888,325), choro=(1055,315), tonto=(1235,320), brilho=(1430,320),
 andar_1=(86,520), andar_2=(234,520), andar_3=(380,520), andar_4=(550,520), correr_1=(703,520),
 correr_2=(888,520), correr_3=(1058,520), correr_4=(1220,520), correr_5=(1394,520),
 dormir_1=(100,720), dormir_2=(275,720), dormir_3=(455,720), dormir_4=(656,720),
 saltar_1=(812,720), saltar_2=(935,700), saltar_3=(1073,725), rolar_1=(1252,725),
 rolar_2=(1427,730), lamber=(87,905), acenar=(268,915), coracao=(460,920),
 espreitar=(625,920), caixa=(818,920), portatil=(1025,935))
big = [i for i,s in enumerate(boxes) if (lab[s]==i+1).sum() > 2500]
centro = lambda s: ((s[1].start+s[1].stop)/2, (s[0].start+s[0].stop)/2)
dono = {}
for nome,(x,y) in NOMES.items():
    i = min(big, key=lambda i: (centro(boxes[i])[0]-x)**2 + (centro(boxes[i])[1]-y)**2)
    dono[nome] = [i+1]
# junta pequenos elementos (Zz, corações, ?) ao desenho mais próximo
dist, idx = nd.distance_transform_edt(~np.isin(lab, [v[0] for v in dono.values()]), return_indices=True)
for i,s in enumerate(boxes):
    if i in big: continue
    m = lab[s]==i+1
    k = np.argmin(np.where(m, dist[s], 1e9)); yy,xx = np.unravel_index(k, m.shape)
    y,x = s[0].start+yy, s[1].start+xx
    if dist[y,x] < 28:
        alvo = lab[idx[0,y,x], idx[1,y,x]]
        for v in dono.values():
            if v[0]==alvo: v.append(i+1)
h_ = lab[228:295, 446:505]                       # corações grandes da pose de amor
dono['amor'] += [int(i) for i in set(h_[h_>0]) if int(i) not in dono['amor']]
# correções: o "?" é do 'curioso'; o Zz do dormir_1 é desenhado pela app
q = lab[228:290, 610:660]; q = set(q[q>0]) - {dono['amor'][0], dono['curioso'][0]}
dono['amor'] = [i for i in dono['amor'] if i not in q]; dono['curioso'] += list(q)
for i_ in (1,2,3,4): dono[f'dormir_{i_}'] = dono[f'dormir_{i_}'][:1]
poses, origem = {}, {}
Path(f'{OUT}/poses').mkdir(parents=True, exist_ok=True)
for nome, ids in dono.items():
    m = np.isin(lab, ids); a = sheet.copy(); a[~m] = 0
    if nome=='amor':                   # tira o "?" azul do vizinho
        azul = (a[...,2].astype(int)-a[...,0] > 60) & (a[...,3] > 0)
        azul = nd.binary_dilation(azul, iterations=4); azul[:, :590] = False; a[azul] = 0
    im = Image.fromarray(a); origem[nome] = im.getbbox(); im = im.crop(origem[nome]); im.save(f'{OUT}/poses/{nome}.png'); poses[nome] = im

def fechar_olhos(im):
    a = np.array(im); h,w = a.shape[:2]
    escuro = (a[...,:3].max(2) < 45) & (a[...,3] > 200)
    nucleo = nd.binary_opening(escuro, np.ones((11,9)))
    l,k = nd.label(nucleo); olhos = []
    for s in nd.find_objects(l):
        cy,cx = (s[0].start+s[0].stop)/2, (s[1].start+s[1].stop)/2
        hh,ww = s[0].stop-s[0].start, s[1].stop-s[1].start
        if .4*h<cy<.8*h and .2*w<cx<.8*w and 12<hh<36 and 8<ww<26: olhos.append((cx,cy,ww,hh))
    if OLHOS: olhos = [(x-origem['neutro'][0], y-origem['neutro'][1], 16, 27) for x,y in OLHOS]
    assert len(olhos)==2, olhos
    mask = np.zeros((h,w), np.uint8)
    for cx,cy,ww,hh in olhos:
        if OLHOS:                      # contorno real do olho junto à posição prevista
            x,y = int(cx),int(cy); j = (slice(y-20,y+21), slice(x-14,x+15))
            pl, pn = nd.label(nd.binary_opening(a[j][...,:3].max(2) < 18, np.ones((5,5))))
            if pn:
                m_ = pl == 1+np.argmax(np.bincount(pl.ravel())[1:])
                mask[j][nd.binary_dilation(m_, iterations=4)] = 255; continue
        cv2.ellipse(mask, (int(cx),int(cy)), (ww//2+3, hh//2+3), 0,0,360,255,-1)
    # cada ponto do olho recebe a cor do pelo mais próximo (sem esborratar)
    iy, ix = nd.distance_transform_edt(mask > 0, return_distances=False, return_indices=True)
    rgb = a[...,:3][iy, ix]
    suave = nd.median_filter(rgb, size=(5,5,1)); rgb = np.where(mask[...,None] > 0, suave, rgb)
    big_ = Image.fromarray(np.dstack([rgb,a[...,3]])).resize((w*4,h*4), Image.LANCZOS)
    d = ImageDraw.Draw(big_)
    for cx,cy,ww,hh in olhos:
        d.arc([(cx-10)*4,(cy-9)*4,(cx+10)*4,(cy+5)*4], 20,160, fill=(22,8,12,255), width=16)
    return big_.resize((w,h), Image.LANCZOS)

W,H,MESA,S = 300,250,178,4
TINTA,CREME,ROSA = (22,8,12,255),(253,241,236,255),(250,170,175,255)
def camada(f):
    im = Image.new('RGBA',(W*S,H*S)); f(ImageDraw.Draw(im)); return im.resize((W,H), Image.LANCZOS)
def cx(v): return [n*S for n in v]
def mesa(tecla=None):
    def f(d):
        d.rounded_rectangle(cx((12,MESA,288,244)), 14*S, fill=(196,188,200,255), outline=TINTA, width=5*S)
        d.rounded_rectangle(cx((55,200,245,234)), 8*S, fill=(72,62,74,255), outline=TINTA, width=4*S)
        for r in range(2):
            for c in range(9):
                x,y = 64+c*19.5, 206+r*12
                d.rounded_rectangle(cx((x,y,x+15,y+9)), 2*S, fill=ROSA if (r,c)==tecla else (235,228,232,255))
    return camada(f)
def pata(x, desce):
    """desce: 0 = levantada, 1 = a tocar na tecla"""
    def f(d):
        y = 158 + desce*30
        d.ellipse(cx((x-23,y,x+23,y+34)), fill=PELO, outline=TINTA, width=5*S)
        for dx in (-8,8): d.line(cx((x+dx,y+22,x+dx,y+31)), fill=TINTA, width=3*S)
    return camada(f)
def frame(cabeca, e=0, d=0, tecla=None):
    im = Image.new('RGBA',(W,H))
    im.alpha_composite(cabeca, ((W-cabeca.width)//2, MESA+4-cabeca.height))
    im.alpha_composite(mesa(tecla))
    im.alpha_composite(pata(95,e)); im.alpha_composite(pata(205,d))
    return im
def guardar(nome, frames):
    p = Path(f'{OUT}/frames'); p.mkdir(parents=True, exist_ok=True)
    for i,f in enumerate(frames): f.save(p/f'{nome}_{i:02}.png')

n_ = poses['neutro']; z = fechar_olhos(n_)
guardar('idle', [frame(n_,.55,.55)])
guardar('blink', [frame(z,.55,.55)])
ciclo = [(0,.3),(.5,0),(1,0),(.6,.2),(.3,0),(0,.5),(0,1),(.2,.6)]
def teclar(cabeca, seq):
    return [frame(cabeca,e,d,(i%2, 2 if e==1 else 6) if 1 in (e,d) else None) for i,(e,d) in enumerate(seq)]
guardar('typing', teclar(n_, ciclo))
guardar('fast', teclar(poses['esforco'], [(1,0),(.4,.4),(0,1),(.4,.4)]))
for nome in ('surpresa','amor','feliz','zangado','sono','cansado','choro','curioso','tonto','brilho','esforco'):
    guardar(nome, [frame(poses[nome],.55,.55)])
dormir = []
for i in range(1,5):
    im = Image.new('RGBA',(W,H)); p = poses[f'dormir_{i}']
    im.alpha_composite(p, ((W-p.width)//2, MESA+8-p.height)); im.alpha_composite(mesa()); dormir.append(im)
guardar('sleep', dormir)

itens = [(f.stem, f.read_bytes()) for f in sorted(Path(OUT,'frames').glob('*.png'))]
itens += [(f'P_{i}', f.read_bytes()) for i,f in enumerate(sorted(Path(OUT,'poses').glob('*.png')))]
pacote = b'QSK1' + struct.pack('<I',len(itens)) + b''.join(bytes([len(n)])+n.encode()+struct.pack('<I',len(x))+x for n,x in itens)
if args.lista: txt = Path(args.lista).read_text(encoding='utf-8-sig')
else: txt = urllib.request.urlopen('https://raw.githubusercontent.com/Qmakesthings/Qat/main/packs/skins.txt').read().decode('utf-8-sig')
linhas = [l for l in txt.splitlines() if l.strip()]
velha = next((l.split('|') for l in linhas if l.split('|')[0] == args.id), None)
en = args.en or (velha[2] if velha else args.id.replace('_',' ')); pt = args.pt or (velha[3] if velha else en)
nova = f'{args.id}|{hashlib.sha256(pacote).hexdigest()}|{en}|{pt}'
if velha: linhas = [nova if l.split('|')[0] == args.id else l for l in linhas]
else: linhas.append(nova)
saida = Path('saida'); saida.mkdir(exist_ok=True)
(saida/f'{args.id}.qskin').write_bytes(pacote)
(saida/'skins.txt').write_bytes(('\n'.join(linhas)+'\n').encode('utf-8'))
prev = Image.new('RGBA', (1500,500), (25,60,90,255))
for c,n in enumerate(['idle_00','blink_00','amor_00','typing_02','choro_00','sleep_00','sleep_01','sleep_02','sleep_03','surpresa_00']):
    prev.alpha_composite(Image.open(Path(OUT,'frames',n+'.png')), ((c%5)*300, (c//5)*250))
prev.save(saida/f'{args.id}_preview.png')
print('Feito! Ficheiros na pasta "saida". Vê o preview antes de publicar.')
