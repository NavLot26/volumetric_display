#include <Arduino.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32Servo.h>
#include "color.h"
#include "manager.h"
#include "animations.h"
#include "display.h"
#define SENSOR 20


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