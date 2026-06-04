#!/usr/bin/env python3
"""Extract Wolfenstein 3D digitized sounds from VSWAP.WL1 -> 16-bit WAV.

The digi sounds are 8-bit unsigned PCM at ~7 kHz, stored as PM "pages" at the
end of VSWAP.  The last data chunk is an info table of (startpage, length)
pairs.  Sound i = consecutive sound chunks from (PMSoundStart+startpage),
truncated to `length` bytes.

The Neo Geo YM2610 plays ADPCM-A at a fixed ~18.5 kHz, so we resample the
7 kHz source up to 18500 Hz (linear) and emit signed-16-bit mono WAV that
vromtool/adpcmtool can encode to ADPCM-A.
"""
import struct, sys, os, wave

SRC_RATE = 7000          # Wolf3D digitized sound rate
DST_RATE = 18500         # YM2610 ADPCM-A fixed playback rate


def load_digi(path):
    d = open(path, 'rb').read()
    nchunks, sprstart, sndstart = struct.unpack('<HHH', d[0:6])
    offs = struct.unpack('<%dI' % nchunks, d[6:6 + 4 * nchunks])
    lens = struct.unpack('<%dH' % nchunks, d[6 + 4 * nchunks:6 + 4 * nchunks + 2 * nchunks])
    # last non-empty chunk = info table of (startpage, length) word pairs
    last = max(i for i in range(sndstart, nchunks) if lens[i] > 0)
    info = d[offs[last]:offs[last] + lens[last]]
    words = struct.unpack('<%dH' % (len(info) // 2), info)
    pairs = [(words[i], words[i + 1]) for i in range(0, len(words) - 1, 2)]

    sounds = []
    for (startpage, length) in pairs:
        c = sndstart + startpage
        buf = bytearray()
        while len(buf) < length and c < nchunks:
            buf += d[offs[c]:offs[c] + lens[c]]
            c += 1
        sounds.append(bytes(buf[:length]))
    return sounds


def resample_u8_to_s16(pcm_u8, src=SRC_RATE, dst=DST_RATE):
    n = len(pcm_u8)
    if n == 0:
        return b''
    m = max(1, int(n * dst / src))
    out = bytearray()
    for i in range(m):
        # linear interpolation in source space
        sp = i * src / dst
        i0 = int(sp); i1 = min(i0 + 1, n - 1); frac = sp - i0
        v = pcm_u8[i0] * (1 - frac) + pcm_u8[i1] * frac
        s = int((v - 128.0) * 256.0)          # u8 center 128 -> signed 16
        if s > 32767: s = 32767
        if s < -32768: s = -32768
        out += struct.pack('<h', s)
    return bytes(out)


def write_wav(path, s16, rate=DST_RATE):
    w = wave.open(path, 'wb')
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(rate)
    w.writeframes(s16); w.close()


# provisional digi-index -> filename map (refine by ear in-game)
SFX = {
    'gunshot':    5,    # short  (3605 bytes)
    'machinegun': 4,    # short  (3600)
    'alert':      0,    # "Halt!/Achtung!" (5996)
    'dogbark':    1,    # (3793)
    'death1':     2,    # death scream (long, provisional)
    'death2':     12,   # (2850)
    'door':       3,    # (10022, provisional)
    'pickup':     6,    # (4065)
}

if __name__ == '__main__':
    data = sys.argv[1] if len(sys.argv) > 1 else '/home/dulli/Source/neowolf/data'
    outdir = os.path.join(os.path.dirname(__file__), '..', 'assets', 'sfx')
    os.makedirs(outdir, exist_ok=True)
    sounds = load_digi(os.path.join(data, 'VSWAP.WL1'))
    print('digi sounds:', len(sounds))
    for name, idx in SFX.items():
        s16 = resample_u8_to_s16(sounds[idx])
        p = os.path.join(outdir, name + '.wav')
        write_wav(p, s16)
        print('  %-12s digi#%-2d %6d bytes pcm -> %s (%d frames)' %
              (name, idx, len(sounds[idx]), os.path.basename(p), len(s16) // 2))
