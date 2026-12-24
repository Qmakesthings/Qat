from pathlib import Path
from PIL import Image, ImageDraw
A = Path('./assets')
Q = Path('.')
SKINS = [A] + [Q/'skins'/k for k in ('black','darkgrey','grey','Turtle','Ana','Mercy','TortoiseShell_Ana','TortoiseShell_Dark','TortoiseShell_Light','Orange','Raccoon','Pigeon')]
rc = ['1 ICON "qat.ico"']
for s_,d in enumerate(SKINS):
    rc += [f'F{s_}_{f.stem} RCDATA "{f}"' for f in sorted((d/'frames').glob('*.png'))]
    rc += [f'P{s_}_{i} RCDATA "{f}"' for i,f in enumerate(sorted((d/'poses').glob('*.png')))]
Path('qat.rc').write_text('\n'.join(rc)+'\n')
PT = [f.stem.replace('_',' ').capitalize() for f in sorted((A/'poses').glob('*.png'))]
EN = dict(acenar='Waving',amor='Love',andar='Walk',brilho='Sparkle',caixa='Box',cansado='Tired',choro='Crying',
  coracao='Heart',correr='Run',curioso='Curious',dormir='Sleep',esforco='Effort',espreitar='Peeking',feliz='Happy',
  lamber='Licking',neutro='Neutral',portatil='Laptop',rolar='Roll',saltar='Jump',sentado='Sitting',sono='Sleepy',
  surpresa='Surprised',tonto='Dizzy',zangado='Angry')
def ingles(n):
    p = n.lower().split(' '); return ' '.join([EN[p[0]]]+p[1:])
acentos = {'Coracao':'Coração','Esforco':'Esforço','Portatil':'Portátil'}
def lista(v): return ','.join('L"%s"' % x for x in v)
KEYS = ','.join('"%s"' % f.stem for f in sorted((A/'poses').glob('*.png')))
Path('poses.h').write_text(f'static const char* KEYS[]={{{KEYS}}};\nstatic const int NPOSES={len(PT)};\nstatic const wchar_t* NOMES[2][{len(PT)}]={{{{{lista(map(ingles,PT))}}},{{{lista([acentos.get(x,x) for x in PT])}}}}};\n', encoding='utf-8')
logo = Image.open('QatLogo.png').convert('RGBA')
logo = logo.crop(logo.getbbox()); logo.thumbnail((880,880), Image.LANCZOS)
ico = Image.new('RGBA',(1024,1024))
ImageDraw.Draw(ico).rounded_rectangle((8,8,1016,1016), 220, fill=(236,230,255,255))
ico.alpha_composite(logo, ((1024-logo.width)//2, (1024-logo.height)//2))
ico.save('qat.ico', sizes=[(s,s) for s in (16,20,24,32,40,48,64,128,256)]); ico.resize((256,256)).save('logo.png')
