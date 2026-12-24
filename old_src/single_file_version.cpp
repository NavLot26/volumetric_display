// I will use c++ convetntion only for simple math things like vectors and Matricies
#include <math.h>
#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32Servo.h>
#define SENSOR 20
#include <LittleFS.h>
#define BUTTON1 0
#define BUTTON2 45
#define NUM_ANIMATIONS 7

class Vec {
public:
    float x, y, z;

    Vec(float x_, float y_, float z_) {
        x = x_;
        y = y_;
        z = z_;
    }

    Vec() {
       x = 0; y = 0; z = 0;
   }
    Vec operator+(Vec v) {
        return Vec(x + v.x, y + v.y, z + v.z);
    }

    Vec operator-(Vec v) {
        return Vec(x - v.x, y - v.y, z - v.z);
    }

    Vec operator*(float s) {
        return Vec(x * s, y * s, z * s);
    }

    float mag() {
        return sqrt(x*x + y*y + z*z);
    }

    Vec norm() {
        float m = mag();
        return Vec(x/m, y/m, z/m);
    }

    Vec cross(Vec v) {
        return Vec(
            y * v.z - z * v.y,
            z * v.x - x * v.z,
            x * v.y - y * v.x
        );
    }

    void print() {
        Serial.print("("); Serial.print(x); Serial.print(", "); Serial.print(y); Serial.println(")");
    }
};

class Mat {
public:
    float vals[9];

    Mat(float vals_[]) {
        for (int i = 0; i < 9; ++i) vals[i] = vals_[i];
    }

    Vec operator*(Vec v)  {
        return Vec(
            vals[0]*v.x + vals[1]*v.y + vals[2]*v.z,
            vals[3]*v.x + vals[4]*v.y + vals[5]*v.z,
            vals[6]*v.x + vals[7]*v.y + vals[8]*v.z
        );
    }

    Mat operator*(Mat m) {
        float result[9];

        for (int row = 0; row < 3; row++) {
            for (int col = 0; col < 3; col++) {
                result[row * 3 + col] =
                    vals[row * 3 + 0] * m.vals[0 * 3 + col] +
                    vals[row * 3 + 1] * m.vals[1 * 3 + col] +
                    vals[row * 3 + 2] * m.vals[2 * 3 + col];
            }
        }

        return Mat(result);
    }

    static Mat rot_x(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[9] = {
            1, 0, 0,
            0, c, -s,
            0, s, c
        };

        return Mat(vals);
    }

    static Mat rot_y(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[9] = {
                c, 0, s,
                0, 1, 0,
            -s, 0, c
        };

        return Mat(vals);
    }

    static Mat rot_z(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[9] = {
            c, -s, 0,
            s,  c, 0,
            0,  0, 1
        };

        return Mat(vals);
    }
};

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

typedef unsigned short Color;

Color *voxel(Color *world, signed char x, signed char y, signed char z) {
    return &world[(x + 32) * 64 * 64 + (y + 32) * 64 + (z + 32)];
}

Color color565(uint8_t r, uint8_t g, uint8_t b) {
    return ((r >> 3) << 11) |   // 8-bit red -> 5-bit red
            ((g >> 2) << 5)  |   // 8-bit green -> 6-bit green
            (b >> 3);            // 8-bit blue -> 5-bit blue
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MatrixPanel_I2S_DMA *get_display() {
    HUB75_I2S_CFG mxconfig(64, 64, 1);
    mxconfig.gpio.e = 21;
    mxconfig.double_buff = true;
    mxconfig.setPixelColorDepthBits(2); // extremely low color depth which I am okay with for high fps
    MatrixPanel_I2S_DMA *display = new MatrixPanel_I2S_DMA(mxconfig); // allocates on the heap and calls constructor
    display->begin(); // dma_display is a pointer :)
    display->setBrightness8(255); //0-255
    display->clearScreen();

    return display;
}

void draw_slice(MatrixPanel_I2S_DMA *display, Color *world, float angle) {
    display->clearScreen();
    float cos_a = cosf(angle);
    float sin_a = sinf(angle);
    for (int dx = 0; dx < 64; ++dx) {
        int x = cos_a * (dx - 32);
        int y = sin_a * (dx - 32);
        for (int dy = 0; dy < 64; ++dy) {
            int z = 32 - dy;
            Color color = *voxel(world, x, y, z);
            if (color != 0) display->drawPixel(dx, dy, color);
        }
    }
    display->flipDMABuffer();
}

void start_motor(Servo *motor) {
    motor->setPeriodHertz(50);
    motor->attach(1, 1000, 2000);

    motor->writeMicroseconds(1000);
    delay(3000); // allow ESC to arm

    for (int pulse = 1000; pulse <= 1280; pulse++) {
        motor->writeMicroseconds(pulse);
        delay(30); // 150 steps × ~66.7 ms = ~10 s
    }
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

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
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

struct AnimationsManager;
typedef void (*Animation)(AnimationsManager *, Color *);

struct AnimationsManager {
    unsigned last_time;
    float dt;
    int button1;
    int button2;
    unsigned current;
    Animation animations[NUM_ANIMATIONS];
};

void init_animations_manager(struct AnimationsManager *manager) {
    manager->last_time = micros();
    manager->dt = 0;
    manager->button1 = 0;
    manager->button2 = 0;
    manager->current = 0;
    
    pinMode(BUTTON1, INPUT_PULLUP);
    pinMode(BUTTON2, INPUT_PULLUP);
}

int handle_animation_background(struct AnimationsManager *manager) {
    vTaskDelay(83 / portTICK_PERIOD_MS); // do this delay first so that thius function can be run as the first thing in each individual animations loop

    uint32_t now = micros();
    manager->dt = (now - manager->last_time) / 1000000.0f;
    manager->last_time = now;

    bool b1 = digitalRead(BUTTON1) == LOW;
    bool b2 = digitalRead(BUTTON2) == LOW;

    if (b1 && !manager->button1) {
        manager->current = (manager->current + 1) % NUM_ANIMATIONS;
        manager->button1 = b1;
        return 1;
    }

    if (b2 && !manager->button2) {
        manager->current = (manager->current - 1 + NUM_ANIMATIONS) % NUM_ANIMATIONS;
        manager->button2 = b2;
        return 1;
    }

    manager->button1 = b1; 
    manager->button2 = b2;

    return 0; //
}









void rocket(struct AnimationsManager *manager, Color *world) {
    ParticleManager fire;
    init_particles(&fire, 0.75, 0.0125, color565(255, 0, 0), 4);
    Solid rocket;
    init_model(&rocket, "/rocket.vox");
    rocket.pos = Vec(0, 0, 20);
    
    Vec last_pos = rocket.pos + Vec(0, 0, -1); 
    while (1) {

        if (handle_animation_background(manager)) break;

        erase_solid(&rocket, world);
        
        {// chat gpt cool rotation animation
            float t = manager->last_time / 1000000.0f;
            float rx = 0.8f * sinf(t * 0.37f);
            float ry = 1.1f * sinf(t * 0.53f);
            float rz = 0.6f * sinf(t * 0.71f);
            rocket.pos = Mat::rot_x(rx * manager->dt) *
                        Mat::rot_y(ry * manager->dt) *
                        Mat::rot_z(rz * manager->dt) *
                        rocket.pos;
        }
        rocket.up = (rocket.pos - last_pos).norm(); // up is based on movement
        last_pos = rocket.pos;
        
        Vec ref = fabsf(rocket.up.y) < 0.9f ? Vec(0, 1, 0) : Vec(1, 0, 0);
        rocket.forward = rocket.up.cross(ref).norm();
        
        render_solid(&rocket, world);

        erase_particles(&fire, world);
        emit_particles(&fire, manager->dt, rocket.pos + (rocket.up * -13), 3,  rocket.up * -16, M_PI/6);
        update_particles(&fire, manager->dt);
        render_particles(&fire, world);
    }


    destroy_particles(&fire);
    destroy_solid(&rocket);
}

void dino(struct AnimationsManager *manager, Color *world) {
    Solid dino;
    init_model(&dino, "/dino.vox");
    while (1) {
        if (handle_animation_background(manager)) break;
        
        erase_solid(&dino, world);
        
        dino.forward = Mat::rot_z(M_PI * manager->dt) * dino.forward;

        render_solid(&dino, world);
    }

    destroy_solid(&dino);
}

void planet(struct AnimationsManager *manager, Color *world) {
    Solid planet; 
    init_model(&planet, "/planet.vox"); 
    Solid ring; 
    init_model(&ring, "/ring.vox"); 

    render_solid(&planet, world); 
    Mat rot = Mat::rot_x(M_PI/4); 
    ring.up = rot * ring.up; 
    ring.forward = rot * ring.forward; 
    render_solid(&ring, world); 

    struct Comet {
        ParticleManager manager; 
        Vec last_pos; 
        Vec pos; 
        float x_rot, y_rot, z_rot; 

    } comets[10]; 

    for (int i = 0; i < 10; ++i) {
        init_particles(&comets[i].manager, 2, 0.1, color565(255, 0, 0), 3); 
        comets[i].pos = Vec((float)random(-1000, 1001) / 1000.0f, (float)random(-1000, 1001) / 1000.0f, (float)random(-1000, 1001) / 1000.0f).norm() * (26 + ((random(1000000) / 1000000.0f) * (30 - 26))); 
        comets[i].last_pos = Vec(0, 0, 0); 
        comets[i].x_rot = (float)random(-1000, 1001) / 1000.0f;
        comets[i].y_rot = (float)random(-1000, 1001) / 1000.0f;
        comets[i].z_rot = (float)random(-1000, 1001) / 1000.0f;
    }

    while (1) {
        if (handle_animation_background(manager)) break;

        for (int i = 0; i < 10; ++i) {
            // update position
            comets[i].last_pos = comets[i].pos; 
            comets[i].pos = Mat::rot_x(comets[i].x_rot * manager->dt) * Mat::rot_y(comets[i].y_rot * manager->dt) * Mat::rot_z(comets[i].z_rot * manager->dt) * comets[i].pos; 
            
            // update particle trail 
            erase_particles(&comets[i].manager, world); 
            emit_particles(&comets[i].manager, manager->dt, comets[i].pos, 0.01, (comets[i].last_pos - comets[i].pos).norm() * 0.01, M_PI/15); 
            update_particles(&comets[i].manager, manager->dt); 
            render_particles(&comets[i].manager, world);
        }
    }

    destroy_solid(&planet); 
    destroy_solid(&ring); 

    for (int i = 0; i < 10; ++i) destroy_particles(&comets[i].manager); 
}

void hello(struct AnimationsManager *manager, Color *world) {
    Solid hello; 
    init_model(&hello, "/hello.vox"); 
    hello.forward = Mat::rot_x(-M_PI/2) * hello.forward; 
    hello.up = Mat::rot_x(-M_PI/2) * hello.up; 

    hello.forward = Mat::rot_z(M_PI) * hello.forward; 
    hello.up = Mat::rot_z(M_PI) * hello.up; 

    render_solid(&hello, world); 

    while (1) {
        if (handle_animation_background(manager)) break;
    }

    destroy_solid(&hello); 
}

void cube(struct AnimationsManager *manager, Color *world) {
    Solid cube; 
    init_cube(&cube, 32, 4); 

    while (1) {
        if (handle_animation_background(manager)) break;

        erase_solid(&cube, world); 

        cube.forward= Mat::rot_x(M_PI/2 * manager->dt) * Mat::rot_y(M_PI/3 * manager->dt) * Mat::rot_z(M_PI/4 * manager->dt) * cube.forward;
        cube.up= Mat::rot_x(M_PI/2 * manager->dt) * Mat::rot_y(M_PI/3 * manager->dt) * Mat::rot_z(M_PI/4 * manager->dt) * cube.up;
        

        render_solid(&cube, world); 


    }
}

void fireworks(struct AnimationsManager *manager, Color *world) {
    float launch_timer = 0; 
    unsigned next_i = 0; 

    struct Firework {
        Vec pos; 
        Vec target; 
        ParticleManager trail; 
        ParticleManager explosion; 
        enum State {Ground, Launched, Exploded} state; 
    } fireworks[4]; 

    // just set color to 0 for now, we will reset it on launch 
    for (int i = 0; i < 4; ++i) {
        init_particles(&fireworks[i].trail, 2, 0.05, 0, 2); 
        init_explosion(&fireworks[i].explosion, 1, 100, 0, 4);
        fireworks[i].state = Firework::State::Ground; 
    }

    while (1) {
        if (handle_animation_background(manager)) break; 

        launch_timer += manager->dt; 
        if (launch_timer >= 1.0) {
            launch_timer -= 1.0; 

            fireworks[next_i].pos = Vec(0, 0, -32); 
            fireworks[next_i].target = Vec(((float)random(0, 2000001) / 1000000.0f) - 1.0f, ((float)random(0, 2000001) / 1000000.0f) - 1.0f, ((float)random(0, 2000001) / 1000000.0f) - 1.0f) * 16; 
            
            // set the trail to have no size so that it is not rendered
            for (int i = 0; i < fireworks[next_i].trail.num; ++i) fireworks[next_i].trail.particles[i].size = 0; 

            Color color = color565(random(0, 3) == 0 ? 0 : random(0, 2) ? 128 : 255, random(0, 3) == 0 ? 0 : random(0, 2) ? 128 : 255, random(0, 3) == 0 ? 0 : random(0, 2) ? 128 : 255);
            fireworks[next_i].trail.color = color; 
            fireworks[next_i].explosion.color = color; 

            fireworks[next_i].state = Firework::State::Launched; 

            next_i = (next_i + 1) % 4; 
        }
        
        // update and render all not grounded fireworks
        for (int i = 0; i < 4; ++i) if (fireworks[i].state != Firework::State::Ground) {
            
            // if reached target, explode 
            if ((fireworks[i].target - fireworks[i].pos).mag() < 1 && fireworks[i].state == Firework::State::Launched) {
                fireworks[i].state = Firework::State::Exploded; 
                erase_particles(&fireworks[i].trail, world); 
                explode_particles(&fireworks[i].explosion, fireworks[i].pos, 16, 24); 
            }

            // if launched, update and render trail particles 
            if (fireworks[i].state == Firework::State::Launched) {
                fireworks[i].pos = fireworks[i].pos + (fireworks[i].target - fireworks[i].pos).norm() * 16 * manager->dt; 
                
                erase_particles(&fireworks[i].trail, world); 
                emit_particles(&fireworks[i].trail, manager->dt, fireworks[i].pos, 0.1, fireworks[i].pos.norm() * 0.1, 0.1); 
                update_particles(&fireworks[i].trail, manager->dt);
                render_particles(&fireworks[i].trail, world); 
            }

            // if exploding, update and render the explosion
            else if (fireworks[i].state == Firework::State::Exploded) {
                erase_particles(&fireworks[i].explosion, world); 
                update_particles(&fireworks[i].explosion, manager->dt); 
                render_particles(&fireworks[i].explosion, world);

                if (fireworks[i].explosion.particles[0].size < 0.5) {
                    fireworks[i].state = Firework::State::Ground; 
                    erase_particles(&fireworks[i].explosion, world); 
                }
            }
        }
    }
}

void plane(struct AnimationsManager *manager, Color *world) {
    Solid plane; 
    init_model(&plane, "/plane.vox"); 
    plane.pos = Vec(0, 10, 0);
    
    Vec last_pos = plane.pos + Vec(0, 0, -1); 

    ParticleManager jet1; 
    init_particles(&jet1, 3, 0.01, color565(255, 0, 0), 3); 
    ParticleManager jet2; 
    init_particles(&jet2, 3, 0.01, color565(255, 0, 0), 3); 

    while (1) {
        if (handle_animation_background(manager)) break;

        erase_solid(&plane, world); 

        plane.up = Mat::rot_y(M_PI/2 * manager->dt) * plane.up; 

        render_solid(&plane, world); 


        Vec right = plane.up.cross(plane.forward); 
        erase_particles(&jet1, world);
        emit_particles(&jet1, manager->dt, plane.pos + (plane.forward * -10) + (right * 10) + (plane.up * -3), 2, plane.forward * -16, M_PI/12);  
        update_particles(&jet1, manager->dt);
        render_particles(&jet1, world); 

        erase_particles(&jet2, world);
        emit_particles(&jet2, manager->dt, plane.pos + (plane.forward * -10) + (right * -10) + (plane.up * -3), 2, plane.forward * -16, M_PI/12);  
        update_particles(&jet2, manager->dt);
        render_particles(&jet2, world); 
    }

    destroy_solid(&plane); 
    destroy_particles(&jet1); 
    destroy_particles(&jet2); 
}

// global world pointer is shared between the threads
Color *world;  // global but still passed into everything before this
void run_animations(void *params) {
    struct AnimationsManager manager;
    init_animations_manager(&manager);
    manager.animations[0] = dino;
    manager.animations[1] = rocket;
    manager.animations[2] = planet; 
    manager.animations[3] = hello; 
    manager.animations[4] = cube; 
    manager.animations[5] = fireworks; 
    manager.animations[6] = plane; 



    while (1) {
        manager.animations[manager.current](&manager, world);
        // clear the entire world after an animation finishes for anything that was not erased
        memset(world, 0, 64 * 64 * 64 * sizeof(Color));
    }
}

void run_display(void *params) {
    Servo motor; // create motor memory
    start_motor(&motor); // start motor
    pinMode(SENSOR, INPUT_PULLUP);  // initialize the sensor input

    MatrixPanel_I2S_DMA *display = get_display();
    
    unsigned last = 0;
    unsigned diff = 150000;
    unsigned loop_time = 0;
    int prev_sensor = false;

    unsigned last_delay = millis();

    while (1) {
        // SENSOR LOGIC
        unsigned start = micros();
        unsigned now = micros();

        int sensor = digitalRead(SENSOR);

        if (sensor && !prev_sensor) {
            diff = now - last;
            last = now;
        }

        prev_sensor = sensor;

        // CALC ANGLE AND DRAW
        float angle = (float)(now - last) / diff * 2.0f * M_PI;
        draw_slice(display, world, angle);

        // POSSIBLE THREAD DELAY
        if (millis() - last_delay >= 100) {
            last_delay = millis();
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }  
}

void setup() {
    Serial.begin(115200);
    LittleFS.begin();

    world = (uint16_t*)heap_caps_malloc(64 * 64 * 64 * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    memset(world, 0, 64 * 64 * 64 * sizeof(Color));

    xTaskCreatePinnedToCore(
        run_display,       // function
        "Run Display",     // name
        4096,             // stack size
        NULL,             // parameter
        1,                // priority
        NULL,             // task handle
        0                // core number
    );

    xTaskCreatePinnedToCore(
        run_animations,       // function
        "Run Animations",     // name
        8192,             // stack size
        NULL,             // parameter
        1,                // priority
        NULL,             // task handle
        1                // core number
    );
}

void loop() {}
