"""Build the two-lens Lingua mark as a multiresolution, alpha-channel ICO."""
import math
import struct
import sys
from pathlib import Path

images = []
for n in (16, 20, 24, 32, 48, 64):
    bgra = bytearray()
    for row in reversed(range(n)):
        for col in range(n):
            x, y = (col + .5) / n, (row + .5) / n
            edge = max(abs(x - .5) - .30, 0) ** 2 + max(abs(y - .5) - .30, 0) ** 2
            a = max(0, min(1, (.17 - math.sqrt(edge)) * n))
            rings = [abs(math.hypot((x-cx)/.155, (y-cy)/.264)-1) for cx, cy in ((.40,.46),(.60,.54))]
            rim = max(0, min(1, (.17-min(rings)) * n / 4))
            bgra.extend((int(145+56*x+48*rim), int(115+58*(1-y)+69*rim), int(28+46*x+164*rim), int(255*a)))
    mask = bytes(((n + 31)//32)*4*n)
    images.append((n, struct.pack('<IiiHHIIiiII',40,n,2*n,1,32,0,len(bgra),0,0,0,0)+bgra+mask))
offset = 6+16*len(images)
out = bytearray(struct.pack('<HHH',0,1,len(images)))
for n, data in images:
    out += struct.pack('<BBBBHHII',n,n,0,0,1,32,len(data),offset)
    offset += len(data)
Path(sys.argv[1]).write_bytes(out + b''.join(data for _,data in images))
