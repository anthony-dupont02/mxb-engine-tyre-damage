import sys
from PIL import Image, ImageDraw, ImageFont
W,H=1920,1080
import os
ICONS=os.path.join(os.path.dirname(os.path.abspath(__file__)),'..','data','mxb_engine_damage_data','icons')+os.sep
SPR={16:ICONS+'v-clutch.tga',17:ICONS+'v-filter.tga',18:ICONS+'v-rim.tga',19:ICONS+'v-seals.tga',8:ICONS+'v-engine.tga',9:ICONS+'v-tyre.tga',10:ICONS+'v-brake.tga',11:ICONS+'v-chain.tga',12:ICONS+'v-temp.tga',13:ICONS+'v-fuel.tga',14:ICONS+'v-coolant.tga',15:ICONS+'v-rider.tga',6:'x',5:ICONS+'smoke.tga',1:ICONS+'hud-gauge.tga',2:ICONS+'pointer.tga',3:ICONS+'xmark.tga',4:ICONS+'wrench.tga'}
import glob
mono=glob.glob('/usr/share/fonts/truetype/google-fonts/ofl/robotomono/RobotoMono*.ttf')
FONT={1:'/usr/share/fonts/truetype/dejavu/DejaVuSans-BoldOblique.ttf',2:mono[0] if mono else '/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf',3:mono[0] if mono else '/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf'}
def col(abgr):
    v=int(abgr,16); a=(v>>24)&255; b=(v>>16)&255; g=(v>>8)&255; r=v&255; return (r,g,b,a)
def render(src,out):
    base=Image.new('RGBA',(W,H),(150,128,95,255))
    d0=ImageDraw.Draw(base)
    for y in range(H): d0.line([(0,y),(W,y)],fill=(110+y//25,150-y//20,190-y//8,255) if y<400 else (170-y//30,140-y//30,100-y//40,255))
    for line in open(src,encoding='utf-8'):
        p=line.rstrip('\n').split(' ',7)
        if p[0]=='N': continue
        if p[0]=='Q':
            x0,y0,x1,y1=[float(v) for v in p[1:5]]; spr=int(p[5]); c=col(p[6])
            box=(int(x0*W),int(y0*H),max(int(x1*W),int(x0*W)+1),max(int(y1*H),int(y0*H)+1))
            if spr:
                ic=Image.open(SPR[spr]).convert('RGBA').resize((box[2]-box[0],box[3]-box[1]))
                tint=Image.new('RGBA',ic.size,c[:3]+(255,)); a=ic.split()[3].point(lambda v:v*c[3]//255)
                tint.putalpha(a); base.alpha_composite(tint,(box[0],box[1]))
            else:
                ov=Image.new('RGBA',(W,H)); ImageDraw.Draw(ov).rectangle([box[0],box[1],box[2]-1,box[3]-1],fill=c); base=Image.alpha_composite(base,ov)
        else:
            x,y,sz=float(p[1]),float(p[2]),float(p[3]); just=int(p[4]); font=int(p[5]); c=col(p[6]); t=p[7] if len(p)>7 else ''
            f=ImageFont.truetype(FONT[font],max(6,int(sz*H*(0.275/0.3375 if font!=1 else 0.9))))  # largeur mesurée dans la police du jeu : 66/135 px
            if font==3:
                try: f.set_variation_by_name('Bold')
                except Exception: pass
            w=f.getlength(t); xx=x*W-(w/2 if just==1 else w if just==2 else 0)
            ov=Image.new('RGBA',(W,H)); ImageDraw.Draw(ov).text((xx,y*H),t,font=f,fill=c); base=Image.alpha_composite(base,ov)
    base.convert('RGB').save(out)
for n in sys.argv[1:]: render(n+'.txt',n+'.png')
