"""Reference reader of a Logic Pro project (.logicx, or a .zip of one): what the Studio's Import Logic project does in C++."""
import struct,sys,zipfile,plistlib,posixpath
U16=lambda b,o:struct.unpack_from('<H',b,o)[0]; U32=lambda b,o:struct.unpack_from('<I',b,o)[0]; U64=lambda b,o:struct.unpack_from('<Q',b,o)[0]
ORIGIN=0x8700; BAR1=0x9600; PPQ=960
def chunks(p):
    if p[:4]!=bytes.fromhex('2347c0ab'): raise ValueError('not a Logic project')
    o=24
    while o+36<=len(p):
        n=U64(p,o+28)
        if o+36+n>len(p): raise ValueError('cut short at %x'%o)
        yield p[o:o+4][::-1],p[o+4:o+28],p[o+36:o+36+n]; o+=36+n
def name16(d,o):
    n=U16(d,o); return d[o+2:o+2+n*2].decode('utf-16le','replace')
def name8(d,o):
    n=U16(d,o); return d[o+2:o+2+n].decode('utf-8','replace')
def read(p):
    files,regs,envi,seqs={},{},{},{}; cur=None; tempo=[]
    for t,h,d in chunks(p):
        cls,oid,sub=U16(h,2),U32(h,6),U32(h,10)
        if t==b'AuFl': files[oid]=name16(d,8)
        elif t==b'AuRg': regs[oid,sub]=dict(start=U64(d,6),length=U32(d,22),name=name8(d,66),raw=d[:34])
        elif t==b'Envi': envi[oid]=name8(d,158) 
        elif t==b'MSeq': cur=seqs[(cls,oid)]=dict(name=name8(d,16),len=(lambda o:U32(d,o+2)+U16(d,o)/65536)(18+U16(d,16)+(U16(d,16)&1)+58),tracks=[],ev=[],raw=d)
        elif t==b'Trak' and cur is not None and len(d)>=57: cur['tracks'].append((d[0],d[3],U32(d,8)))
        elif t==b'EvSq' and cur is not None: cur['ev'].append(d)
    return files,regs,envi,seqs
def region_events(seq):
    for d in seq['ev']:
        o=0
        while o+16<=len(d):
            k=d[o]
            if k==0xf1: break
            if k in(0x20,0x24) and o+80<=len(d):
                yield dict(kind=k,tick=U32(d,o+4)+U16(d,o+2)/65536,track=U16(d,o+20),ref=U32(d,o+32),sub=U32(d,o+40),file=U32(d,o+44),flags=d[o+12:o+16].hex(),r=d[o:o+80]); o+=80
            else: o+=16
if __name__=='__main__':
    z=zipfile.ZipFile(sys.argv[1]); names=[n for n in z.namelist() if n.endswith('/ProjectData')]
    refs={}
    for n in z.namelist():
        if not n.endswith('.wav') or '/Audio Files/' not in n: continue
        f=z.open(n); f.read(12)
        while True:
            c=f.read(8)
            if len(c)<8: break
            i,s=struct.unpack('<4sI',c)
            d=f.read(s)
            if s&1:
                q=f.peek(1)[:1]
                if q==b'\0': f.read(1)
            if i==b'bext': refs[posixpath.basename(n)]=U64(d,338)
    for n in names:
        p=z.read(n); m=plistlib.loads(z.read(posixpath.dirname(n)+'/MetaData.plist'))
        files,regs,envi,seqs=read(p)
        a=seqs[(0x17,4)]
        print('\n==',n.split('/',2)[2],'| tracks said',m['NumberOfTracks'],'| arrange:',a['name'],[(envi.get(x[2]),x[0],x[1]) for x in a['tracks']]); used=set()
        def show(e,base,lim,ind,tr):
            r=regs[e['file'],e['sub']]; fn=files[e['file']]; used.add(fn); at=(base-ORIGIN)/1920
            L=min(r['length']/48000,(lim-(e['tick']-ORIGIN))/1920) if lim else r['length']/48000
            ref=refs.get(fn); exp=(ref+r['start'])/48000-3600 if ref else None
            print(f"{ind}{tr:14} {fn:24} at {at:9.4f}s from {r['start']/48000:8.3f} for {L:8.3f}  stamp {exp if exp is None else round(exp,4)}  {r['name']} {e['flags']}")
        for e in region_events(a):
            tr=envi.get(a['tracks'][e['track']-1][2],'?')
            if e['kind']==0x24: show(e,e['tick'],0,'  ',tr)
            else:
                q=seqs.get((0x17,e['ref'])); print('  ',tr,'folder/notes',hex(e['ref']),q and (q['name'],round(q['len']/1920,3),q['tracks']),'at',(e['tick']-ORIGIN)/1920)
                if q:
                    for i in region_events(q):
                        if not q['tracks'][i['track']-1][1]&8: show(i,e['tick']+i['tick']-ORIGIN,q['len'],'      ',tr)
        print('  used',sorted(used)==sorted(posixpath.basename(x) for x in m['AudioFiles']))
