#include <pico/stdlib.h>
#include "hardware/adc.h"
#include "hardware/dma.h"

#include "adc_engine.h"

#define ADC_PIN 26

// Buffer variables
static uint16_t ping_buffer[ADC_BUFFER_LENGTH];
static uint16_t pong_buffer[ADC_BUFFER_LENGTH];
static uint16_t *ping_buffer_start = &ping_buffer[0];
static uint16_t *pong_buffer_start = &pong_buffer[0];

// DMA variables
static uint ping_dma_channel;
static uint ping_reset_dma_channel;
static uint pong_dma_channel;
static uint pong_reset_dma_channel;

static int running = 1;

// Callback
void (*callback)(uint16_t *samples);

void adc_engine_init(void (*sample_callback)(uint16_t *samples)) {

    callback = sample_callback;

    // Set up the ADC
    adc_gpio_init(ADC_PIN);
    adc_init();
    adc_fifo_setup(
        true,
        true,
        1,                                                                                      // assert DREQ (and IRQ) when at least 1 sample present in the FIFO
        false,                                                                                  // 8 bit reads mean that we won't see the error bit so disable it
        false                                                                                    // shift each sample to 8 bits from 12 bits
    );
    adc_select_input(0);
    adc_set_clkdiv(3840 - 1);

    // Set up the ping-pong DMAs from the ADC FIFO to our capture buffers
    ping_dma_channel = dma_claim_unused_channel(true);
    ping_reset_dma_channel = dma_claim_unused_channel(true);
    pong_dma_channel = dma_claim_unused_channel(true);
    pong_reset_dma_channel = dma_claim_unused_channel(true);

    dma_channel_config ping_dma_config = dma_channel_get_default_config(ping_dma_channel);
    channel_config_set_transfer_data_size(&ping_dma_config, DMA_SIZE_16);                        // do one 8-bit transfer (i.e. one sample) at a time
    channel_config_set_read_increment(&ping_dma_config, false);                                 // always read from the ADC FIFO
    channel_config_set_write_increment(&ping_dma_config, true);                                 // fill up the capture buffer incrementally
    channel_config_set_dreq(&ping_dma_config, DREQ_ADC);                                        // pace DMA on each sample's arrival
    channel_config_set_chain_to(&ping_dma_config, ping_reset_dma_channel);                            // when the ping DMA has finished, immediately start the pong DMA
    dma_channel_configure(
        ping_dma_channel,
        &ping_dma_config,
        ping_buffer,
        &adc_hw->fifo,
        ADC_BUFFER_LENGTH,
        false
    );

    dma_channel_config ping_reset_dma_config = dma_channel_get_default_config(ping_reset_dma_channel);
    channel_config_set_transfer_data_size(&ping_reset_dma_config, DMA_SIZE_32);                        // do one 8-bit transfer (i.e. one sample) at a time
    channel_config_set_read_increment(&ping_reset_dma_config, false);                                 // always read from the ADC FIFO
    channel_config_set_write_increment(&ping_reset_dma_config, false);                                 // fill up the capture buffer incrementally
    channel_config_set_chain_to(&ping_reset_dma_config, pong_dma_channel);                            // when the ping DMA has finished, immediately start the pong DMA
    dma_channel_configure(
        ping_reset_dma_channel,
        &ping_reset_dma_config,
        &dma_hw->ch[ping_dma_channel].write_addr,
        &ping_buffer_start,
        1,
        false
    );
    
    dma_channel_config pong_dma_config = dma_channel_get_default_config(pong_dma_channel);
    channel_config_set_transfer_data_size(&pong_dma_config, DMA_SIZE_16);                       // do one 8-bit transfer (i.e. one sample) at a time
    channel_config_set_read_increment(&pong_dma_config, false);                                // always read from the ADC FIFO
    channel_config_set_write_increment(&pong_dma_config, true);                                // fill up the capture buffer incrementally
    channel_config_set_dreq(&pong_dma_config, DREQ_ADC);                                       // pace DMA on each sample's arrival
    channel_config_set_chain_to(&pong_dma_config, pong_reset_dma_channel);                           // when the pong DMA has finished, immediately start the ping DMA
    dma_channel_configure(
        pong_dma_channel,
        &pong_dma_config,
        pong_buffer,
        &adc_hw->fifo,
        ADC_BUFFER_LENGTH,
        false
    );

    dma_channel_config pong_reset_dma_config = dma_channel_get_default_config(pong_reset_dma_channel);
    channel_config_set_transfer_data_size(&pong_reset_dma_config, DMA_SIZE_32);                       // do one 8-bit transfer (i.e. one sample) at a time
    channel_config_set_read_increment(&pong_reset_dma_config, false);                                // always read from the ADC FIFO
    channel_config_set_write_increment(&pong_reset_dma_config, false);                                // fill up the capture buffer incrementally
    channel_config_set_chain_to(&pong_reset_dma_config, ping_dma_channel);                           // when the pong DMA has finished, immediately start the ping DMA
    dma_channel_configure(
        pong_reset_dma_channel,
        &pong_reset_dma_config,
        &dma_hw->ch[pong_dma_channel].write_addr,
        &pong_buffer_start,
        1,
        false
    );

}

void adc_engine_start() {

    dma_start_channel_mask(1u << ping_dma_channel);
    adc_run(true);

}

void adc_engine_run() {

    while(running) {

        // Wait for the ping buffer to fill up and then pass the samples to the callback function
        dma_channel_wait_for_finish_blocking(ping_dma_channel);
        callback(ping_buffer);

        // Wait for the pong buffer to fill up and then pass the samples to the callback function
        dma_channel_wait_for_finish_blocking(pong_dma_channel);
        callback(pong_buffer);

        // REPEAT

    }

}

void adc_engine_stop() {

    // Stop everything
    adc_run(false);                                                                            // stop the ADC
    adc_fifo_drain();  

}
