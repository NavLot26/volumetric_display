#pragma once

#include <Arduino.h> 
#include "color.h"
#define BUTTON1 0
#define BUTTON2 45
#define NUM_ANIMATIONS 7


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





