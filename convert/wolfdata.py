#!/usr/bin/env python3
"""Decode Wolfenstein 3D GAMEMAPS/MAPHEAD (Carmack+RLEW) and VSWAP."""
import struct, sys

def carmack_expand(src, expanded_len):
    """Expand Carmack-compressed data to `expanded_len` bytes (returns bytes)."""
    NEAR=0xA7; FAR=0xA8
    out=bytearray(); i=0
    while len(out) < expanded_len:
        count=src[i]; tag=src[i+1]; i+=2
        if tag==NEAR and count!=0:
            off=src[i]; i+=1
            start=len(out)-off*2
            for k in range(count*2):
                out.append(out[start+k])
        elif tag==FAR and count!=0:
            lo=src[i]; hi=src[i+1]; i+=2
            start=(hi<<8|lo)*2
            for k in range(count*2):
                out.append(out[start+k])
        elif tag==NEAR and count==0:
            out.append(src[i]); out.append(tag); i+=1
        elif tag==FAR and count==0:
            out.append(src[i]); out.append(tag); i+=1
        else:
            out.append(count); out.append(tag)
    return bytes(out[:expanded_len])

def rlew_expand(src, expanded_len, tag):
    out=bytearray(); i=0
    while len(out)<expanded_len:
        w=src[i]|(src[i+1]<<8); i+=2
        if w==tag:
            cnt=src[i]|(src[i+1]<<8); i+=2
            val=src[i]|(src[i+1]<<8); i+=2
            for _ in range(cnt):
                out += struct.pack('<H', val)
        else:
            out += struct.pack('<H', w)
    return bytes(out[:expanded_len])

def load_maps(maphead_path, gamemaps_path):
    mh=open(maphead_path,'rb').read()
    rlew_tag=mh[0]|(mh[1]<<8)
    offsets=struct.unpack('<100i', mh[2:2+400])
    gm=open(gamemaps_path,'rb').read()
    levels=[]
    for off in offsets:
        if off<=0: levels.append(None); continue
        plane_off=struct.unpack('<3i', gm[off:off+12])
        plane_len=struct.unpack('<3H', gm[off+12:off+18])
        w,h=struct.unpack('<2H', gm[off+18:off+22])
        name=gm[off+22:off+38].split(b'\0')[0].decode('latin1','ignore')
        planes=[]
        for p in range(3):
            po,pl=plane_off[p],plane_len[p]
            if po==0: planes.append(None); continue
            comp=gm[po:po+pl]
            # first word = expanded length (in bytes) of carmack stage
            carm_len=comp[0]|(comp[1]<<8)
            inter=carmack_expand(comp[2:], carm_len)
            # rlew stage: first word of inter = expanded len in bytes
            rlew_len=inter[0]|(inter[1]<<8)
            final=rlew_expand(inter[2:], rlew_len, rlew_tag)
            planes.append(struct.unpack('<%dH'%(w*h), final[:w*h*2]))
        levels.append({'w':w,'h':h,'name':name,'planes':planes})
    return levels

if __name__=='__main__':
    base=sys.argv[1] if len(sys.argv)>1 else '../../../../data'
    lv=load_maps(base+'/MAPHEAD.WL1', base+'/GAMEMAPS.WL1')
    l0=lv[0]
    print("Level 0: %s  %dx%d" % (l0['name'], l0['w'], l0['h']))
    walls=l0['planes'][0]
    # tile values: <90 are walls (texture = (val-1)*2), >=90 doors etc, 0 empty-ish
    print("wall plane value range:", min(walls), max(walls))
    # ASCII dump
    W,H=l0['w'],l0['h']
    for y in range(H):
        row=''.join('#' if walls[y*W+x]<90 and walls[y*W+x]!=0 else ('.' if walls[y*W+x]==0 else 'o') for x in range(W))
        print(row)
    # plane 1 = things/objects; show player start (19/20/21/22 = N/E/S/W start)
    things=l0['planes'][1]
    starts=[(i%W,i//W,things[i]) for i in range(W*H) if things[i] in (19,20,21,22)]
    print("player start tiles (x,y,code):", starts)

def load_vswap(path):
    d=open(path,'rb').read()
    chunks, spr_start, snd_start = struct.unpack('<3H', d[0:6])
    offs=struct.unpack('<%di'%chunks, d[6:6+4*chunks])
    lens=struct.unpack('<%dH'%chunks, d[6+4*chunks:6+4*chunks+2*chunks])
    return d, chunks, spr_start, snd_start, offs, lens

def vswap_info(path):
    d,chunks,spr_start,snd_start,offs,lens=load_vswap(path)
    print("VSWAP: %d chunks; walls=[0,%d) (%d), sprites=[%d,%d) (%d), sounds=[%d,%d)"
          % (chunks, spr_start, spr_start, spr_start, snd_start, snd_start-spr_start, snd_start, chunks))
    print("first wall chunk len:", lens[0], "(64x64=%d)"%(64*64))
    return spr_start, snd_start

def decode_sprite(vd, voff, vlen, chunk):
    """Decode a VSWAP compressed sprite chunk -> 64x64 list (palette idx or -1)."""
    import struct as _s
    base = voff[chunk]
    data = vd[base:base+vlen[chunk]]
    def w(o): return data[o] | (data[o+1] << 8)
    leftpix  = w(0)
    rightpix = w(2)
    ncols = rightpix - leftpix + 1
    img = [[-1]*64 for _ in range(64)]   # img[y][x]
    for i in range(ncols):
        x = leftpix + i
        cmdofs = w(4 + i*2)              # dataofs[i], byte offset from shape start
        p = cmdofs
        while True:
            endy = w(p)
            if endy == 0: break
            endy >>= 1
            newstart = w(p+2)            # byte offset such that pixel[j] = data[newstart + j]
            starty = w(p+4) >> 1
            p += 6
            for y in range(starty, endy):
                src = newstart + y
                if 0 <= src < len(data) and 0 <= x < 64 and 0 <= y < 64:
                    img[y][x] = data[src]
    return img

def load_vgagraph(dictp, headp, graphp):
    """Return (get_chunk(n)->bytes, nchunks). Wolf VGAGRAPH Huffman."""
    import struct as _s
    dd = open(dictp,'rb').read()
    nodes = [(_s.unpack('<H', dd[i*4:i*4+2])[0], _s.unpack('<H', dd[i*4+2:i*4+4])[0]) for i in range(256)]
    hd = open(headp,'rb').read()
    n = len(hd)//3
    offs = [hd[i*3] | (hd[i*3+1]<<8) | (hd[i*3+2]<<16) for i in range(n)]
    g = open(graphp,'rb').read()
    def huff(src, explen):
        out = bytearray(); head = 254; cur = head
        si = 0; mask = 1; b = src[0] if src else 0
        while len(out) < explen:
            val = nodes[cur][1] if (b & mask) else nodes[cur][0]
            mask <<= 1
            if mask == 0x100:
                si += 1; mask = 1; b = src[si] if si < len(src) else 0
            if val < 256:
                out.append(val); cur = head
            else:
                cur = val - 256
        return bytes(out)
    def get_chunk(c):
        start = offs[c]; end = offs[c+1] if c+1 < n else len(g)
        raw = g[start:end]
        explen = raw[0] | (raw[1]<<8) | (raw[2]<<16) | (raw[3]<<24)
        return huff(raw[4:], explen)
    return get_chunk, n
