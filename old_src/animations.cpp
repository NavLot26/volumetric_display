#include "world.h"
#include "algebra.cpp"

class Solid {
public: 
    Vec pos; 
    Vec forward, up; 

    struct Voxel {
        int8_t x, y, z; 
        Color color; 
    } *voxels; 
    unsigned num_voxels; 

    Solid(char *file): pos(0, 0, 0), forward(0, 1, 0), up(0, 0, 1) {
        // make this logic that sets up this solid based on .vox file 
    }


    ~Solid() {
        free(voxels); 
    }

    Mat get_transform_matrix() {
        Vec right = up.cross(forward);

        float vals[] = {
            right.x,   forward.x,   up.x,
            right.y,   forward.y,   up.y,
            right.z,   forward.z,   up.z
        };

        return Mat(vals);
    }

    void render(World *world) {
        Mat rot = get_transform_matrix();  
        for (int i = 0; i < num_voxels; ++i) {
            Vec voxel_pos = Vec(voxels[i].x, voxels[i].y, voxels[i].z); 
            Vec new_pos = rot * voxel_pos + pos; 
            *world->get(new_pos.x, new_pos.y, new_pos.z) = voxels[i].color; 
        }
    }

    void erase(World *world) {
        Mat rot = get_transform_matrix();  
        for (int i = 0; i < num_voxels; ++i) {
            Vec voxel_pos = Vec(voxels[i].x, voxels[i].y, voxels[i].z); 
            Vec new_pos = rot * voxel_pos + pos; 
            *world->get(new_pos.x, new_pos.y, new_pos.z) = 0; 
        }
    }

    static Solid cube(unsigned size, unsigned thickness) {
        int num_calc_voxels =
            12 * thickness * thickness * (2 * size + 1)
            - 16 * thickness * thickness * thickness;

        Solid cube = Solid(num_calc_voxels); 

        unsigned i = 0; 

        for (int x = -size; x <= size; ++x) {
            for (int y = -size; y <= size; ++y) {
                for (int z = -size; z <= size; ++z) {
                    bool edge_x = (x < -size + thickness || x > size - thickness);
                    bool edge_y = (y < -size + thickness || y > size - thickness);
                    bool edge_z = (z < -size + thickness || z > size - thickness);

                    if ((edge_x && edge_y) || (edge_x && edge_z) || (edge_y && edge_z)) {
                        cube.voxels[i].x = x; 
                        cube.voxels[i].y = y; 
                        cube.voxels[i].z = z; 
                        cube.voxels[i].color = World::color444(15, 15, 15);
                        ++i;  
                    }
                }
            }
        }

        return cube; 
    }

private: 
    // constructor just meant to be used by factory functions that just initializes vectors and allocates a certain amount of data for the voxels to fill, with expected further generation
    Solid(int size): pos(0, 0, 0), forward(0, 1, 0), up(0, 0, 1) {
        num_voxels = size; 
        voxels = (Voxel*)malloc(num_voxels * sizeof(Voxel)); 
    }
}; 


class Animation {
    uint32_t last_time = 0; 
    float dt = 0; 

public:
    Animation() {

    }


    void update(World *world) {
        uint32_t now = micros();
        dt = (now - last_time) / 1000000.0f;
        last_time = now;

        cube.render(world);
    }

    static Mat rotation_x(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[] = {
            1, 0, 0,
            0, c,-s,
            0, s, c
        };

        return Mat(vals);
    }

    static Mat rotation_y(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[] = {
             c, 0, s,
             0, 1, 0,
            -s, 0, c
        };

        return Mat(vals);
    }

    static Mat rotation_z(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[] = {
            c,-s, 0,
            s, c, 0,
            0, 0, 1
        };

        return Mat(vals);
    }
};