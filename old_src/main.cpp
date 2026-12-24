#include <Arduino.h> 

#include "world.h"
#include "display.cpp"
#include "animations.cpp"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"


// stuff is automatically constructed in c++, so no need to call init functions
World world; 
Animation animation; 
Display display; 

void run_display(void *params) {
    display.start_motor();

    uint32_t last_delay = millis();

    while (true) {
        display.update(&world);

        if (millis() - last_delay >= 100) {
            last_delay = millis();
            vTaskDelay(pdMS_TO_TICKS(1));
        }
    }
}


void run_animations(void *params) {
    while (true) {
        // animation.update(&world); 
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

void setup() {
    Serial.begin(115200); 
    xTaskCreatePinnedToCore(
        run_display,       // function
        "Run Display",     // name
        4096,             // stack size
        NULL,             // parameter
        1,                // priority
        NULL,             // task handle
        0                 // core number
    );

    xTaskCreatePinnedToCore(
        run_animations,       // function
        "Run Animations",     // name
        4096,             // stack size
        NULL,             // parameter
        1,                // priority
        NULL,             // task handle
        1                 // core number
    );
}


void loop() {}