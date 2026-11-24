import zlib, struct
p = r"H:\AI Projects\equinox-dpeq\build-ux1-release\Release\fig-gate.png"
data = open(p, 'rb').read()
print("total bytes:", len(data))
pos = 8; idat = b""
while pos + 8 <= len(data):
    ln = struct.unpack(">I", data[pos:pos+4])[0]
    typ = data[pos+8:pos+8+ln]
    print(typ, "len=", ln, "at", pos)
    if typ == b"IHDR":
        print("IHDR:", struct.unpack(">IIBB", data[pos+16:pos+26]))
    if typ == b"IDAT":
        idat += data[pos+12:pos+12+ln]
    pos += 12 + ln
print("idat bytes:", len(idat))
try:
    raw = zlib.decompress(idat)
    print("decompress ok, raw len:", len(raw))
except Exception as e:
    print("decomp fail:", e)
    d = zlib.decompressobj()
    raw = d.decompress(idat)
    print("partial raw:", len(raw), "unused:", len(d.unused_data))
