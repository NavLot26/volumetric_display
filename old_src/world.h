// manages the voxel world itslef, which must be accessible by both the animations and display manager 
#pragma once
#include <string.h>


#include <stdint.h> 
#include "esp_heap_caps.h"

typedef uint16_t Color; 

class World {
    Color *world; 

    public: 
    World() {
        world = (uint16_t*)heap_caps_malloc(64 * 64 * 64 * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
        memset(world, 0, 64 * 64 * 64 * sizeof(Color));
    }

    ~World() {
        free(world);
    }

    Color *get(int8_t x, int8_t y, int8_t z) {
        return &world[(x + 32) * 64 * 64 + (y + 32) * 64 + (z + 32)];
    }

    static Color color444(uint8_t r, uint8_t g, uint8_t b) {
        return ((r & 0x0F) << 8) | ((g & 0x0F) << 4) |(b & 0x0F);
    }
}; 

