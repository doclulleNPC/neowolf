#!/usr/bin/env python3
"""Generate neowolf map.c + gen/wolfgen.h from Wolf3D WL1 data."""
import sys, struct, os
sys.path.insert(0, os.path.dirname(__file__))
import wolfdata

DATA = sys.argv[1] if len(sys.argv) > 1 else '/home/dulli/Source/neowolf/data'
HERE = os.path.dirname(__file__)
OUT  = os.path.normpath(os.path.join(HERE, '..'))

def ng(r6, g6, b6):
    """6-bit VGA (0-63) -> Neo Geo 12-bit 0x0RGB (4-bit each)."""
    return ((r6 >> 2) << 8) | ((g6 >> 2) << 4) | (b6 >> 2)

def scale(c6, f):
    v = int(c6 * f);  return 63 if v > 63 else (0 if v < 0 else v)

# ---- palette ----
pal = open(os.path.join(HERE, 'wolfpal.bin'), 'rb').read()
def palrgb(i): return pal[i*3], pal[i*3+1], pal[i*3+2]

# ---- VSWAP wall textures (for average colors) ----
vd, vchunks, vspr, vsnd, voff, vlen = wolfdata.load_vswap(DATA + '/VSWAP.WL1')
def tex_avg(texnum):
    if texnum < 0 or texnum >= vspr: texnum = 0
    o, l = voff[texnum], vlen[texnum]
    px = vd[o:o+l]
    rs = gs = bs = 0
    for idx in px:
        r, g, b = palrgb(idx); rs += r; gs += g; bs += b
    n = max(1, len(px))
    return rs // n, gs // n, bs // n

# ---- map ----
levels = wolfdata.load_maps(DATA + '/MAPHEAD.WL1', DATA + '/GAMEMAPS.WL1')
L = levels[0]
W, H = L['w'], L['h']
walls = L['planes'][0]
things = L['planes'][1]

# keep walls (1-89) AND doors (90-101) in the grid; 0 = floor.
KEEP = lambda v: (1 <= v < 90) or (90 <= v <= 101)
grid = [walls[i] if KEEP(walls[i]) else 0 for i in range(W*H)]

# distinct solid values -> palette assignment
vals = sorted(set(v for v in grid if v))
PAL_WALL = 16
wall_pal = [0]*256                     # wall value -> base NG palette (light); dark = +1
pal_init = []                          # list of (palette_index, [16 colors])
p = PAL_WALL
def floor3(v): return v if v >= 6 else 6   # keep walls from going pure black
for v in vals:
    r, g, b = tex_avg(98 if v >= 90 else (v-1)*2)   # doors use the door texture (98)
    # light palette
    light = [0x8000, ng(floor3(r), floor3(g), floor3(b)),
                     ng(floor3(scale(r,.75)), floor3(scale(g,.75)), floor3(scale(b,.75)))] + [0]*13
    # dark (E/W side) — darker but never black
    dark  = [0x8000, ng(floor3(scale(r,.7)), floor3(scale(g,.7)), floor3(scale(b,.7))),
                     ng(floor3(scale(r,.55)), floor3(scale(g,.55)), floor3(scale(b,.55)))] + [0]*13
    pal_init.append((p, light)); pal_init.append((p+1, dark))
    wall_pal[v] = p
    p += 2

# player start (plane1 codes 19 N,20 E,21 S,22 W)
sx = sy = sdir = None
for i in range(W*H):
    if things[i] in (19,20,21,22):
        sx, sy = i % W, i // W; sdir = things[i]
DIR = {19:'N',20:'E',21:'S',22:'W'}.get(sdir,'E')

# floor/ceiling: Wolf uses floor idx 0x19, ceiling per-episode (E1 ~ 0x1d dark grey)
FLOOR = ng(*palrgb(0x19))
CEIL  = ng(*palrgb(0x1d))

# ---- things (plane1): static objects + guards ----
from PIL import Image
PAL_SPR = p                       # sprite palettes follow the wall palettes

GUARD_CODES = set([108,109,110,111,112,113,114,115,
                   144,145,146,147,148,149,150,151,
                   180,181,182,183,184,185,186,187])

SPR_STRIPS = 8                    # NG sprites per thing (8*16=128px wide source)
SPR_TILES  = SPR_STRIPS*SPR_STRIPS  # 64 tiles per thing (128x128)

def quant_img(img):
    """img[y][x] = wolf palette idx or -1(transparent) -> (strip data, NG palette)."""
    rgb = Image.new('RGB', (64, 64))
    rgb.putdata([(255,0,255) if img[y][x] < 0 else tuple(c*4 for c in palrgb(img[y][x]))
                 for y in range(64) for x in range(64)])
    q = rgb.quantize(colors=15)
    qpal = q.getpalette(); qpal = qpal + [0]*(48 - len(qpal)); qd = list(q.getdata())
    idx64 = [0 if img[i//64][i%64] < 0 else qd[i]+1 for i in range(64*64)]
    ngpal = [0x8000] + [((qpal[k*3]>>4)<<8)|((qpal[k*3+1]>>4)<<4)|(qpal[k*3+2]>>4) for k in range(15)]
    # upscale 2x -> 128x128, then arrange as SPR_STRIPS strips of SPR_STRIPS tiles;
    # slot k=(tx=k//8, ty=k%8) -> NG sprite j=tx uses 8 vertical tiles.
    # Bottom 2 rows forced transparent: vertical-shrink repeats the window's
    # bottom line below the graphic, which would otherwise smear as a black block.
    def px(x, y): return 0 if y >= 126 else idx64[(y//2)*64 + (x//2)]
    strip = [[0]*16 for _ in range(SPR_TILES*16)]
    for k in range(SPR_TILES):
        tx, ty = k // SPR_STRIPS, k % SPR_STRIPS
        for r in range(16):
            for c in range(16):
                strip[k*16+r][c] = px(tx*16+c, ty*16+r)
    return strip, ngpal

def decode_quant(chunk):
    return quant_img(wolfdata.decode_sprite(vd, voff, vlen, chunk))

# ---- VGAGRAPH: BJ face frames ----
_vget, _vn = wolfdata.load_vgagraph(DATA+'/VGADICT.WL1', DATA+'/VGAHEAD.WL1', DATA+'/VGAGRAPH.WL1')
_vpt = _vget(0)
_vdims = [struct.unpack('<hh', _vpt[i*4:i*4+4]) for i in range(len(_vpt)//4)]
_VSTART = 3
def vga_face_img(chunk):
    """decode a VGAGRAPH pic (de-planed) centered into a 64x64 idx/-1 image."""
    w, h = _vdims[chunk-_VSTART]; d = _vget(chunk)
    q = w//4
    img = [[-1]*64 for _ in range(64)]
    ox, oy = (64-w)//2, (64-h)//2
    for x in range(w):
        for y in range(h):
            img[oy+y][ox+x] = d[(x%4)*(q*h) + y*q + (x//4)]
    return img

# thing kinds: 0=decoration, 1=pickup, 2=enemy(guard).  pickup value encodes effect.
# PK_* effect codes (kept in sync with neowolf.h): 1=ammo 2=health10 3=health25
#   4=health4 5=key 6=weaponMG 7=weaponCG 8..11=treasure 12=oneup
PICKUP = {29:(4,4), 43:(5,1), 44:(5,2), 47:(2,10), 48:(3,25), 49:(1,8),
          50:(6,0), 51:(7,0), 52:(8,100), 53:(9,500), 54:(10,1000),
          55:(11,5000), 56:(12,0)}

thing_list = []                   # (x, y, chunk, kind, val)
for i in range(W*H):
    code = things[i]; x = i % W; y = i // W
    if 23 <= code <= 70:
        if code in PICKUP:
            k, v = PICKUP[code]; thing_list.append((x, y, code+85, 1, k*1000 + v))
        else:
            thing_list.append((x, y, code+85, 0, 0))   # decoration
    elif code in GUARD_CODES:
        thing_list.append((x, y, 156, 2, code & 3))     # guard; val = spawn facing 0-3

# unique billboard sprites used by static things, then weapon frames, then
# the guard frame block (handled separately at runtime by enemy.c).
WEAPON_CHUNKS = [527, 528, 529, 530, 531]   # pistol: ready + 4 attack frames
# guard frames: 8 standing (156-163), 8 walk-frame-1 (164-171), die (197), dead (201)
GUARD_FRAMES  = list(range(156,164)) + list(range(164,172)) + [197, 201]
uniq = []; chunk2idx = {}
for t in thing_list:
    if t[3] == 2: continue              # enemies don't use the static sprite pool
    ch = t[2]
    if ch not in chunk2idx:
        chunk2idx[ch] = len(uniq); uniq.append(ch)

SPR_TILE0 = 256 + 1               # wall.gif occupies tile 256
spr_tilebase = []; spr_pal = []; all_strips = []
def add_sprite(ch, palidx):
    strip, ngpal = decode_quant(ch)
    all_strips.append(strip)
    pal_init.append((palidx, ngpal))
    return SPR_TILE0 + (len(all_strips)-1)*SPR_TILES

for si, ch in enumerate(uniq):
    spr_tilebase.append(add_sprite(ch, PAL_SPR + si))
    spr_pal.append(PAL_SPR + si)

weapon_tilebase = []; weapon_pal = []
for wi, ch in enumerate(WEAPON_CHUNKS):
    pidx = PAL_SPR + len(uniq) + wi
    weapon_tilebase.append(add_sprite(ch, pidx))
    weapon_pal.append(pidx)

guard_tilebase = []; guard_pal = []
for gi, ch in enumerate(GUARD_FRAMES):
    pidx = PAL_SPR + len(uniq) + len(WEAPON_CHUNKS) + gi
    guard_tilebase.append(add_sprite(ch, pidx))
    guard_pal.append(pidx)

# BJ face: 7 health levels x 3 looks (FACE1A..FACE7C = chunks 121..141)
FACE_CHUNKS = list(range(121, 142))
face_tilebase = []; face_pal = []
_pbase = PAL_SPR + len(uniq) + len(WEAPON_CHUNKS) + len(GUARD_FRAMES)
for fi, ch in enumerate(FACE_CHUNKS):
    pidx = _pbase + fi
    strip, ngpal = quant_img(vga_face_img(ch))
    all_strips.append(strip); pal_init.append((pidx, ngpal))
    face_tilebase.append(SPR_TILE0 + (len(all_strips)-1)*SPR_TILES)
    face_pal.append(pidx)

# ---- real wall textures: per-column vertical strips ----
# Each used texture -> 32 column strips, each 16 tiles (256px) tall = the
# texture column upscaled, so vshrink can scale it to any wall height.
TEX_NSTRIP = 48               # one strip per texture column (full horizontal res)
TEX_TALL   = 16               # tiles tall (256px), matches WALL_WIN in neowolf.h
def _nib(v8): return v8 >> 4
def _nibd(v8): return (v8 >> 4) * 3 // 5
def tex_strips_for(texnum):
    o, l = voff[texnum], vlen[texnum]
    d = vd[o:o+l] if l >= 4096 else bytes(4096)
    rgb = Image.new('RGB', (64, 64))
    rgb.putdata([tuple(c*4 for c in palrgb(d[x*64+y])) for y in range(64) for x in range(64)])  # column-major
    q = rgb.quantize(colors=15)
    qp = q.getpalette(); qp = qp + [0]*(48-len(qp)); qd = list(q.getdata())   # qd[y*64+x]
    light = [0x8000] + [(_nib(qp[k*3])<<8)|(_nib(qp[k*3+1])<<4)|_nib(qp[k*3+2]) for k in range(15)]
    dark  = [0x8000] + [(_nibd(qp[k*3])<<8)|(_nibd(qp[k*3+1])<<4)|_nibd(qp[k*3+2]) for k in range(15)]
    strips = []
    for s in range(TEX_NSTRIP):
        col = s * 64 // TEX_NSTRIP          # texture column for this strip
        colidx = [qd[y*64+col]+1 for y in range(64)]
        strip = [[0]*16 for _ in range(TEX_TALL*16)]
        for r in range(TEX_TALL*16):
            ty = r >> 2
            v = 0 if ty >= 63 else colidx[ty]   # bottom tex-row transparent (no smear)
            for c in range(16): strip[r][c] = v
        strips.append(strip)
    return strips, light, dark

USED_TEX = sorted(set(98 if v >= 90 else (v-1)*2 for v in vals))
texidx = {t: i for i, t in enumerate(USED_TEX)}
wall_tex = [0]*256
for v in vals:
    wall_tex[v] = texidx[98 if v >= 90 else (v-1)*2]
TEX_TILE0 = SPR_TILE0 + len(all_strips)*SPR_TILES     # textures follow all sprite tiles
tex_strips = []; tex_tilebase = []; tex_pal_light = []; tex_pal_dark = []
_texpal = _pbase + len(FACE_CHUNKS)
for ti, t in enumerate(USED_TEX):
    strips, light, dark = tex_strips_for(t)
    tex_tilebase.append(TEX_TILE0 + ti*TEX_NSTRIP*TEX_TALL)
    tex_strips.extend(strips)
    lp = _texpal + ti*2; dp = lp + 1
    pal_init.append((lp, light)); pal_init.append((dp, dark))
    tex_pal_light.append(lp); tex_pal_dark.append(dp)
print("wall textures:", len(USED_TEX), "-> tex tiles", len(tex_strips)*TEX_TALL, "from", TEX_TILE0)

# GIF height is limited to 65535px, so split the sprite sheet into chunks
# (concatenated in C-ROM order -> tile indices stay continuous).
SPR_PER_GIF = 50                       # 50 * 1024px = 51200 < 65535
ngif = (len(all_strips) + SPR_PER_GIF - 1) // SPR_PER_GIF
for gi in range(ngif):
    sub = all_strips[gi*SPR_PER_GIF:(gi+1)*SPR_PER_GIF]
    g = Image.new('P', (16, SPR_TILES*16*len(sub)))
    g.putpalette([v % 256 for v in range(768)])
    flat = []
    for strip in sub:
        for row in strip: flat += row
    g.putdata(flat)
    g.save(os.path.join(OUT, 'assets', 'things.gif' if gi == 0 else 'things%d.gif' % (gi+1)))
print("sprite sheets:", ngif, "(", len(all_strips), "sprites )")

# texture strips (each 256px tall) -> split sheets (255*256 < 65535)
TEX_PER_GIF = 250
ntexgif = (len(tex_strips) + TEX_PER_GIF - 1) // TEX_PER_GIF
for gi in range(ntexgif):
    sub = tex_strips[gi*TEX_PER_GIF:(gi+1)*TEX_PER_GIF]
    g = Image.new('P', (16, TEX_TALL*16*len(sub)))
    g.putpalette([v % 256 for v in range(768)])
    flat = []
    for strip in sub:
        for row in strip: flat += row
    g.putdata(flat)
    g.save(os.path.join(OUT, 'assets', 'tex.gif' if gi == 0 else 'tex%d.gif' % (gi+1)))
print("texture sheets:", ntexgif)

# ---- emit map.c ----
with open(os.path.join(OUT,'map.c'),'w') as f:
    f.write('/* GENERATED by convert/gen.py from Wolf3D WL1 — Level 0 "%s" */\n'%L['name'])
    f.write('#include "neowolf.h"\n\n')
    f.write('const int g_mapW = %d;\nconst int g_mapH = %d;\n\n'%(W,H))
    f.write('const u8 g_map[%d] = {\n'%(W*H))
    for y in range(H):
        f.write('  '+','.join('%d'%grid[y*W+x] for x in range(W))+',\n')
    f.write('};\n')

# ---- emit gen/wolfgen.h ----
os.makedirs(os.path.join(OUT,'gen'), exist_ok=True)
with open(os.path.join(OUT,'gen','wolfgen.h'),'w') as f:
    f.write('/* GENERATED by convert/gen.py */\n#ifndef WOLFGEN_H\n#define WOLFGEN_H\n')
    f.write('#define WG_START_X %d\n#define WG_START_Y %d\n#define WG_START_DIR \'%s\'\n'%(sx,sy,DIR))
    f.write('#define WG_FLOOR 0x%04x\n#define WG_CEIL 0x%04x\n'%(FLOOR,CEIL))
    f.write('#define WG_NPAL %d\n'%len(pal_init))
    f.write('static const u8  wg_wall_pal[256] = {%s};\n'%(','.join(str(x) for x in wall_pal)))
    f.write('/* {palette_index, 16 colors} pairs */\n')
    f.write('static const u16 wg_pal_idx[%d] = {%s};\n'%(len(pal_init), ','.join(str(pi) for pi,_ in pal_init)))
    f.write('static const u16 wg_pal_dat[%d][16] = {\n'%len(pal_init))
    for pi,cols in pal_init:
        f.write('  {'+','.join('0x%04x'%c for c in cols)+'},\n')
    f.write('};\n')
    # sprites (unique billboards) + things (instances placed in the map)
    f.write('#define WG_NSPRITE %d\n'%len(uniq))
    f.write('static const u16 wg_spr_tilebase[%d] = {%s};\n'%(max(1,len(uniq)), ','.join(str(x) for x in spr_tilebase) or '0'))
    f.write('static const u8  wg_spr_pal[%d] = {%s};\n'%(max(1,len(uniq)), ','.join(str(x) for x in spr_pal) or '0'))
    f.write('#define WG_NTHING %d\n'%len(thing_list))
    f.write('static const u8 wg_thing_x[%d] = {%s};\n'%(max(1,len(thing_list)), ','.join(str(t[0]) for t in thing_list) or '0'))
    f.write('static const u8 wg_thing_y[%d] = {%s};\n'%(max(1,len(thing_list)), ','.join(str(t[1]) for t in thing_list) or '0'))
    f.write('static const u8 wg_thing_spr[%d] = {%s};\n'%(max(1,len(thing_list)), ','.join(str(chunk2idx.get(t[2],0)) for t in thing_list) or '0'))
    f.write('static const u8  wg_thing_kind[%d] = {%s};\n'%(max(1,len(thing_list)), ','.join(str(t[3]) for t in thing_list) or '0'))
    f.write('static const u16 wg_thing_val[%d]  = {%s};\n'%(max(1,len(thing_list)), ','.join(str(t[4]) for t in thing_list) or '0'))
    # player weapon frames (pistol: ready + 4 attack)
    f.write('#define WG_NWEAPON %d\n'%len(WEAPON_CHUNKS))
    f.write('static const u16 wg_weapon_tilebase[%d] = {%s};\n'%(len(WEAPON_CHUNKS), ','.join(str(x) for x in weapon_tilebase)))
    f.write('static const u8  wg_weapon_pal[%d] = {%s};\n'%(len(WEAPON_CHUNKS), ','.join(str(x) for x in weapon_pal)))
    # guard frames: [0..7]=stand 8-dir, [8..15]=walk1 8-dir, [16]=die, [17]=dead
    f.write('#define WG_GUARD_STAND 0\n#define WG_GUARD_WALK 8\n#define WG_GUARD_DIE 16\n#define WG_GUARD_DEAD 17\n')
    f.write('#define WG_NGUARDFR %d\n'%len(GUARD_FRAMES))
    f.write('static const u16 wg_guard_tilebase[%d] = {%s};\n'%(len(GUARD_FRAMES), ','.join(str(x) for x in guard_tilebase)))
    f.write('static const u8  wg_guard_pal[%d] = {%s};\n'%(len(GUARD_FRAMES), ','.join(str(x) for x in guard_pal)))
    # BJ face frames: index = health_level(0..6)*3 + look(0..2)
    f.write('#define WG_NFACE %d\n'%len(FACE_CHUNKS))
    f.write('static const u16 wg_face_tilebase[%d] = {%s};\n'%(len(FACE_CHUNKS), ','.join(str(x) for x in face_tilebase)))
    f.write('static const u8  wg_face_pal[%d] = {%s};\n'%(len(FACE_CHUNKS), ','.join(str(x) for x in face_pal)))
    # real wall textures: wall value -> texture index; per-texture strip tilebase + light/dark palette
    f.write('#define WG_TEX_NSTRIP %d\n#define WG_TEX_TALL %d\n'%(TEX_NSTRIP, TEX_TALL))
    f.write('#define WG_NTEX %d\n'%len(USED_TEX))
    f.write('static const u8  wg_wall_tex[256] = {%s};\n'%(','.join(str(x) for x in wall_tex)))
    f.write('static const u16 wg_tex_tilebase[%d] = {%s};\n'%(len(USED_TEX), ','.join(str(x) for x in tex_tilebase)))
    f.write('static const u16 wg_tex_pal_light[%d] = {%s};\n'%(len(USED_TEX), ','.join(str(x) for x in tex_pal_light)))
    f.write('static const u16 wg_tex_pal_dark[%d] = {%s};\n'%(len(USED_TEX), ','.join(str(x) for x in tex_pal_dark)))
    f.write('#endif\n')

print("Level '%s' %dx%d; solids=%d wallvals=%d palettes=%d"%(L['name'],W,H,sum(1 for v in grid if v),len(vals),len(pal_init)))
print("start=(%d,%d) dir=%s  FLOOR=0x%04x CEIL=0x%04x"%(sx,sy,DIR,FLOOR,CEIL))
print("things=%d unique sprites=%d (tiles %d..%d, %d tiles each)"%(len(thing_list),len(uniq),SPR_TILE0,SPR_TILE0+len(uniq)*SPR_TILES-1,SPR_TILES))
print("wrote map.c, gen/wolfgen.h, assets/things.gif")
