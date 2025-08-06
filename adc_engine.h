#include <pico/stdlib.h>

#define ADC_BUFFER_LENGTH 200

void adc_engine_init(void (*samples_callback)(uint16_t *samples));

void adc_engine_start();

void adc_engine_run();

void adc_engine_stop();