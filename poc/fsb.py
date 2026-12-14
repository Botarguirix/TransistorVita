import struct,sys
from collections import Counter
R={1:8000,2:11000,3:11025,4:16000,5:22050,6:24000,7:32000,8:44100,9:48000}
def fsb(p):
    d=open(p,'rb').read(); q=d.find(b'FSB5')
    ver,ns,hs,nt,ds,mode=struct.unpack('<6I',d[q+4:q+28]); o=q+60; L=[]; nb=q+60+hs
    for i in range(ns):
        v=struct.unpack('<Q',d[o:o+8])[0]; o+=8
        more=v&1; fr=(v>>1)&15; ch=((v>>5)&1)+1; off=((v>>6)&0xfffffff)*16; n=v>>34; crc=None; r=R.get(fr)
        while more:
            h=struct.unpack('<I',d[o:o+4])[0]; o+=4; more=h&1; sz=(h>>1)&0xffffff; t=h>>25
            b=d[o:o+sz]; o+=sz
            if t==1: ch=b[0]
            elif t==2: r=struct.unpack('<I',b)[0]
            elif t==11: crc=struct.unpack('<I',b[:4])[0]
        L.append([i,ch,r,n,off,crc])
    for i in range(ns):
        so=struct.unpack('<I',d[nb+4*i:nb+4*i+4])[0]; e=d.index(b'\0',nb+so); L[i].append(d[nb+so:e].decode('latin1'))
        L[i].append((L[i+1][4] if i+1<ns else ds)-L[i][4])
    return L
if __name__=='__main__':
  for f in ['AudenFMOD_Music.bank','AudenFMOD_Ambience.bank','AudenFMOD_Sounds.bank','VO.fsb']:
    L=fsb('Content/Audio/AudenFMOD/Build/Desktop/'+f)
    dur=sum(x[3]/x[2] for x in L); pcm=sum(x[3]*x[1]*2 for x in L)/1e6
    print('==',f,len(L),'dur %.0f s'%dur,'PCM %.0f MB'%pcm,'crc',len(set(x[5] for x in L)),Counter((x[1],x[2]) for x in L))
    print('  kbps medio %.0f'%(sum(x[7] for x in L)*8/dur/1000))
    for x in (L if 'Music' in f or 'Amb' in f else L[:4]): print('  ',x[6],'%dch %d %.0fs %.0fkbps'%(x[1],x[2],x[3]/x[2],x[7]*8/(x[3]/x[2])/1000))
