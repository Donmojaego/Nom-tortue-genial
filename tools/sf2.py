import struct, numpy as np
GEN={'keyRange':43,'velRange':44,'sampleID':53,'instrument':41,'sampleModes':54,'overridingRootKey':58,'coarseTune':51,'fineTune':52,'pan':17,'initialAttenuation':48,
     'startAddrsOffset':0,'endAddrsOffset':1,'startloopAddrsOffset':2,'endloopAddrsOffset':3,'startAddrsCoarseOffset':4,'endAddrsCoarseOffset':12,'startloopAddrsCoarseOffset':45,'endloopAddrsCoarseOffset':50,
     'releaseVolEnv':38,'attackVolEnv':34,'decayVolEnv':36,'sustainVolEnv':37,'holdVolEnv':35,'scaleTuning':56,'exclusiveClass':57}
class SF2:
    def __init__(s,path):
        b=open(path,'rb').read(); s.b=b
        def chunks(off,end):
            while off+8<=end:
                cid=b[off:off+4]; sz=struct.unpack('<I',b[off+4:off+8])[0]; yield cid,off+8,sz; off+=8+sz+(sz&1)
        s.c={}
        for cid,o,sz in chunks(12,len(b)):
            if cid==b'LIST':
                for c2,o2,s2 in chunks(o+4,o+sz): s.c[c2]=(o2,s2)
        o,sz=s.c[b'smpl']; s.smpl=np.frombuffer(b[o:o+sz],dtype='<i2')
        s.sm24=None
        if b'sm24' in s.c: o2,s2=s.c[b'sm24']; s.sm24=np.frombuffer(b[o2:o2+s2],dtype=np.uint8)
        def rec(tag,fmt):
            o,sz=s.c[tag]; n=struct.calcsize(fmt); return [struct.unpack(fmt,b[o+i*n:o+(i+1)*n]) for i in range(sz//n)]
        s.phdr=rec(b'phdr','<20sHHHIII'); s.pbag=rec(b'pbag','<HH'); s.pgen=rec(b'pgen','<HH')
        s.inst=rec(b'inst','<20sH'); s.ibag=rec(b'ibag','<HH'); s.igen=rec(b'igen','<HH')
        s.shdr=rec(b'shdr','<20sIIIIIBbHH')
    @staticmethod
    def nm(x): return x.split(b'\0')[0].decode('latin1').strip()
    def zones(s,bags,gens,i0,i1):
        out=[]
        for z in range(i0,i1):
            g0=bags[z][0]; g1=bags[z+1][0]; d={}
            for k in range(g0,g1):
                op,amt=gens[k]; d[op]=amt
            out.append(d)
        return out
    def presets(s):
        return [(s.nm(p[0]),p[1],p[2],i) for i,p in enumerate(s.phdr[:-1])]
    def instrument_regions(s,pi):
        """regions for preset pi: list of dicts with sample info merged"""
        p=s.phdr[pi]; pz=s.zones(s.pbag,s.pgen,p[3],s.phdr[pi+1][3])
        pglob={}
        regs=[]
        for z in pz:
            if 41 not in z: pglob=z; continue
            prng=z.get(43,pglob.get(43,0x7f00)); pvel=z.get(44,pglob.get(44,0x7f00))
            ii=z[41]; ins=s.inst[ii]; iz=s.zones(s.ibag,s.igen,ins[1],s.inst[ii+1][1])
            iglob={}
            ptune=z.get(51,pglob.get(51,0)); pfine=z.get(52,pglob.get(52,0))
            for q in iz:
                if 53 not in q: iglob=q; continue
                g=dict(iglob); g.update(q)
                lo,hi=g.get(43,0x7f00)&0xff, g.get(43,0x7f00)>>8
                plo,phi=prng&0xff,prng>>8
                vlo,vhi=g.get(44,0x7f00)&0xff,g.get(44,0x7f00)>>8
                pvlo,pvhi=pvel&0xff,pvel>>8
                lo,hi=max(lo,plo),min(hi,phi); vlo,vhi=max(vlo,pvlo),min(vhi,pvhi)
                if lo>hi or vlo>vhi: continue
                sh=s.shdr[g[53]]
                name,st,en,ls,le,sr,orig,corr,link,typ=sh
                def sg(v): return v-65536 if v>32767 else v
                st+=sg(g.get(0,0))+32768*sg(g.get(4,0)); en+=sg(g.get(1,0))+32768*sg(g.get(12,0))
                ls+=sg(g.get(2,0))+32768*sg(g.get(45,0)); le+=sg(g.get(3,0))+32768*sg(g.get(50,0))
                root=g.get(58,orig); root= orig if root>127 else root
                tune=sg(g.get(51,0))+sg(ptune)+(sg(g.get(52,0))+sg(pfine)+corr)/100.0
                regs.append(dict(lo=lo,hi=hi,vlo=vlo,vhi=vhi,sample=g[53],sname=s.nm(name),start=st,end=en,ls=ls,le=le,sr=sr,root=root,tune=tune,
                    loop=(g.get(54,0)&3) in (1,3),pan=sg(g.get(17,0)),atten=g.get(48,0)/10.0,typ=typ,link=link,rel=sg(g.get(38,-12000))))
        return regs
    def data(s,st,en):
        x=s.smpl[st:en].astype(np.float32)/32768.0
        return x
