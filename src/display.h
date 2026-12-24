#pragma once
#include <math.h>
#include <ESP32-HUB75-MatrixPanel-I2S-DMA.h>
#include <ESP32Servo.h>
#include "color.h"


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
