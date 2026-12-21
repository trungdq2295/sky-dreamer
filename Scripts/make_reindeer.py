"""Draws the reindeer Sarvvis over its real stars, Cassiopeia, Perseus and Auriga: make_reindeer.py <folder>

Needs numpy 2.3.4 and pillow 12.0.0. The result is kept in Art, so this only runs when the drawing should change.
"""
import math,random,sys
import numpy as np
from PIL import Image,ImageDraw,ImageFilter,ImageChops
# right ascension in hours, declination in degrees, brightness
S=dict(caph=(.153,59.15,2.3),schedar=(.675,56.54,2.2),gcas=(.945,60.72,2.2),ruchbah=(1.430,60.24,2.7),segin=(1.907,63.67,3.4),
eta=(2.845,55.90,3.8),gper=(3.080,53.51,2.9),tau=(2.904,52.76,3.9),iota=(3.151,49.61,4.0),mirfak=(3.405,49.86,1.8),dper=(3.715,47.79,3.0),kap=(3.158,44.86,3.8),algol=(3.136,40.96,2.1),rho=(3.086,38.84,3.4),eper=(3.964,40.01,2.9),zper=(3.902,31.88,2.9),
capella=(5.278,46.0,.1),eaur=(5.033,43.82,3.0),haur=(5.109,41.23,3.2),baur=(5.992,44.95,1.9),taur=(5.995,37.21,2.6),iaur=(4.950,33.17,2.7),elnath=(5.438,28.61,1.65))
C=(3.35*15,49.0)
def proj(ra,dec):
    a,d,a0,d0=map(math.radians,(ra*15,dec,*C)); 
    k=2/(1+math.sin(d0)*math.sin(d)+math.cos(d0)*math.cos(d)*math.cos(a-a0))
    return (-math.degrees(k*math.cos(d)*math.sin(a-a0)), math.degrees(k*(math.cos(d0)*math.sin(d)-math.sin(d0)*math.cos(d)*math.cos(a-a0))))
P={n:proj(r,d) for n,(r,d,m) in S.items()}
R=30; X0,X1,Y0,Y1=-40,32,-24,28; W,H=(X1-X0)*R,(Y1-Y0)*R; Q=2
rng=random.Random(4); nr=np.random.default_rng(4)
px=lambda p,k=1:((p[0]-X0)*R*k,(Y1-p[1])*R*k)
def curve(pts,closed=False,n=14):
    pts=[np.array(p,float) for p in pts]; N=len(pts); out=[]
    for i in range(N if closed else N-1):
        g=(lambda j:pts[j%N]) if closed else (lambda j:pts[min(max(j,0),N-1)])
        a,b,c,d=g(i-1),g(i),g(i+1),g(i+2)
        for t in np.arange(n)/n: out.append(.5*((2*b)+(c-a)*t+(2*a-5*b+4*c-d)*t*t+(3*b-a-3*c+d)*t**3))
    return out if closed else out+[pts[-1]]
def layer(): return Image.new('L',(W*Q,H*Q),0)
def poly(im,pts,closed=True): ImageDraw.Draw(im).polygon([px(p,Q) for p in curve(pts,True)],fill=255)
def limb(im,pts):
    d=ImageDraw.Draw(im)
    for x,y,w in curve(pts,n=60):
        c=px((x,y),Q); r=max(w,.05)*R*Q/2; d.ellipse([c[0]-r,c[1]-r,c[0]+r,c[1]+r],fill=255)
grain=Image.new('L',(W,H),0); grain_pen=ImageDraw.Draw(grain)
def antler(im,pts):
    line=curve(pts,n=60); seed=rng.uniform(0,9)
    limb(im,[(x,y,w*(.84+.16*math.sin(k*.9+seed)+.10*math.sin(k*2.3))) for k,(x,y,w) in enumerate(pts)])
    for k in range(11):
        side=rng.uniform(-.46,.46); a=rng.randrange(0,max(1,len(line)//2)); b=rng.randrange(len(line)//2,len(line)); q=[]
        for i in range(a,b,4):
            x,y,w=line[i]; x2,y2,_=line[min(i+3,len(line)-1)]; l=math.hypot(x2-x,y2-y) or 1; o=side*w+.03*math.sin(i*.09+k)
            q.append(px((x-(y2-y)/l*o,y+(x2-x)/l*o)))
        if len(q)>1: grain_pen.line(q,fill=int(rng.uniform(70,230)),width=1)
def arr(im): return np.asarray(im.resize((W,H),Image.LANCZOS),np.float32)/255
def blur(a,s): return np.asarray(Image.fromarray(np.clip(a*255,0,255).astype('uint8')).filter(ImageFilter.GaussianBlur(s*R)),np.float32)/255
def noise(scale):
    out=np.zeros((H,W),np.float32); amp=1
    for o in range(5):
        n=max(2,int(scale*2**o)); g=(nr.random((n*H//W+2,n+2))*255).astype('uint8')
        out+=amp*np.asarray(Image.fromarray(g).resize((W,H),Image.BICUBIC),np.float32)/255; amp*=.55
    return (out-out.min())/(out.max()-out.min())
body=[(10.7,1.5),(10.5,2.9),(8.9,4.6),(7.3,6.7),(5.5,8.3),(3.2,8.0),(.4,5.8),(-3.6,5.3),(-7,4.4),(-13,2.9),(-20,3.3),(-25,3.3),(-28.6,1.6),(-30.2,-1.6),(-29.2,-4.6),(-25.5,-5.6),(-22,-3.9),(-15.5,-5.0),(-9,-6.5),(-3,-6.6),(.9,-5.2),(3.4,-2.6),(4.7,-.4),(5.6,1.4),(7.2,1.5),(9.3,.5)]
near=layer(); poly(near,body)
limb(near,[(-26,-1,7.4),(-25.8,-5.6,4.6),(-27.6,-8.2,2.6),(-29.6,-10.4,1.5),(-29,-14.4,.95),(-28.6,-16.6,1.0),(-27.8,-18.1,1.25),(-27.1,-18.9,.5)])
limb(near,[(-4,-2,7),(-6.2,-6.8,3.2),(-6.7,-11,1.45),(-7.2,-16,.9),(-7,-18,1.0),(-6.3,-19.4,1.25),(-5.6,-20.1,.5)])
limb(near,[(-29,1.4,1.4),(-30.6,1.5,1.3),(-31.7,.6,.4)])
limb(near,[(4.4,7.4,1.3),(2.4,8.8,1.5),(.6,9.4,.3)])
far=layer()
limb(far,[(-23,-2,6),(-21.2,-7,3.6),(-23.6,-10,1.35),(-21,-13,.85),(-20.1,-14.6,1.0),(-19.2,-15.7,1.15),(-18.5,-16.2,.4)])
limb(far,[(-1,-3,6),(.8,-6.6,3),(4.4,-8.8,1.4),(3.2,-12.6,.8),(2.1,-14.2,.95),(1.1,-15.2,1.1),(.5,-15.4,.4)])
an=layer(); af=layer()
antler(an,[(5.3,8.2,1.1),(5.2,10.8,.95),(8.4,13.4,.85),(14.1,14.2,.8),(18.4,13.3,.7),(21.4,13.8,.6),(24.2,16.2,.12)])
for t in ([(5.2,9.6,.8),(8.4,9.6,.7),(10.6,10.4,.8),(12.2,12.0,.1)],[(9.6,9.9,.6),(11.8,9.6,.5),(13.2,10.2,.1)],[(8.0,13.2,.7),(10.8,11.8,.5),(13,12.1,.1)],[(18.4,13.3,.6),(20.2,11.8,.4),(22,11.6,.1)],[(21.2,13.7,.5),(23.6,13.2,.35),(25.6,14,.1)]): antler(an,t)
antler(af,[(4.6,8.2,1),(2.9,11.8,.9),(4.9,15.2,.85),(9.6,16.3,.85),(14,15.9,.75),(17.2,16.4,.7),(23.3,18.6,.5),(26,22,.1)])
for t in ([(3.4,13.4,.7),(1.2,15.4,.5),(.4,18,.1)],[(7.6,16,.7),(7,19.2,.55),(8.2,22.4,.1)],[(12.4,16,.7),(12.4,19.8,.5),(14,23.4,.1)],[(17.2,16.4,.6),(17.8,20,.5),(19.8,23.6,.1)],[(20.6,17.5,.5),(21.8,20.4,.4),(23.8,23.2,.1)]): antler(af,t)
near,far,an,af=map(arr,(near,far,an,af)); far=far*(1-near); an=an*(1-.8*near); af=af*(1-near)*(1-an)
yy,xx=np.mgrid[0:H,0:W]; X=xx/R+X0; Y=Y1-yy/R
def rim(m,w): return np.clip(m-blur(m,w),0,1)*2*m
mist=noise(5); fine=noise(16)
# fur: strokes that follow the body
fur=Image.new('L',(W,H),0); d=ImageDraw.Draw(fur); mask=near
def flow(x,y):
    if x>3: return math.radians(222 if y>3 else 235)
    if x>-3 and y>-4: return math.radians(215+18*math.sin(y))
    if y<-7: return math.radians(265)
    return math.radians(186+ (3-y)*3.2+6*math.sin(x*.5))
buf=np.zeros((H,W),np.float32)
for k in range(30000):
    x=rng.uniform(-33,11.5); y=rng.uniform(-18,9)
    c=px((x,y)); i,j=int(c[1]),int(c[0])
    if not(0<=i<H and 0<=j<W) or mask[i,j]<.5: continue
    a=flow(x,y)+rng.gauss(0,.13); L=rng.uniform(.5,1.5)*(2.3 if (x>-.5 and -5<y<2.5) else 1)
    q=[(x,y)]
    for s in range(5):
        a+=.05; q.append((q[-1][0]+math.cos(a)*L/5,q[-1][1]+math.sin(a)*L/5))
    d.line([px(p) for p in q],fill=int(rng.uniform(25,120)),width=1)
fur=np.asarray(fur,np.float32)/255
light=np.clip(.30+.8*np.exp(-((Y-3.8)/3.8)**2)+.45*np.exp(-(((X-5)/7)**2+((Y-4)/6)**2)),0,1.25)
fade=np.clip((Y+20.5)/11,0,1)**1.3                       # the legs dissolve into the night
broken=np.clip((mist-.22)*2.2,.12,1)*np.clip(.35+.9*fine,0,1)     # no edge is drawn all the way round
val=near*(.05+.42*mist**2)*light+fur*.62*light+rim(near,.28)*.75*broken*(.35+.65*light)+rim(near,1.5)*.30*light
val=val*(.12+.88*fade)
val+=(far*(.03+.12*mist)+rim(far,.3)*.32*broken)*(.15+.85*fade)
tips=np.clip(1.15-np.hypot(X-5,Y-9)/30,.45,1)
lines=np.asarray(grain,np.float32)/255
val+=(an*(.16+.34*fine**1.5+.65*lines)+rim(an,.14)*.30*broken)*tips+(af*(.07+.20*fine**1.5+.38*lines)+rim(af,.14)*.17*broken)*tips
soft=blur(np.clip(near+far,0,1),2.2); wisps=np.clip(noise(9)-.45,0,1)*2
val+=soft*wisps*.16+blur(np.clip(val,0,1),.5)*.40+blur(np.clip(an+af,0,1),.8)*.14
# eye and nostril
for (x,y,r) in ((7.0,5.0,.30),(10.1,2.2,.15)): val*=1-.85*np.exp(-(((X-x)**2+(Y-y)**2)/r**2))
# dust that drifts off the back and the antlers
# star dust, thickest inside the body
for k in range(5200):
    x,y=rng.gauss(-13,13),rng.gauss(0,7); c=px((x,y)); i,j=int(c[1]),int(c[0])
    if 2<i<H-3 and 2<j<W-3 and rng.random()<soft[i,j]**1.5: val[i:i+1+(rng.random()<.2),j:j+1+(rng.random()<.2)]+=rng.random()**4*.9
for k in range(500):
    t=rng.random(); x=rng.uniform(-34,26); y=(4.5 if x<4 else 14)+abs(rng.gauss(0,2.6))+rng.uniform(-1,1); r=rng.uniform(.02,.05); c=px((x,y)); i,j=int(c[1]),int(c[0])
    if 2<i<H-3 and 2<j<W-3: val[i:i+2,j:j+2]+=rng.uniform(.05,.4)
for n,(x,y) in P.items(): val+=np.exp(-np.hypot(X-x,Y-y)/.5)*(.5-.07*S[n][2])
edge=np.minimum(np.minimum(X-X0,X1-X),np.minimum(Y-Y0,Y1-Y)); val*=np.clip(edge/3,0,1)
Image.fromarray((np.clip(val,0,1)*255).astype('uint8')).save(sys.argv[1]+'/T_Reindeer.png')
