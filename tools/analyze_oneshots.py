import os, sys, json, subprocess, numpy as np, re
ROOT='/home/claude/raw/os/ONE SHOTS INSTRUMENTS'
def load(p):
    r=subprocess.run(['ffmpeg','-v','quiet','-i',p,'-f','f32le','-ac','2','-ar','44100','-'],capture_output=True)
    a=np.frombuffer(r.stdout,dtype=np.float32).reshape(-1,2); return a
def yin(x,sr=44100,fmin=27,fmax=2100):
    n=len(x); W=2048 if fmin>40 else 4096
    best=[]
    # analyse several frames after attack
    starts=[int(sr*t) for t in (0.08,0.15,0.25,0.4)]
    for s in starts:
        if s+2*W>n: continue
        f=x[s:s+2*W].astype(np.float64)
        if np.sqrt(np.mean(f**2))<1e-3: continue
        tmax=int(sr/fmin); tmin=int(sr/fmax); tmax=min(tmax,W-1)
        d=np.array([np.sum((f[:W]-f[t:t+W])**2) for t in range(tmax+1)])
        cm=d.copy(); cm[1:]=d[1:]*np.arange(1,tmax+1)/np.maximum(np.cumsum(d[1:]),1e-12); cm[0]=1
        idx=None
        for t in range(tmin,tmax):
            if cm[t]<0.15 and cm[t]<=cm[t+1]: idx=t;break
        if idx is None:
            t=tmin+int(np.argmin(cm[tmin:tmax])); 
            if cm[t]>0.35: continue
            idx=t
        a,b,c=cm[idx-1],cm[idx],cm[idx+1]; den=a-2*b+c; off=0.5*(a-c)/den if den!=0 else 0
        best.append((sr/(idx+off),cm[idx]))
    if not best: return None,1
    fs=np.array([b[0] for b in best]); m=np.median(fs)
    midi=69+12*np.log2(m/440); spread=np.max(np.abs(12*np.log2(fs/m)))
    return float(midi), float(spread+min(b[1] for b in best))
PHRASE=re.compile(r'(riff|line|loop|rhythm|bounce|climb|turnaround|bebop|\b\d{2,3}[ _-]?bpm|^\d{2,3}[_ ]|\[kb\]|chorus|rise|slide|seq|arp|chord|cmajor|amaj|rec_|sonnerie|videoclip|daimaoh)',re.I)
out=[]
for fam in sorted(os.listdir(ROOT)):
    for f in sorted(os.listdir(os.path.join(ROOT,fam))):
        p=os.path.join(ROOT,fam,f)
        try: a=load(p)
        except Exception as e: out.append(dict(fam=fam,file=f,err=str(e)));continue
        if len(a)<100: out.append(dict(fam=fam,file=f,err='vide'));continue
        mono=a.mean(1); peak=float(np.abs(a).max())
        env=np.abs(mono); thr=peak*10**(-60/20)
        nz=np.nonzero(env>thr)[0]; dur=(nz[-1]-nz[0])/44100 if len(nz) else 0
        st=float(np.corrcoef(a[:,0],a[:,1])[0,1]) if np.std(a[:,1])>0 else 1
        fmin=25 if fam in('Basse',) else 50
        midi,conf=yin(mono[nz[0]:] if len(nz) else mono,fmin=fmin)
        out.append(dict(fam=fam,file=f,dur=round(dur,2),peak=round(peak,3),stcorr=round(st,3),midi=None if midi is None else round(midi,2),conf=round(conf,3),phrase=bool(PHRASE.search(f))))
json.dump(out,open('/home/claude/tools/os_analysis.json','w'),indent=0,ensure_ascii=False)
print(len(out))
