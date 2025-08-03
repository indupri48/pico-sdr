#include <pico/stdlib.h>
#include "hardware/adc.h"
#include "hardware/dma.h"
#include "audio.h"

#define ADC_PIN 26

// Capture buffer
#define CAPTURE_LENGTH 200
uint16_t ping_buffer[CAPTURE_LENGTH];
uint16_t pong_buffer[CAPTURE_LENGTH];
uint16_t *ping_buffer_start = &ping_buffer[0];
uint16_t *pong_buffer_start = &pong_buffer[0];

int running = 1;

int main() {

    audio_init();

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
    adc_set_clkdiv(3840 - 1);                                                                          // run the clock at full-speed, setting ADC sample rate to 500kHz

    // Set up the ping-pong DMAs from the ADC FIFO to our capture buffers
    uint ping_dma_channel = dma_claim_unused_channel(true);
    uint ping_reset_dma_channel = dma_claim_unused_channel(true);
    uint pong_dma_channel = dma_claim_unused_channel(true);
    uint pong_reset_dma_channel = dma_claim_unused_channel(true);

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
        CAPTURE_LENGTH,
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
        CAPTURE_LENGTH,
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

    // Set the ADC going
    dma_start_channel_mask(1u << ping_dma_channel);
    adc_run(true);

    int16_t audio_buffer[200];
    
    // Enter the main loop of program on core 1
    while(running) {

        // Once the ping buffer has filled up, process its samples
        dma_channel_wait_for_finish_blocking(ping_dma_channel);
        for(int i = 0; i < 200; i++) {
            audio_buffer[i] = (int16_t)ping_buffer[i] - 2048;
            // audio_buffer[i] *= 16;
        }
        audio_push_samples(audio_buffer);
        
        // Once the pong buffer has filled up, process its samples
        dma_channel_wait_for_finish_blocking(pong_dma_channel);
        for(int i = 0; i < 200; i++) {
            audio_buffer[i] =  (int16_t)pong_buffer[i] - 2048;
            // audio_buffer[i] *= 16;
        }
        audio_push_samples(audio_buffer);

    }

    // Stop everything
    adc_run(false);                                                                            // stop the ADC
    adc_fifo_drain();  

    return 0;

}