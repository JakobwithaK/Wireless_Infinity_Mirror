#include <zephyr/kernel.h>
#include <zephyr/audio/dmic.h>
#include <zephyr/logging/log.h>
#include <zephyr/device.h>
#include <stdlib.h>
#include <zephyr/drivers/gpio.h>
#include <math.h>
#include "mic.h"
#include "common.h"
#include "config.h"

//TODO better error handling

LOG_MODULE_DECLARE(MY_LOG_MODULE_NAME, MY_LOG_LEVEL);

#define MAX_SAMPLE_RATE 16000
#define SAMPLE_BIT_WIDTH 16
#define BYTES_PER_SAMPLE SAMPLE_BIT_WIDTH / 8
#define READ_TIMEOUT 1000

/* Size of a block for 100 ms of audio data. */
#define BLOCK_SIZE(_sample_rate, _number_of_channels) \
	(BYTES_PER_SAMPLE * (_sample_rate / 10) * _number_of_channels)

#define MAX_BLOCK_SIZE BLOCK_SIZE(MAX_SAMPLE_RATE, 1)
#define BLOCK_COUNT 8

#define THREAD_STACK_SIZE 2048

//TODO figure out clap detection or just use loud noise
#define CLAP_THRESHOLD 10000       
#define MIN_QUIET_LEVEL   4000   // Volume must drop below this to count as "silence"
#define CLAP_COOLDOWN_MS 150     
#define CLAP_WINDOW_MS   1000

K_MEM_SLAB_DEFINE_STATIC(mem_slab, MAX_BLOCK_SIZE, BLOCK_COUNT, 4);

K_SEM_DEFINE(micSem, 0, 1); //start locked

static const struct device *mic_dev = DEVICE_DT_GET(DT_NODELABEL(pdm0));
static const struct gpio_dt_spec mic_pwr = GPIO_DT_SPEC_GET(DT_ALIAS(mic_pwr), gpios);
static struct dmic_cfg global_cfg;
static struct pcm_stream_cfg global_stream;

static bool is_running = false;
static int32_t amplitude;

static bool clap2Detected = false;
static bool clap1Detected = false;
static int64_t lastClapTime = 0;
static bool has_silence_occurred = true;

/**
 * @brief Get the amplitude of the microphone
 * 
 */
int32_t getAmplitude(void){
	return amplitude;
}

/**
 * @brief Checks if a double clap occurred since the last call.
 * @return true if detected, false otherwise.
 */
bool wasClapDetected(void) {
    if (clap2Detected) {
        clap2Detected = false; // Reset
        return true;
    }
    return false;
}

/**
 * @brief When microphone is running, this thread 
 * 
 */
void micThread(void) {
	void *buffer;
    uint32_t size;
    int ret;

    while (1) {
        if (!is_running) {
            k_sem_take(&micSem, K_FOREVER);
            continue;
        }
		/* Release buffer back to slab */
		//k_mem_slab_free(&mem_slab, buffer);
        /* Wait for PDM data */
        ret = dmic_read(mic_dev, 0, &buffer, &size, READ_TIMEOUT);

        if (ret == 0 && size > 0) {
            int16_t *samples = (int16_t *)buffer;
            int num_samples = size / BYTES_PER_SAMPLE;
            
            int32_t min_v = samples[0];
            int32_t max_v = samples[0];

            /* Find highest and lowest values to calculate amplitude*/
            for (int i = 0; i < num_samples; i++) {
                if (samples[i] < min_v) min_v = samples[i];
                if (samples[i] > max_v) max_v = samples[i];
            }

            amplitude = max_v - min_v;
            //LOG_DBG("mic amp: %d", amplitude);

			/*if (amplitude < MIN_QUIET_LEVEL) {
    			has_silence_occurred = true;
			}
			int64_t now = k_uptime_get();
			if(!clap1Detected){
				if (amplitude > CLAP_THRESHOLD) {
					lastClapTime = now;
					has_silence_occurred = false;
					clap1Detected = true;
					LOG_INF("First clap detected...");
				}
			}
			else{
				// 1. Check for Timeout (First clap was too long ago)
				if ((now - lastClapTime) > CLAP_WINDOW_MS) {
					clap1Detected = false;
					LOG_INF("Double clap timed out.");
				} 
				// 2. Check for Second Clap (Only after cooldown)
				else if (amplitude > CLAP_THRESHOLD && (now - lastClapTime) > CLAP_COOLDOWN_MS && has_silence_occurred) {
					LOG_INF("DOUBLE CLAP DETECTED!");
					has_silence_occurred = false;
					clap2Detected = true;  // Trigger the flag
					clap1Detected = false; // Reset
				}
			}*/
            /* Release buffer back to slab */
            k_mem_slab_free(&mem_slab, buffer);
        } else if (ret < 0) {
            LOG_WRN("PDM read error/timeout: %d", ret);
        }
    }
}

/**
 * @brief Initialize microphone settings
 * 
 * @return ERROR or OK
 */
int micInit(void) {

    if (!device_is_ready(mic_dev)) {
        LOG_ERR("PDM device not ready");
        return ERROR;
    }

    global_stream.pcm_width = SAMPLE_BIT_WIDTH;
    global_stream.mem_slab  = &mem_slab;
   
    global_cfg.io.min_pdm_clk_freq = 1000000;
    //global_cfg.io.max_pdm_clk_freq = 3200000;
    global_cfg.io.max_pdm_clk_freq = 2400000; //don't need speed so high
    global_cfg.io.min_pdm_clk_dc   = 40;
    global_cfg.io.max_pdm_clk_dc   = 60;
    //global_cfg.io.pdm_clk_pol = 0;
    //global_cfg.io.pdm_data_pol = 0;
	global_cfg.channel.req_num_streams = 1;

    global_cfg.channel.req_num_chan = 1;
    global_cfg.channel.req_chan_map_lo = dmic_build_channel_map(0, 0, PDM_CHAN_LEFT);
    global_stream.pcm_rate  = MAX_SAMPLE_RATE;
    global_stream.block_size = BLOCK_SIZE(MAX_SAMPLE_RATE, 1);

    global_cfg.streams = &global_stream;
	LOG_DBG("configuring mic");
    int ret = dmic_configure(mic_dev, &global_cfg);
    if (ret < 0) {
        LOG_DBG("Failed to configure: %d", ret);
        return ERROR;
    }
	//micOn();
    return OK;
}

/**
 * @brief Turn on microphone
 * 
 * @return ERROR or OK
 */
int micOn(void) {
	gpio_pin_configure_dt(&mic_pwr, GPIO_OUTPUT_HIGH);
	k_msleep(50); //wait for power to stabilize
	int ret = dmic_trigger(mic_dev, DMIC_TRIGGER_START);
    k_msleep(10);
	if (ret == 0) {
        is_running = true;
        k_sem_give(&micSem);
        LOG_DBG("Microphone on");
		return OK;
    } else {
        LOG_DBG("failed to start Mic: %d", ret);
		return ERROR;
    }
}

/**
 * @brief Turn off microphone
 * 
 * @return ERROR or OK
 */
int micOff(void) {
    is_running = false;
    
	int ret = dmic_trigger(mic_dev, DMIC_TRIGGER_STOP);
	if (ret != 0) {
        LOG_DBG("dmic trigger failed");
		return ERROR;
    } 
	k_msleep(50); //wait for power to stabilize
	gpio_pin_configure_dt(&mic_pwr, GPIO_OUTPUT_LOW);
    k_sem_reset(&micSem);
    LOG_DBG("Microphone off");
	return OK;
}

K_THREAD_DEFINE(micThreadID, THREAD_STACK_SIZE, micThread, NULL, NULL, NULL,
			    MIC_THREAD_PRIORITY, 0, 0);