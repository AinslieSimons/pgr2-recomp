import struct,zlib
def chunks(path):
    d=open(path,'rb').read()
    cnt=struct.unpack_from('<I',d,12)[0]; out={}
    for i in range(cnt):
        t,v,size,off=struct.unpack_from('<4sIII',d,16+16*i)
        n=size&0x3FFFFFFF; b=d[off+12:off+12+n]
        if size&0x80000000:
            want=struct.unpack_from('<I',b)[0]
            do=zlib.decompressobj()
            try:
                u=do.decompress(b[4:]); err='' if len(u)==want else f'len {len(u)} want {want} unused {len(do.unused_data)} eof {do.eof}'
            except Exception as e: u=b''; err=str(e)
        else: u,err=b,''
        out[t.decode('latin1').strip('\0')]=(v,size>>30,n,u,err)
    return out
