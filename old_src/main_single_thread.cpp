// I will use c++ convetntion only for simple math things like vectors and Matricies 
#include <math.h>
#include <Arduino.h> 
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32Servo.h>
#define SENSOR 20
#include <LittleFS.h>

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

    static Mat rotation_x(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[9] = {
            1, 0, 0,
            0, c, -s,
            0, s, c
        };

        return Mat(vals);
    }

    static Mat rotation_y(float angle) {
        float c = cosf(angle);
        float s = sinf(angle);

        float vals[9] = {
             c, 0, s,
             0, 1, 0,
            -s, 0, c
        };

        return Mat(vals);
    }

    static Mat rotation_z(float angle) {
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

Color color444(unsigned char r, unsigned char g, unsigned char b) {
    return ((r & 0x0F) << 8) | ((g & 0x0F) << 4) |(b & 0x0F);
}

//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

MatrixPanel_I2S_DMA *get_display() {
    HUB75_I2S_CFG mxconfig(64, 64, 1);
    mxconfig.gpio.e = 21;
    //mxconfig.latch_blanking = 1;
    mxconfig.double_buff = true;
    mxconfig.setPixelColorDepthBits(2); // extremely low color depth which I am okay with for high fps
    MatrixPanel_I2S_DMA *display = new MatrixPanel_I2S_DMA(mxconfig); // allocates on the heap and calls constructor 
    display->begin(); // dma_display is a pointer :)
    display->setBrightness8(255); //0-255
    display->clearScreen();

    return display; 
}

void draw_half_slice(MatrixPanel_I2S_DMA *display, Color *world, float angle, int top) {
    display->clearScreen(); 
    float cos_a = cosf(angle); 
    float sin_a = sinf(angle);
    for (int dx = 0; dx < 64; ++dx) {
        int x = cos_a * (dx - 32);
        int y = sin_a * (dx - 32);
        for (int dy = !top * 32; !top * 32 + 32; ++dy) {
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

    for (int pulse = 1000; pulse <= 1240; pulse++) {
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
                    cube->voxels[i].color = color444((x > 0) * 7 + 8, (y > 0) * 7 + 8, (z > 0) * 7 + 8); 
                    ++i; 
                } 


            }
        }
    }
}

void init_model(struct Solid *model, const char *file_name) {
    Serial.println("Initializing model"); 
    model->pos = Vec(0, 0, 0);
    model->forward = Vec(0, 1, 0);
    model->up = Vec(0, 0, 1);

    Serial.println("Opening file"); 
    File f = LittleFS.open(file_name, "r"); 
    
    char magic_header[4]; 
    f.read((unsigned char*)magic_header, 4); // f.read expects bytes, so we convert
    Serial.println("Read Header");
    Serial.println(magic_header); 


    unsigned int version; 
    f.read((unsigned char*)&version, 4); 

    unsigned int size_x, size_y, size_z; 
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

        else if (memcmp(chunk, "XYZI", 4) == 0) {
            f.read((unsigned char*)&model->num_voxels, 4); // read in number of voxels
            model->voxels = (Solid::Voxel*)malloc(model->num_voxels * sizeof(Solid::Voxel));

            for (unsigned i = 0; i < model->num_voxels; ++i) {
                unsigned char x, y, z;  

                f.read(&x, 1);
                f.read(&y, 1); 
                f.read(&z, 1); 
                f.seek(f.position() + 1); // skip color for now

                model->voxels[i].x = (signed char)x - (signed char)size_x/2; 
                model->voxels[i].y = (signed char)y - (signed char)size_y/2; 
                model->voxels[i].z = (signed char)z - (signed char)size_z/2; 
                model->voxels[i].color = color444(15, 15, 15); // just green for now 
            }
        }

        else f.seek(f.position() + size); // skip the chunk by moving forward by its size if we dont cubee about it
    }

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
 
//////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////


// global world pointer is shared between the threads 
Color *world; 
MatrixPanel_I2S_DMA *display; 

unsigned last = 0; 
unsigned diff = 150000; 
unsigned loop_time = 0; 
int prev_sensor = false; 

unsigned last_delay = millis(); 

void run_display(void *params) {
   
   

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

void run_animations(void *params) {
    unsigned last_time = micros(); 

    // intialize solids 
    struct Solid dino; 
    init_model(&dino, "/dino.vox"); 

    struct Solid cube; 
    init_cube(&cube, 16, 4); 
    cube.pos = Vec(16, 16, 16); 

    render_solid(&dino, world); // render once because it is still
    
    while (1) {
        uint32_t now = micros();
        float dt = (now - last_time) / 1000000.0f;
        last_time = now;

        erase_solid(&cube, world); 
        
        cube.forward = Mat::rotation_x(dt) * Mat::rotation_y(dt * 0.5) * Mat::rotation_z(dt * 0.25) * cube.forward; 
        cube.up = Mat::rotation_x(dt) * Mat::rotation_y(dt * 0.5) * Mat::rotation_z(dt * 0.25) * cube.up; 

        render_solid(&cube, world); 

        vTaskDelay(83 / portTICK_PERIOD_MS);
    }
}

void setup() {
    Serial.begin(115200);
    LittleFS.begin(); 

    world = (uint16_t*)heap_caps_malloc(64 * 64 * 64 * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    memset(world, 0, 64 * 64 * 64 * sizeof(Color));
    display = get_display();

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
        run_animations_with_timing,       // function
        "Run Animations",     // name
        8192,             // stack size
        NULL,             // parameter
        1,                // priority
        NULL,             // task handle
        1                // core number
    );
}


void loop() {}