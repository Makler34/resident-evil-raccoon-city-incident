from pathlib import Path as P
import struct

def u32(b,k):return struct.unpack_from("<I",b,k)[0]
class Disc:
    def __init__(self,path):
        self.f=path.open("rb")
        pvd=self.part(16,2048)
        assert pvd[1:6]==b"CD001"
        self.root=(u32(pvd,158),u32(pvd,166))
        self.dirs={}
    def part(self,lba,length):
        n=(length+2047)//2048
        self.f.seek(lba*2352)
        b=self.f.read(n*2352)
        assert len(b)==n*2352
        return b"".join(b[x+24:x+2072] for x in range(0,len(b),2352))[:length]
    def folder(self,node):
        if node in self.dirs:return self.dirs[node]
        b=self.part(*node)
        k=0
        files={}
        while k<len(b):
            if not b[k]:
                k=(k//2048+1)*2048
                continue
            name=b[k+33:k+33+b[k+32]].split(b";")[0].decode("ascii").upper()
            files[name]=(u32(b,k+2),u32(b,k+10))
            k+=b[k]
        self.dirs[node]=files
        return files
    def locate(self,name):
        node=self.root
        for part in name.upper().split("/"):
            node=self.folder(node)[part]
        return node
    def read(self,name):return self.part(*self.locate(name))
discs=[Disc(next(P(f"E:/RE2/disc{n}").glob("*Track 1*.bin"))) for n in (1,2)]+[Disc(P("E:/RE3/disc/RE3.bin"))]

d2,d2b,d3=discs
def directory(d,k):return d.folder(d.locate(k) if k else d.root)
def members(b):
 off=2048; data=[]
 for i in range(u32(b,4)):
  n=u32(b,8+8*i);data.append(b[off:off+n]);off+=(n+2047)&~2047
 return data
