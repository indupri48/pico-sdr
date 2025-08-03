
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/dma.h"
#include "audio.h"

#define AUDIO_PIN 0

// PWM
const uint pwm_frequency = 250000; // 250kHz
const uint audio_rate = 12500; // 12.5kHz
#define INTERPOLATION_FACTOR 20
const uint16_t wrap_value = 499; // (125MHz / 250kHz) - 1
uint slice_number;

// Ping and pong buffers
#define AUDIO_BUFFER_LENGTH 200
#define TOP_BUFFER_LENGTH AUDIO_BUFFER_LENGTH * INTERPOLATION_FACTOR
static uint16_t ping_buffer[TOP_BUFFER_LENGTH];
static uint16_t pong_buffer[TOP_BUFFER_LENGTH];

// Ping and pong DMA channels
uint ping_dma_channel;
uint pong_dma_channel;
dma_channel_config ping_dma_config;
dma_channel_config pong_dma_config;

void audio_init() {

    // Configure the GPIO pin to output PWM audio
    gpio_set_function(AUDIO_PIN, GPIO_FUNC_PWM);
    gpio_set_drive_strength(AUDIO_PIN, GPIO_DRIVE_STRENGTH_12MA);

    // Configure the PWM for this pin
    slice_number = pwm_gpio_to_slice_num(AUDIO_PIN);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 1.f); // PWM clock to run at 125MHz
    pwm_config_set_wrap(&config, wrap_value);
    pwm_init(slice_number, &config, true);

    // Claim and configure the ping and pong DMA channels for the PWM top value
    ping_dma_channel = dma_claim_unused_channel(true);
    pong_dma_channel = dma_claim_unused_channel(true);

    ping_dma_config = dma_channel_get_default_config(ping_dma_channel);
    channel_config_set_transfer_data_size(&ping_dma_config, DMA_SIZE_16);                        // do one 8-bit transfer (i.e. one sample) at a time
    channel_config_set_read_increment(&ping_dma_config, true);                                 // always read from the ADC FIFO
    channel_config_set_write_increment(&ping_dma_config, false);                                 // fill up the capture buffer incrementally
    channel_config_set_dreq(&ping_dma_config, DREQ_PWM_WRAP0 + slice_number);                                        // pace DMA on each sample's arrival
    dma_channel_configure(
        ping_dma_channel,
        &ping_dma_config,
        &pwm_hw->slice[slice_number].cc,
        ping_buffer,
        TOP_BUFFER_LENGTH,
        false
    );

    pong_dma_config = dma_channel_get_default_config(pong_dma_channel);
    channel_config_set_transfer_data_size(&pong_dma_config, DMA_SIZE_16);                        // do one 8-bit transfer (i.e. one sample) at a time
    channel_config_set_read_increment(&pong_dma_config, true);                                 // always read from the ADC FIFO
    channel_config_set_write_increment(&pong_dma_config, false);                                 // fill up the capture buffer incrementally
    channel_config_set_dreq(&pong_dma_config, DREQ_PWM_WRAP0 + slice_number);                                        // pace DMA on each sample's arrival
    dma_channel_configure(
        pong_dma_channel,
        &pong_dma_config,
        &pwm_hw->slice[slice_number].cc,
        pong_buffer,
        TOP_BUFFER_LENGTH,
        false
    );

}

static void interpolate_sample(int16_t sample, uint16_t *top_buffer) {
    int32_t tmp_sample = (int32_t)sample + INT16_MAX; // between 0 and 65536
    tmp_sample = tmp_sample >> 8;
    for(uint i = 0; i < INTERPOLATION_FACTOR; i++) {
        *(top_buffer + i) = (uint16_t)tmp_sample;
    }
}

void audio_push_samples(int16_t *audio_samples) {

    static bool write_to_ping_buffer = true;

    if(write_to_ping_buffer) {
        for(int i = 0; i < AUDIO_BUFFER_LENGTH; i++) {
            interpolate_sample(audio_samples[i], &ping_buffer[i * INTERPOLATION_FACTOR]);
        }
        dma_channel_wait_for_finish_blocking(pong_dma_channel);
        dma_channel_set_read_addr(ping_dma_channel, ping_buffer, true);
        write_to_ping_buffer = false;
    } else {
        for(int i = 0; i < AUDIO_BUFFER_LENGTH; i++) {
            interpolate_sample(audio_samples[i], &pong_buffer[i * INTERPOLATION_FACTOR]);
        }
        dma_channel_wait_for_finish_blocking(ping_dma_channel);
        dma_channel_set_read_addr(pong_dma_channel, pong_buffer, true);
        write_to_ping_buffer = true;
    }

}