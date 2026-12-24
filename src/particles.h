#pragma once

#include "algebra.h"
#include "color.h"

struct ParticleManager {
    unsigned next_i;
    float life;
    float interval;
    unsigned num; // while for fire this is just life/interval, for explosions this is specificly assigned
    Color color;
    float timer;
    float init_size;

    struct Particle {
        Vec pos, vel;
        float size;
    } *particles; // pointer becasue we will use dynamic allocation for now
};

void init_particles(struct ParticleManager *manager, float life, float interval, Color color, float init_size) {
    manager->life = life;
    manager->interval = interval;
    manager->num = ceilf(manager->life / manager->interval); 
    // num is the life over the interval
    manager->next_i = 0;
    manager->particles = (ParticleManager::Particle*)malloc(sizeof(ParticleManager::Particle) * manager->num);
    for (int i = 0; i < manager->num; ++i) {
        manager->particles[i].pos = Vec(0, 0, 0);
        manager->particles[i].vel = Vec(0, 0, 0);
        manager->particles[i].size = 0;
    }

    manager->timer = 0;

    manager->color = color;
    manager->init_size = init_size;
}

void init_explosion(struct ParticleManager *manager, float life, int num, Color color, float init_size) {
    manager->life = life; 
    manager->num = num; 
    // the next_i, timer, and interval have no meaning in explosion particles, so they have no meaning here
    manager->particles = (ParticleManager::Particle*)malloc(sizeof(ParticleManager::Particle) * manager->num);
    for (int i = 0; i < manager->num; ++i) {
        manager->particles[i].pos = Vec(0, 0, 0);
        manager->particles[i].vel = Vec(0, 0, 0);
        manager->particles[i].size = 0;
    }

    manager->color = color; 
    manager->init_size = init_size; 
    
}

void update_particles(struct ParticleManager *manager, float dt) {
    for (int i = 0; i < manager->num; ++i) {
        if (manager->particles[i].size > 0) {
            manager->particles[i].pos = manager->particles[i].pos + manager->particles[i].vel * dt;
            manager->particles[i].size -= manager->init_size/manager->life * dt;
        }
    }
}

void erase_particles(struct ParticleManager *manager, Color *world) {
    for (int i = 0; i < manager->num; ++i) {
        if (manager->particles[i].size > 0) {
            float half_size = manager->particles[i].size / 2.0f;

            int min_x = ceilf(manager->particles[i].pos.x - half_size);
            int max_x = floorf(manager->particles[i].pos.x + half_size);

            int min_y = ceilf(manager->particles[i].pos.y - half_size);
            int max_y = floorf(manager->particles[i].pos.y + half_size);

            int min_z = ceilf(manager->particles[i].pos.z - half_size);
            int max_z = floorf(manager->particles[i].pos.z + half_size);

            if (min_x < -32 || max_x > 31 ||
                min_y < -32 || max_y > 31 ||
                min_z < -32 || max_z > 31)
                continue;

            for (int x = min_x; x <= max_x; ++x) for (int y = min_y; y <= max_y; ++y) for (int z = min_z; z <= max_z; ++z) *voxel(world, x, y, z) = 0;
        }
    }
}

void render_particles(struct ParticleManager *manager, Color *world) {
    for (int i = 0; i < manager->num; ++i) {
        if (manager->particles[i].size > 0) {
            float half_size = manager->particles[i].size / 2.0f;

            int min_x = ceilf(manager->particles[i].pos.x - half_size);
            int max_x = floorf(manager->particles[i].pos.x + half_size);

            int min_y = ceilf(manager->particles[i].pos.y - half_size);
            int max_y = floorf(manager->particles[i].pos.y + half_size);

            int min_z = ceilf(manager->particles[i].pos.z - half_size);
            int max_z = floorf(manager->particles[i].pos.z + half_size);

            if (min_x < -32 || max_x > 31 ||
                min_y < -32 || max_y > 31 ||
                min_z < -32 || max_z > 31)
                continue;

            for (int x = min_x; x <= max_x; ++x) for (int y = min_y; y <= max_y; ++y) for (int z = min_z; z <= max_z; ++z) *voxel(world, x, y, z) = manager->color;
        }
    }
}

void emit_particles(struct ParticleManager *manager, float dt, Vec spawn, float rad, Vec vel, float spread_angle) {
    manager->timer += dt;
    while (manager->timer >= manager->interval) {
        manager->timer -= manager->interval;

        // RANDOM POSITION ON PLANE
        Vec normal = vel.norm();
        float speed = vel.mag();

        // u and v are basis vectors for the 2d plane 
        // u needs to be perp to normal, but also some other vector that we will choose that is pretty different from the normal
        Vec ref = fabsf(normal.x) < 0.9f? Vec(1, 0, 0): Vec(0, 1, 0);
        Vec u = normal.cross(ref).norm();
        Vec v = normal.cross(u);

        float dist = ((float)random(0, 1000000) / 1000000.0f) * rad;
        float angle   = ((float)random(0, 1000000) / 1000000.0f) * 2.0f * M_PI;
        manager->particles[manager->next_i].pos = spawn + u * (cosf(angle) * dist) + v * (sinf(angle) * dist);

        // RANDOM DIRECTION WITH SPREAD ANGLE
        float offset_dist = ((float)random(0, 1000000) / 1000000.0f) * spread_angle;
        float offset_angle = ((float)random(0, 1000000) / 1000000.0f) * 2.0f * M_PI;

        // take the forward component of normal scaled down and add it to u and v scaled based on the offset
        Vec direction = normal * cosf(offset_dist) + u * (sinf(offset_dist) * cosf(offset_angle)) + v * (sinf(offset_dist) * sinf(offset_angle));

        manager->particles[manager->next_i].vel = direction * speed;

        // SIZE
        manager->particles[manager->next_i].size = manager->init_size;        
        manager->next_i = (manager->next_i + 1)% manager->num;
    }
}

void explode_particles(struct ParticleManager *manager, Vec spawn, float min_speed, float max_speed) {
    for (int i = 0; i < manager->num; ++i) {
        manager->particles[i].pos = spawn; 
        manager->particles[i].size = manager->init_size; 
        manager->particles[i].vel = Vec(((float)random(0, 2000001) / 1000000.0f) - 1.0f, ((float)random(0, 2000001) / 1000000.0f) - 1.0f, ((float)random(0, 2000001) / 1000000.0f) - 1.0f).norm() * (min_speed + ((float)random(0, 1000001) / 1000000.0f) * (max_speed - min_speed)); 
    }
}

void destroy_particles(struct ParticleManager *manager) {
    free(manager->particles);
}
