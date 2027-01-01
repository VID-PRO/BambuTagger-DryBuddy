#pragma once

#include <stdint.h>

// Start the non-blocking alert sound task (call after M5.begin()).
void audioBegin();

// Set output volume (0-100); applied before each sound sequence.
void audioSetVolume(uint8_t volume);

void audioPlayKey();
void audioPlayDone();
void audioPlayError();
void audioPlayTest();
