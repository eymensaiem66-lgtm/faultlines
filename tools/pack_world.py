"""Packs the map (towns, roads, railways, sea lanes) and the control grid into assets/."""
import json,struct,numpy as np,cv2,sys,shutil,os
SRC=sys.argv[1]
m=json.load(open(SRC+'/game/map.json'));T=m['tiles'];U,Y0,NY=T['u'],T['y0'],T['ny']
G=3;W=3600*G;H=int(NY*U*G);pid=np.full((H,W),65535,np.uint16)
geo=json.load(open(SRC+'/prov.geojson'))['features']
for f in geo:
    g=f['geometry'];P=[g['coordinates']] if g['type']=='Polygon' else g['coordinates'];i=f['id']
    for poly in P:
        r=[((np.array(q,float)-[0,Y0])*G*16-8).round().astype(np.int32) for q in poly];x0,y0=np.maximum(r[0].min(0)//16-1,0);x1,y1=r[0].max(0)//16+2
        k=np.zeros((y1-y0,x1-x0),np.uint8);cv2.fillPoly(k,[q-np.array([x0*16,y0*16]) for q in r],1,cv2.LINE_8,4);s=pid[y0:y1,x0:x1];k=k[:s.shape[0],:s.shape[1]];s[k==1]=i
for i,p in enumerate(m['prov']):   # every town owns the ground it stands on
    x,y=int(p[1]*G),int((p[2]-Y0)*G);pid[y,x]=i
sea=(pid==65535).astype(np.uint8);d,lab=cv2.distanceTransformWithLabels(sea,cv2.DIST_L2,5,labelType=cv2.DIST_LABEL_PIXEL)
ys,xs=np.where(sea==0);lut=np.zeros(lab.max()+1,np.uint16);lut[lab[ys,xs]]=pid[ys,xs];n=(sea==1)&(d<2.6);pid[n]=lut[lab[n]]
cv2.imwrite('assets/areas.png',pid,[cv2.IMWRITE_PNG_COMPRESSION,9]);print('grid',W,H,(pid<65535).mean(),os.path.getsize('assets/areas.png')/1e6)
o=open('assets/world.bin','wb');w=lambda f,*a:o.write(struct.pack('<'+f,*a))
import unicodedata as U_
def plain(t):   # letters the game fonts don't have lose their dots, everything else stays
    o=''
    for c in t:
        if ord(c)<0x180: o+=c
        else: o+=''.join(k for k in U_.normalize('NFD',c) if ord(k)<0x180)
    return o.strip()
def s(t): b=plain(t).encode();w('H',len(b));o.write(b)
w('4sI',b'FLW2',G);w('ff2i',U,Y0,T['nx'],NY)
w('I',len(m['nat']))
for n in m['nat']: s(n[0]);s(n[1]);s(n[3]);w('4i3f',n[4],n[5],n[6],n[7],n[8],n[9],n[10])
for i,p in enumerate(m['prov']):   # names in other alphabets become a place near the closest readable town
    if len(plain(p[3]))<2:
        k=min((q for q in m['prov'] if len(plain(q[3]))>1 and ' of ' not in q[3]),key=lambda q:(q[1]-p[1])**2+(q[2]-p[2])**2);print('renamed',repr(p[3]));p[3]='Outskirts of '+k[3]
w('I',len(m['prov']))
for p in m['prov']: w('i8f',p[0],p[1],p[2],*p[4:10]);s(p[3])
w('I',len(m['ed']))
for e in m['ed']:
    w('iiB',e[0],e[1],e[2])
    for k in (3,4): q=e[k] or [];w('H',len(q)//2);w('%dh'%len(q),*[max(-32000,min(32000,v)) for v in q])
w('I',len(m['sea']));[w('ff',*q) for q in m['sea']]
for l in m['sadj']: w('H',len(l));w('%dI'%len(l),*l)
for l in m['link']: w('H',len(l));w('%dI'%len(l),*l)
for k in ('base','hd'): w('I',len(T[k]));[w('hh',*q) for q in T[k]]
o.close();print('world',os.path.getsize('assets/world.bin')/1e6)
