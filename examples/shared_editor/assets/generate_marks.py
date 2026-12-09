"""Original functional editor icon: one sheet and two independent insertion carets."""
from pathlib import Path
import struct
import zlib

root = Path(__file__).resolve().parent
for release, left, right in [(0, (28, 79, 145, 255), (0, 126, 107, 255)),
                              (2, (160, 67, 0, 255), (95, 56, 160, 255))]:
    size = 256
    pixels = bytearray(size * size * 4)
    def rect(x0, y0, x1, y1, color):
        for y in range(y0, y1):
            for x in range(x0, x1):
                p = (y * size + x) * 4
                pixels[p:p+4] = bytes(color)
    rect(36, 16, 220, 240, left)
    rect(44, 24, 212, 232, (255, 255, 255, 255))
    for y in [64, 96, 128, 160, 192]:
        rect(68, y, 188, y + 6, (185, 192, 201, 255))
    rect(84, 52, 92, 143, left)
    rect(72, 48, 104, 56, left)
    rect(72, 139, 104, 147, left)
    rect(156, 114, 164, 205, right)
    rect(144, 110, 176, 118, right)
    rect(144, 201, 176, 209, right)
    def chunk(kind, data):
        return struct.pack('>I', len(data)) + kind + data + struct.pack('>I', zlib.crc32(kind + data))
    raw = b''.join(b'\0' + pixels[y*size*4:(y+1)*size*4] for y in range(size))
    png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', size, size, 8, 6, 0, 0, 0)) + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b'')
    (root / f'mark-r{release}.png').write_bytes(png)
    ico = struct.pack('<HHH', 0, 1, 1) + struct.pack('<BBBBHHII', 0, 0, 0, 0, 1, 32, len(png), 22) + png
    (root / f'mark-r{release}.ico').write_bytes(ico)
    rgb = lambda c: '#%02x%02x%02x' % c[:3]
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 256 256"><path fill="white" stroke="{rgb(left)}" stroke-width="8" d="M40 20h176v216H40z"/><path stroke="#b9c0c9" stroke-width="6" d="M68 67h120M68 99h120M68 131h120M68 163h120M68 195h120"/><path fill="none" stroke="{rgb(left)}" stroke-width="8" d="M88 52v91M72 52h32M72 143h32"/><path fill="none" stroke="{rgb(right)}" stroke-width="8" d="M160 114v91M144 114h32M144 205h32"/></svg>\n'
    (root / f'mark-r{release}.svg').write_text(svg, encoding='utf-8')
