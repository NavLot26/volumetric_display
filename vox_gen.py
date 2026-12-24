import struct


def _write_vox(filename, voxels, size, color):
    """
    Write voxels to a MagicaVoxel .vox file.

    voxels: list of (x, y, z)
    size: (x_size, y_size, z_size)
    color: (R, G, B)
    """

    # PACK
    pack = (
        b"PACK" +
        struct.pack("<II", 4, 0) +
        struct.pack("<I", 1)
    )

    # SIZE
    size_data = struct.pack("<III", *size)
    size_chunk = (
        b"SIZE" +
        struct.pack("<II", len(size_data), 0) +
        size_data
    )

    # XYZI
    xyzi_data = struct.pack("<I", len(voxels))

    for x, y, z in voxels:
        xyzi_data += struct.pack("<BBBB", x, y, z, 1)

    xyzi_chunk = (
        b"XYZI" +
        struct.pack("<II", len(xyzi_data), 0) +
        xyzi_data
    )

    # RGBA palette
    palette = bytearray(256 * 4)
    palette[0:4] = bytes((*color, 255))

    rgba_chunk = (
        b"RGBA" +
        struct.pack("<II", len(palette), 0) +
        palette
    )

    # MAIN
    children = pack + size_chunk + xyzi_chunk + rgba_chunk

    main = (
        b"MAIN" +
        struct.pack("<II", 0, len(children)) +
        children
    )

    with open(filename, "wb") as f:
        f.write(b"VOX ")
        f.write(struct.pack("<I", 150))
        f.write(main)

def generate_sphere(radius, color, filename="sphere.vox", inner_radius=0):
    """
    Generate a voxel sphere with an optional hollow interior.

    radius: outer radius in voxels
    inner_radius: hollow radius in voxels (0 = solid)
    color: (R, G, B)
    """

    size = radius * 2 + 1
    center = radius

    voxels = []

    for z in range(size):
        for y in range(size):
            for x in range(size):

                dx = x - center
                dy = y - center
                dz = z - center

                distance_squared = dx * dx + dy * dy + dz * dz

                if (
                    distance_squared <= radius * radius
                    and
                    distance_squared >= inner_radius * inner_radius
                ):
                    voxels.append((x, y, z))

    _write_vox(
        filename,
        voxels,
        (size, size, size),
        color
    )
def generate_disc(inner_radius, outer_radius, thickness, color,
                  filename="disc.vox"):
    """
    Generate a flat cylindrical disc with a hole through the center.

    inner_radius: radius of the hole
    outer_radius: outside radius
    thickness: thickness along the Z axis
    color: (R, G, B)
    """

    size = outer_radius * 2 + 1
    center = outer_radius

    voxels = []

    for z in range(thickness):
        for y in range(size):
            for x in range(size):

                dx = x - center
                dy = y - center

                distance_squared = dx * dx + dy * dy

                if (
                    distance_squared >= inner_radius * inner_radius
                    and
                    distance_squared <= outer_radius * outer_radius
                ):
                    voxels.append((x, y, z))

    _write_vox(
        filename,
        voxels,
        (size, size, thickness),
        color
    )


# Example usage:

generate_disc(2, 5, 2, (0, 0, 255)); 

# generate_disc(15, 20, 4, (0, 255, 0), "ring.vox")
