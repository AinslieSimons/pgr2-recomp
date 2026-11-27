import struct,sys,collections,numpy as np
sys.path.insert(0,sys.argv[1] if len(sys.argv)>1 else '.')
W="./"  # set to the folder that holds disc/<City>.pak_day (extracted from your own disc, kept under .local)
from pak import chunks
def records(city='Chicago',tod='day'):
    c=chunks(W+'disc/%s.pak_%s'%(city,tod))
    u=c['WMSH'][3]; gp=c['GPUD'][3]; vb=struct.unpack('<%dI'%(len(c['VB'][3])//4),c['VB'][3])
    out=[]
    o=0
    while o+12<=len(u):
        magic,nd,b3,ni,nb,nl,vbi=struct.unpack_from('<HBBHBBI',u,o)
        if magic==0x083D and nd and ni and nl and vbi<len(vb):
            ia=o+12; A=ia+((ni+1)&~1)*2; n=nl*nd+3*nb; B=A+n*8
            if B+4*nd<=len(u):
                ent=[struct.unpack_from('<HHHH',u,A+8*i) for i in range(n)]
                if all(s+k<=ni for _,_,s,k in ent[:nl*nd]):
                    idx=np.frombuffer(u,np.uint16,ni,ia)
                    off=struct.unpack_from('<%dI'%nd,u,B)
                    out.append(dict(at=o,nd=nd,nb=nb,nl=nl,vbi=vbi,idx=idx,ent=ent,off=off,B=B))
        o+=4
    return out,u,gp,vb,c
