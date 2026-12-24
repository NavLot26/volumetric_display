#pragma once

#include "algebra.h"
#include "color.h"
#include <LittleFS.h>

// helper structure for solid voxel cloud objects that can be displayed
struct Solid {
    Vec pos;
    Vec forward, up;
    
    unsigned num_voxels; 
    struct Voxel {
        signed char x, y, z;
        Color color;
    } *voxels;
};

void init_cube(struct Solid *cube, int size, int thickness) {
    cube->pos = Vec(0, 0, 0);
    cube->forward = Vec(0, 1, 0);
    cube->up = Vec(0, 0, 1);

    cube->num_voxels = cube->num_voxels = 12 * size * thickness * thickness
                    - 16 * thickness * thickness * thickness;

    cube->voxels = (Solid::Voxel*)malloc(cube->num_voxels * sizeof(Solid::Voxel));

    int i = 0;

    for (int x = -size/2; x < size/2; x++) {
        for (int y = -size/2; y < size/2; y++) {
            for (int z = -size/2; z < size/2; z++) {
                int x_surf = (x < -size/2 + thickness || x > size/2 - thickness - 1);
                int y_surf = (y < -size/2 + thickness || y > size/2 - thickness - 1);
                int z_surf = (z < -size/2 + thickness || z > size/2 - thickness - 1);

                if (x_surf && y_surf || x_surf && z_surf || y_surf && z_surf) {
                    cube->voxels[i].x = x;
                    cube->voxels[i].y = y;
                    cube->voxels[i].z = z;
                    cube->voxels[i].color = color565((x > 0) * 192 + 63, (y > 0) * 192 + 63, (z > 0) * 192 + 63);
                    ++i;
                }
            }
        }
    }
}

void init_model(struct Solid *model, const char *file_name) {
    model->pos = Vec(0, 0, 0);
    model->forward = Vec(0, 1, 0);
    model->up = Vec(0, 0, 1);

    File f = LittleFS.open(file_name, "r");    
    char magic_header[4];
    f.read((unsigned char*)magic_header, 4); // f.read expects bytes, so we convert

    unsigned int version;
    f.read((unsigned char*)&version, 4);

    unsigned int size_x, size_y, size_z;

    Color palette[256];
    int found_palette = 0;

    while (f.available()) {
        char chunk[4];
        unsigned int size, children;
        
        // read information about the chunk
        f.read((unsigned char*)chunk, 4);
        f.read((unsigned char*)&size, 4);
        f.seek(f.position() + 4); // skip children information

        if (memcmp(chunk, "SIZE", 4) == 0) {

            f.read((uint8_t*)&size_x, 4);
            f.read((uint8_t*)&size_y, 4);
            f.read((uint8_t*)&size_z, 4);

        }

        else if (memcmp(chunk, "RGBA", 4) == 0) {
            found_palette = 1;
            for (int i = 0; i < 256; i++) {
                uint8_t r, g, b;
                f.read(&r, 1);
                f.read(&g, 1);
                f.read(&b, 1);
                f.seek(f.position() + 1); // skip alpha value

                palette[i] = color565(r, g, b);
            }
        }

        else if (memcmp(chunk, "XYZI", 4) == 0) {
            f.read((unsigned char*)&model->num_voxels, 4); // read in number of voxels
            model->voxels = (Solid::Voxel*)malloc(model->num_voxels * sizeof(Solid::Voxel));

            for (unsigned i = 0; i < model->num_voxels; ++i) {
                unsigned char x, y, z, color_i;  

                f.read(&x, 1);
                f.read(&y, 1);
                f.read(&z, 1);
                f.read(&color_i, 1);

                model->voxels[i].x = (signed char)x - (signed char)size_x/2;
                model->voxels[i].y = (signed char)y - (signed char)size_y/2;
                model->voxels[i].z = (signed char)z - (signed char)size_z/2;
                model->voxels[i].color = color_i - 1; // for now we will store the color index in the color, but turn 1 based to 0 based indexing
            }
        }

        else f.seek(f.position() + size); // skip the chunk by moving forward by its size if we dont care about it
    }

    // now that pallete is read out, switch indecies to the colors themselves

    if (found_palette) for (int i = 0; i < model->num_voxels; ++i) model->voxels[i].color = palette[model->voxels[i].color];
    else for (int i = 0; i < model->num_voxels; ++i) model->voxels[i].color = color565(255, 255, 255);
}

void destroy_solid(struct Solid *solid) {
    free(solid->voxels);
}

Mat get_transform_matrix(struct Solid *solid) {
    Vec right = solid->up.cross(solid->forward);

    float vals[] = {
        right.x,   solid->forward.x,   solid->up.x,
        right.y,   solid->forward.y,   solid->up.y,
        right.z,   solid->forward.z,   solid->up.z
    };

    return Mat(vals);
}

void render_solid(struct Solid *solid, Color *world) {
    Mat rot = get_transform_matrix(solid);
    for (int i = 0; i < solid->num_voxels; ++i) {
        Vec voxel_pos = Vec(solid->voxels[i].x, solid->voxels[i].y, solid->voxels[i].z);
        Vec new_pos = rot * voxel_pos + solid->pos;
        *voxel(world, new_pos.x, new_pos.y, new_pos.z) = solid->voxels[i].color;
    }
}

void erase_solid(struct Solid *solid, Color *world) {
    Mat rot = get_transform_matrix(solid);
    for (int i = 0; i < solid->num_voxels; ++i) {
        Vec voxel_pos = Vec(solid->voxels[i].x, solid->voxels[i].y, solid->voxels[i].z);
        Vec new_pos = rot * voxel_pos + solid->pos;
        *voxel(world, new_pos.x, new_pos.y, new_pos.z) = 0;
    }
}
