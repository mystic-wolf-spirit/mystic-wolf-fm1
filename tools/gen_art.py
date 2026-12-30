# SPDX-License-Identifier: MPL-2.0
# Draws Mystic Wolf's animals and trees from outlines and writes app/art.h (4 bits a pixel). A second argument: a PNG to look at them
import sys, os, math
from PIL import Image, ImageDraw
def smooth(p, n=6, sharp=()):
    out=[]; N=len(p)
    for i in range(N):
        a,b,c,d=p[i-1],p[i],p[(i+1)%N],p[(i+2)%N]
        if i in sharp: a=b
        if (i+1)%N in sharp: d=c
        for k in range(n):
            t=k/n; f=lambda j:.5*(2*b[j]+(c[j]-a[j])*t+(2*a[j]-5*b[j]+4*c[j]-d[j])*t*t+(3*b[j]-a[j]-3*c[j]+d[j])*t**3); out.append((f(0),f(1)))
    return out
S=8
def draw(w,h,parts,box):
    im=Image.new('L',(w*S,h*S),0); d=ImageDraw.Draw(im); x0,y0,x1,y1=box; sx=w*S/(x1-x0); sy=h*S/(y1-y0); T=lambda p:[((x-x0)*sx,(y-y0)*sy) for x,y in p]
    for kind,p,*o in parts:
        if kind=='p': d.polygon(T(p),fill=255)
        if kind=='s': d.polygon(T(smooth(p,6,o[0] if o else ())),fill=255)
        if kind=='x': d.polygon(T(p),fill=0)
        if kind=='l':
            q=T(p); W=o[0]*sx
            for i in range(len(q)-1):
                w0=W[i] if isinstance(W,list) else W; d.line([q[i],q[i+1]],fill=255,width=int(w0))
            for x,y in q: d.ellipse([x-W/2,y-W/2,x+W/2,y+W/2],fill=255)
    return im.resize((w,h),Image.LANCZOS)
# a wolf sitting on its haunches, head thrown back, howling to the upper right
wolf=[('s',[(70,3),(73,8),(68,17),(65,22),(66,28),(63,36),(65,46),(64,58),(66,72),(67,88),(72,93),(71,96),(59,96),(57,88),(54,74),(50,78),(50,90),(56,93),(55,96),(34,96),(22,96),(10,95),(2,89),(3,85),(12,88),(20,87),(19,76),(22,62),(29,49),(37,38),(42,28),(39,20),(38,11),(45,15),(51,15),(57,11),(64,6)],(0,1,11,12,16,17,18,25,26,32,33,35))
      ,('x',[(73.5,8.5),(66,15.5),(60,17.5),(61.5,18.6),(67,17.3)])]
# buffalo: hump, low head with a horn and a beard; the legs in four poses of a gallop
def buffalo(k):
    body=[(8,34),(14,26),(26,22),(40,19),(52,10),(62,6),(72,9),(79,17),(86,23),(93,30),(96,38),(93,46),(89,49),(87,58),(83,60),(79,54),(74,53),(68,56),(58,56),(46,51),(32,51),(22,52),(13,50),(8,43)]
    P=[('s',body),('s',[(84,22),(86,15),(91,12),(90,18),(89,25)],(2,)),('l',[(9,33),(3,30+2*k%5),(0,38)],1.6)]
    poses=[((18,48),(6,60),(1,72)),((24,50),(14,62),(10,75)),((68,53),(80,62),(91,70)),((62,54),(71,66),(82,76))],[((18,48),(14,62),(6,74)),((24,50),(26,62),(20,76)),((68,53),(74,66),(80,78)),((62,54),(60,68),(66,80))],[((18,48),(26,60),(34,72)),((24,50),(36,60),(44,70)),((68,53),(62,66),(50,72)),((62,54),(54,64),(44,66))],[((18,48),(22,62),(26,78)),((24,50),(28,63),(36,76)),((68,53),(72,65),(64,76)),((62,54),(66,68),(58,79))]
    for a,b,c in poses[k]:
        P.append(('l',[a,b],8)); P.append(('l',[b,c],4.2))
    return P
def eagle(k):
    if k==0: return [('s',[(50,30),(56,26),(66,14),(80,6),(99,4),(94,9),(97,11),(90,14),(92,17),(84,19),(74,25),(64,33),(58,36),(56,42),(60,52),(50,49),(40,52),(44,42),(42,36),(36,33),(26,25),(16,19),(8,17),(10,14),(3,11),(6,9),(1,4),(20,6),(34,14),(44,26)],(4,5,6,7,8,9,14,15,16,21,22,23,24,25,26)),('p',[(46,30),(50,20),(54,30)])]
    return [('s',[(50,30),(58,30),(70,34),(84,44),(97,58),(90,57),(91,62),(84,58),(84,62),(74,53),(64,44),(57,41),(56,45),(60,54),(50,51),(40,54),(44,45),(43,41),(36,44),(26,53),(16,62),(16,58),(9,62),(10,57),(3,58),(16,44),(30,34),(42,30)],(4,5,6,7,8,14,15,16,20,21,22,23,24)),('p',[(46,31),(50,20),(54,31)])]
def pine():
    P=[('p',[(47,88),(53,88),(53,100),(47,100)])]
    for i in range(7):
        y=2+i*12.5; w=10+i*5.4; P.append(('p',[(50,y-4),(50+w*.55,y+11),(50+w,y+17),(50+w*.4,y+15),(50,y+18),(50-w*.45,y+15),(50-w*.94,y+18),(50-w*.5,y+10)]))
    return P
# the wolf's face from the front, for the Spirit World: one half, mirrored. Three tones: fur, light mask, eyes (a sprite each)
def mir(p): return p+[(100-x,y) for x,y in reversed(p)]
face=[('p',mir([(50,30),(41,27),(33,24),(26,10),(20,1),(15,18),(13,34),(8,46),(2,58),(9,59),(6,68),(15,69),(14,77),(24,78),(31,86),(39,95),(46,99),(50,99)]))]
mask=[('p',mir([(50,64),(46,52),(38,44),(30,41),(24,46),(20,56),(26,64),(33,70),(38,82),(44,92),(50,94)])),('x',mir([(50,74),(44,74),(42,79),(47,84),(50,84)])),('x',mir([(50,50),(47,42),(50,40)])),('p',mir([(50,38),(46,30),(50,18)])),('p',[(20,9),(25,20),(25,28),(19,30),(17,24)]),('p',[(80,9),(75,20),(75,28),(81,30),(83,24)])]
eyes=[('p',[(27,49),(33,46),(39,51),(41,56),(34,55)]),('p',[(73,49),(67,46),(61,51),(59,56),(66,55)])]
A=[('WOLF',draw(76,96,wolf,(0,0,76,97)))]+[('BUF%d'%k,draw(88,72,buffalo(k),(-2,2,98,84))) for k in range(4)]+[('EAG%d'%k,draw(56,36,eagle(k),(0,0,100,64))) for k in range(2)]+[('PINE',draw(40,64,pine(),(6,-4,94,100)))]+[('FACE',draw(100,100,face,(0,0,100,100))),('MASK',draw(100,100,mask,(0,0,100,100))),('EYES',draw(100,100,eyes,(0,0,100,100)))]
here=os.path.dirname(os.path.abspath(__file__)); o=open(here+'/../app/art.h','w')
o.write('/* made by tools/gen_art.py */\ntypedef struct { uint8_t w, h; const uint8_t *d; } spr_t;\n')
for n,im in A:
    w,h=im.size; px=list(im.getdata()); b=bytearray()
    for y in range(h):
        r=[min(15,(v+8)//17) for v in px[y*w:y*w+w]]+[0]*(w&1)
        b+=bytes(r[i]<<4|r[i+1] for i in range(0,len(r),2))
    o.write('static const uint8_t D_%s[]={%s};\n'%(n,','.join(map(str,b))))
o.write('enum {%s,NSPR};\nstatic const spr_t SPR[NSPR]={%s};\n'%(','.join('S_'+n for n,_ in A),','.join('{%d,%d,D_%s}'%(*im.size,n) for n,im in A))); o.close()
if len(sys.argv)>1:
    W=Image.new('L',(820,260),40); x=6; y=6
    for n,im in A:
        if x+im.size[0]*1.0>810: x=6; y+=110
        W.paste(im,(x,y)); x+=im.size[0]+8
    W.resize((1640,520)).save(sys.argv[1])
