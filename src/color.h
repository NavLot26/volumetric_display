#pragma once

typedef unsigned short Color;

Color *voxel(Color *world, signed char x, signed char y, signed char z) {
    return &world[(x + 32) * 64 * 64 + (y + 32) * 64 + (z + 32)];
}

Color color565(unsigned char r, unsigned char g, unsigned char b) {
    return ((r >> 3) << 11) |   // 8-bit red -> 5-bit red
            ((g >> 2) << 5)  |   // 8-bit green -> 6-bit green
            (b >> 3);            // 8-bit blue -> 5-bit blue
}
