"""Writes Art/src/walk_data.cpp: the averaged steps of ten walks of the CMU Graphics Lab Motion Capture Database. See Docs/near.md, "Soft people".
The recordings (BVH files named 104_19.bvh and so on) are not here: mocap.cs.cmu.edu, or as BVH in github.com/una-dinosauria/cmu-mocap. Run: python walks.py FOLDER > ../src/walk_data.cpp"""
import sys, numpy as np
def read(p):
    L=open(p).read().split('\n'); names=[];par=[];off=[];chan=[];st=[];i=0;cur=-1
    while not L[i].startswith('MOTION'):
        w=L[i].split()
        if not w: i+=1; continue
        if w[0] in('ROOT','JOINT'): names.append(w[1]);par.append(cur);cur=len(names)-1;off.append(None);chan.append(0)
        elif w[0]=='End': names.append('end');par.append(cur);cur=len(names)-1;off.append(None);chan.append(0)
        elif w[0]=='OFFSET': off[cur]=list(map(float,w[1:4]))
        elif w[0]=='CHANNELS': chan[cur]=int(w[1])
        elif w[0]=='}': cur=par[cur]
        i+=1
    n=int(L[i+1].split()[1]); dt=float(L[i+2].split()[2]); d=np.array([list(map(float,x.split())) for x in L[i+3:i+3+n] if x.strip()])
    def R(a,ax):
        a=np.radians(a);c,s=np.cos(a),np.sin(a);o=np.ones_like(a);z=0*a
        m={'Z':[[c,-s,z],[s,c,z],[z,z,o]],'Y':[[c,z,s],[z,o,z],[-s,z,c]],'X':[[o,z,z],[z,c,-s],[z,s,c]]}[ax]
        return np.moveaxis(np.array(m),2,0)
    G=[];P=[];k=0
    for j in range(len(names)):
        t=np.tile(off[j],(len(d),1)); r=np.tile(np.eye(3),(len(d),1,1))
        if chan[j]==6: t=t+d[:,k:k+3];k+=3
        if chan[j]: r=R(d[:,k],'Z')@R(d[:,k+1],'Y')@R(d[:,k+2],'X');k+=3
        if par[j]>=0: p=par[j]; P.append(P[p]+np.einsum('nij,nj->ni',G[p],t)); G.append(G[p]@r)
        else: P.append(t);G.append(r)
    # z up, x ahead (rest looks to z), y left
    M=np.array([[0,0,1],[1,0,0],[0,1,0]],float)
    ix={n:i for i,n in enumerate(names) if n!='end'}
    return {n:(M@P[i].T).T for n,i in ix.items()},{n:M@G[i]@M.T for n,i in ix.items()},dt
N=64
def yaw(v): return np.unwrap(np.arctan2(v[:,1],v[:,0]))
def cycles(p):
    P,G,dt=read(p); step=max(1,round(1/120/dt))
    hip=(P['LeftUpLeg']+P['RightUpLeg'])/2
    leg=np.linalg.norm(P['LeftLeg']-P['LeftUpLeg'],axis=1)[0]+np.linalg.norm(P['LeftFoot']-P['LeftLeg'],axis=1)[0]
    w=max(3,int(.5/dt)); ker=np.ones(w)/w
    sm=np.stack([np.convolve(np.pad(hip[:,i],(w//2,w-1-w//2),'edge'),ker,'valid') for i in range(3)],1)
    v=np.gradient(sm,dt,axis=0); sp=np.hypot(v[:,0],v[:,1]); dr=v[:,:2]/np.maximum(sp,1e-6)[:,None]
    def strikes(f):
        x=((P[f]-hip)[:,:2]*dr).sum(1); g=int(.35/dt)
        return [i for i in range(g,len(x)-g) if x[i]==x[i-g:i+g+1].max() and sp[i]>.25*leg]
    ls=strikes('LeftFoot'); rs=strikes('RightFoot'); out=[]; info=[]
    for a,b in zip(ls,ls[1:]):
        T=(b-a)*dt
        if not .75<T<2.0 or not any(a<r<b for r in rs): continue
        D=hip[b]-hip[a]; go=np.hypot(D[0],D[1]); e=dr[a:b+1]
        bent=(e@(D[:2]/go)).min()
        if bent<.5: continue
        x=np.array([D[0]/go,D[1]/go,0]); B=np.stack([x,np.cross([0,0,1],x),[0,0,1]])
        t=np.linspace(a,b,N+1)[:N]; s=np.arange(len(hip))
        at=lambda q: np.stack([np.interp(t,s,q[:,i]) for i in range(3)],1)
        path=hip[a]+np.outer(np.arange(N)/N,[D[0],D[1],0]); rel=lambda q:(at(q)-path)@B.T/leg
        BB=np.tile(B,(N,1,1))
        if bent<.94:
            w2=b-a; k2=np.ones(w2+1)/(w2+1); lo,hi=a-w2//2-2,b+w2//2+2
            if lo<0 or hi>=len(hip): continue
            sm2=np.stack([np.interp(t,np.arange(lo+w2/2,lo+w2/2+(hi-lo)-w2),np.convolve(hip[lo:hi,i],k2,'valid')) for i in range(2)]+[np.zeros(N)],1)
            go=np.hypot(*np.diff(np.vstack([sm2,sm2[-1:]*2-sm2[-2:-1]])[:,:2],axis=0).T).sum(); hd=np.gradient(sm2,axis=0); hd/=np.linalg.norm(hd,axis=1)[:,None]
            BB=np.stack([hd,np.cross([0,0,1],hd),np.tile([0,0,1.],(N,1))],1)
            rel=lambda q:np.einsum('nij,nj->ni',BB,at(q)-sm2)/leg
        nrm=lambda q:q/np.linalg.norm(q,axis=1)[:,None]
        c=[]
        H=rel(hip); hx=nrm(rel(P['LeftUpLeg'])-rel(P['RightUpLeg']));
        def ang(n):
            m=np.stack([BB[j]@G[n][int(round(i))] for j,i in enumerate(t)]) # columns: own axes in the frame of travel
            f=m[:,:,0];u=m[:,:,2];l=m[:,:,1]
            return np.arctan2(f[:,1],f[:,0]),np.arctan2(l[:,2],np.hypot(l[:,0],l[:,1])),np.arctan2(u[:,0],u[:,2])
        c+=list(H.T)+[np.arctan2(-hx[:,0],hx[:,1]),np.arcsin(hx[:,2]),ang('Hips')[2]]
        for f,tn in(('LeftFoot','LeftToeBase'),('RightFoot','RightToeBase')):
            A=rel(P[f]);d=nrm(rel(P[tn])-A); c+=list(A.T)+[np.arctan2(-d[:,2],np.hypot(d[:,0],d[:,1])),np.arctan2(d[:,1],d[:,0])]
        sh=nrm(rel(P['LeftArm'])-rel(P['RightArm'])); up=nrm(rel(P['Neck'])-rel(P['LowerBack']))
        cy=np.arctan2(-sh[:,0],sh[:,1]); cp=np.arctan2(up[:,0],up[:,2]); cr=np.arcsin(sh[:,2])
        c+=[cy,cr,cp]+list(ang('Head'))
        for A,F,Hn,k in(('LeftArm','LeftForeArm','LeftHand',1),('RightArm','RightForeArm','RightHand',-1)):
            u=nrm(rel(P[F])-rel(P[A])); g=nrm(rel(P[Hn])-rel(P[F]))
            cs,sn=np.cos(cy),np.sin(cy); un=np.stack([cs*u[:,0]+sn*u[:,1],-sn*u[:,0]+cs*u[:,1],u[:,2]],1)
            c+=[np.arctan2(un[:,0],-un[:,2]),np.arcsin(np.clip(k*un[:,1],-1,1)),np.arccos(np.clip((u*g).sum(1),-1,1))]
        out.append(np.array(c)); info.append((go/2/leg,T))
    return out,info
NAMES='hx hy hz hyaw hroll hpit lx ly lz lpit lyaw rx ry rz rpit ryaw cyaw croll cpit dyaw droll dpit lfwd lout lbend rfwd rout rbend'.split()
W=['104_19','82_08','91_22','113_25','82_12','16_15','39_01','91_29','82_11','120_20']; H=6; out=[]; steps=[]
n=NAMES.index
for w in W:
    o,i=cycles(f'{sys.argv[1]}/{w}.bvh'); o=np.array(o); med=np.median(o,0); d=np.sqrt(((o-med)**2).mean((1,2))); keep=d<=np.median(d)*1.6+1e-9; m=o[keep].mean(0); i=np.array(i)[keep]
    floor=(m[n('lz')].min()+m[n('rz')].min())/2
    m[n('lz')]-=m[n('lz')].min(); m[n('rz')]-=m[n('rz')].min(); m[n('hz')]-=floor
    c=(m[n('ly')].mean()+m[n('ry')].mean())/2
    for k in('ly','ry','hy'): m[n(k)]-=c
    c=m[n('hx')].mean()
    for k in('lx','rx','hx'): m[n(k)]-=c
    for f,a in(('l',.28),('r',.78)):
        j=int(a*64); m[n(f+'pit')]-=np.mean([m[n(f+'pit')][(j+q)%64] for q in(-3,0,3)]); m[n(f+'yaw')]-=m[n(f+'yaw')].mean()
    for k in('hyaw','hroll','hpit','cyaw','croll','dyaw','droll','dpit'): m[n(k)]-=m[n(k)].mean()
    t=np.arange(64)/64; A=np.stack([np.ones(64),t-.5]+[f(2*np.pi*h*t) for h in range(1,H+1) for f in(np.cos,np.sin)],1)
    co=np.linalg.lstsq(A,m.T,rcond=None)[0]; err=np.abs(A@co-m.T).max(); co=np.delete(co,1,0).T
    out.append(co); steps.append(i[:,0].mean()); print(w,keep.sum(),'step',round(steps[-1],3),'err',round(float(err),3),'hz',round(float(co[2,0]),3),'lean',round(float(co[n('cpit'),0]),3), file=sys.stderr)
print('''// Riverfold: how ten people walked, for soft.cpp. Written by a program: see Docs/near.md, "Soft people", and Art/tools/walks.py. Do not change it by hand.
// The data used in this project was obtained from mocap.cs.cmu.edu. The database was created with funding from NSF EIA-0196217.
// Of each: 28 lines, a mean and then %d times a cosine and a sine, in 1/10000 of a leg or of a radian. From one touch of the left heel to the next.
#include "soft_bones.h"

namespace rv::art::bones {

const double WALK_STEP[WALKERS] = {%s};
const int16_t WALK[WALKERS][WALK_LINES][WALK_TERMS] = {'''%(H,', '.join('%.3f'%s for s in steps)))
for co in out: print('\t{'+', '.join('{'+', '.join(str(int(round(v*1e4))) for v in l)+'}' for l in co)+'},')
print('};\n\n}')
