// Is in charge of physical display stuff, abstracting away all hardware communication 
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32Servo.h>
#include "world.h"
#define SENSOR 20

class Display {
    MatrixPanel_I2S_DMA *display; 

    uint32_t last = 0; 
    uint32_t diff = 150000; 
    uint32_t loop_time = 0; 
    bool prev_sensor = false; 
    
    Servo motor; 

    public: 

    Display() {
        HUB75_I2S_CFG mxconfig(64, 64, 1);
        mxconfig.gpio.e = 21;
        mxconfig.latch_blanking = 1;
        mxconfig.setPixelColorDepthBits(2); // extremely low color depth which I am okay with for high fps
        display = new MatrixPanel_I2S_DMA(mxconfig); // allocates on the heap and calls constructor 
        display->begin(); // dma_display is a pointer :)
        display->setBrightness8(128); //0-255
        display->clearScreen();

        pinMode(SENSOR, INPUT_PULLUP);
        motor.attach(1, 1000, 2000); 
    }

    void draw_slice(World *world, float angle) {
        // look at any possible optimizations for this 
        display->clearScreen(); 
        float cos_a = cosf(angle); 
        float sin_a = sinf(angle);
        for (int dx = 0; dx < 64; dx++) {
            int x = cos_a * (dx - 32);
            int y = sin_a * (dx - 32);
            for (int dy = 0; dy < 64; dy++) {
                int z = 32 - dy;
                Color color = *(world->get(x, y, z));
                if (color != 0) display->drawPixel(dx, dy, color);
            }
        }
    }

    void update(World *world) {
        uint32_t start = micros(); 
        uint32_t now = micros(); 

        bool sensor = digitalRead(SENSOR); 

        if (sensor && !prev_sensor) {
            diff = now - last; 
            last = now; 
        }

        prev_sensor = sensor; 

        float angle = (float)(now - last) / diff * 2.0f * M_PI; 

        draw_slice(world, angle); 
    }

    void start_motor() {
        motor.setPeriodHertz(50);
        motor.attach(1, 1000, 2000);

        motor.writeMicroseconds(1000);
        delay(3000); // allow ESC to arm

        for (int pulse = 1000; pulse <= 1240; pulse++) {
            motor.writeMicroseconds(pulse);
            delay(30); // 150 steps × ~66.7 ms = ~10 s
        }
    }
}; 

