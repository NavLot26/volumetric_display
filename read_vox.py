import struct # for binary reading in python 

f = open("data/dino.vox", "rb")

magic = f.read(4)
version = struct.unpack("<I", f.read(4))[0]


while True: 
    chunk = f.read(4); 
    if not chunk: break 

    size = struct.unpack("<I", f.read(4))[0]
    children = struct.unpack("<I", f.read(4))[0]

    if chunk == b"SIZE":
          sx, sy, sz = struct.unpack("<III", f.read(12))

    elif chunk == b"XYZI":
        num = struct.unpack("<I", f.read(4))[0]

        voxels = []

        for i in range(num):
            x, y, z, color = struct.unpack("<BBBB", f.read(4))
            voxels.append((x, y, z, color))

    else:
        f.seek(size, 1)

f.close()

print(voxels[:10])
