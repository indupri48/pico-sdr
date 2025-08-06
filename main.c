// Pico libraries
#include <pico/stdlib.h>
#include "hardware/timer.h"

// Project libraries
#include "audio.h"
#include "adc_engine.h"

int running = 1;

uint32_t busy_time;

int16_t audio_buffer[ADC_BUFFER_LENGTH];

void process_samples(uint16_t *samples) {

    // Start the timer
    uint32_t start_time = time_us_32();

    // Actually process the samples
    for(int i = 0; i < ADC_BUFFER_LENGTH; i++) {
        audio_buffer[i] = (int16_t)samples[i] - 2048;
    }
    // Push the samples to an output
    audio_push_samples(audio_buffer);

    // Stop the timer and measure the elapsed time
    busy_time = time_us_32() - start_time;

}

int main() {

    audio_init();
    adc_engine_init(&process_samples);
    adc_engine_start();
    
    adc_engine_run();
    
    return 0;

}