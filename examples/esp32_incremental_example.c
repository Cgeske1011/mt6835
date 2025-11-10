/**
 * @file esp32_incremental_example.c
 * @brief MT6835 ESP32 Incremental ABZ Example using PCNT
 *
 * This example demonstrates how to use the MT6835 driver with ESP32
 * reading incremental ABZ quadrature encoder signals using the Pulse
 * Counter (PCNT) peripheral.
 *
 * Hardware Connections:
 * - MT6835 A -> GPIO 34
 * - MT6835 B -> GPIO 35
 * - MT6835 Z -> GPIO 32
 * - SPI for configuration (see esp32_spi_example.c for SPI pins)
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "driver/pcnt.h"
#include "esp_log.h"
#include "mt6835.h"

/* Pin definitions */
#define PIN_NUM_MISO    19
#define PIN_NUM_MOSI    23
#define PIN_NUM_CLK     18
#define PIN_NUM_CS      5

/* Encoder pins */
#define PIN_ENCODER_A   34
#define PIN_ENCODER_B   35
#define PIN_ENCODER_Z   32

/* PCNT configuration */
#define PCNT_UNIT       PCNT_UNIT_0
#define PCNT_H_LIM      32767
#define PCNT_L_LIM      -32768

static const char *TAG = "MT6835_INC";

/* SPI device handle */
static spi_device_handle_t spi_handle;

/* MT6835 instance */
static mt6835_t encoder;
static mt6835_hal_t hal;

/* Position tracking */
static int64_t total_position = 0;
static int16_t last_count = 0;

/* ============================================================================
 * HAL Implementation for ESP32
 * ============================================================================ */

int esp32_spi_transfer(mt6835_t *handle, const uint8_t *tx_data,
                       uint8_t *rx_data, uint16_t length)
{
    esp_err_t ret;
    spi_transaction_t t;

    memset(&t, 0, sizeof(t));
    t.length = length * 8;
    t.tx_buffer = tx_data;
    t.rx_buffer = rx_data;

    ret = spi_device_transmit(spi_handle, &t);
    return (ret == ESP_OK) ? 0 : -1;
}

uint8_t esp32_gpio_read(mt6835_t *handle, uint8_t pin)
{
    return gpio_get_level(pin);
}

void esp32_delay_ms(uint32_t ms)
{
    vTaskDelay(ms / portTICK_PERIOD_MS);
}

void esp32_delay_us(uint32_t us)
{
    ets_delay_us(us);
}

/* ============================================================================
 * PCNT (Pulse Counter) Initialization
 * ============================================================================ */

static void pcnt_init(void)
{
    /* PCNT unit configuration */
    pcnt_config_t pcnt_config = {
        .pulse_gpio_num = PIN_ENCODER_A,
        .ctrl_gpio_num = PIN_ENCODER_B,
        .channel = PCNT_CHANNEL_0,
        .unit = PCNT_UNIT,
        .pos_mode = PCNT_COUNT_INC,   // Count up on rising edge when ctrl=1
        .neg_mode = PCNT_COUNT_DEC,   // Count down on falling edge when ctrl=1
        .lctrl_mode = PCNT_MODE_REVERSE,  // Reverse when ctrl=0
        .hctrl_mode = PCNT_MODE_KEEP,     // Keep when ctrl=1
        .counter_h_lim = PCNT_H_LIM,
        .counter_l_lim = PCNT_L_LIM,
    };

    /* Initialize PCNT unit */
    pcnt_unit_config(&pcnt_config);

    /* Configure Channel 1 (for full quadrature decoding) */
    pcnt_config.pulse_gpio_num = PIN_ENCODER_B;
    pcnt_config.ctrl_gpio_num = PIN_ENCODER_A;
    pcnt_config.channel = PCNT_CHANNEL_1;
    pcnt_config.pos_mode = PCNT_COUNT_DEC;
    pcnt_config.neg_mode = PCNT_COUNT_INC;

    pcnt_unit_config(&pcnt_config);

    /* Set glitch filter (to filter noise) */
    pcnt_set_filter_value(PCNT_UNIT, 100);
    pcnt_filter_enable(PCNT_UNIT);

    /* Clear counter */
    pcnt_counter_pause(PCNT_UNIT);
    pcnt_counter_clear(PCNT_UNIT);

    /* Start counter */
    pcnt_counter_resume(PCNT_UNIT);

    ESP_LOGI(TAG, "PCNT initialized successfully");
}

/* ============================================================================
 * Position Reading with Overflow Handling
 * ============================================================================ */

static int64_t pcnt_get_position(void)
{
    int16_t count = 0;
    pcnt_get_counter_value(PCNT_UNIT, &count);

    /* Detect overflow */
    int32_t delta = count - last_count;

    /* Handle 16-bit overflow */
    if (delta > 16384) {
        delta -= 32768;
    } else if (delta < -16384) {
        delta += 32768;
    }

    total_position += delta;
    last_count = count;

    return total_position;
}

static void pcnt_reset_position(void)
{
    pcnt_counter_pause(PCNT_UNIT);
    pcnt_counter_clear(PCNT_UNIT);
    pcnt_counter_resume(PCNT_UNIT);
    total_position = 0;
    last_count = 0;
}

/* ============================================================================
 * SPI Initialization
 * ============================================================================ */

static void spi_init(void)
{
    spi_bus_config_t buscfg = {
        .miso_io_num = PIN_NUM_MISO,
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 32,
    };

    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = 8000000,
        .mode = 3,
        .spics_io_num = PIN_NUM_CS,
        .queue_size = 7,
    };

    ESP_ERROR_CHECK(spi_bus_initialize(VSPI_HOST, &buscfg, SPI_DMA_CH_AUTO));
    ESP_ERROR_CHECK(spi_bus_add_device(VSPI_HOST, &devcfg, &spi_handle));

    ESP_LOGI(TAG, "SPI initialized");
}

/* ============================================================================
 * MT6835 Initialization
 * ============================================================================ */

static void mt6835_init_encoder(void)
{
    ESP_LOGI(TAG, "Initializing MT6835...");

    /* Configure Z index GPIO */
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << PIN_ENCODER_Z),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&io_conf);

    /* Setup HAL */
    memset(&hal, 0, sizeof(mt6835_hal_t));
    hal.spi_transfer = esp32_spi_transfer;
    hal.gpio_read = esp32_gpio_read;
    hal.delay_ms = esp32_delay_ms;
    hal.delay_us = esp32_delay_us;
    hal.cs_pin = PIN_NUM_CS;
    hal.z_pin = PIN_ENCODER_Z;

    /* Get default configuration */
    mt6835_config_t config;
    mt6835_get_default_config(&config);
    config.mode = MT6835_MODE_MIXED;

    /* Configure incremental output */
    config.inc_config.resolution = MT6835_ABZ_1024PPR;
    config.inc_config.index_enabled = true;
    config.inc_config.invert_a = false;
    config.inc_config.invert_b = false;
    config.inc_config.invert_z = false;

    /* Initialize encoder */
    int ret = mt6835_init(&encoder, &hal, &config);
    if (ret != MT6835_OK) {
        ESP_LOGE(TAG, "Error initializing MT6835: %d", ret);
        return;
    }

    ESP_LOGI(TAG, "MT6835 configured:");
    ESP_LOGI(TAG, "  Resolution: %d PPR", config.inc_config.resolution);
    ESP_LOGI(TAG, "  Counts per rev: %d", config.inc_config.resolution * 4);
}

/* ============================================================================
 * Main Task
 * ============================================================================ */

static void mt6835_read_task(void *pvParameters)
{
    uint8_t last_z_state = 0;

    ESP_LOGI(TAG, "Starting position readings...");

    while (1) {
        /* Get current position */
        int64_t position = pcnt_get_position();

        /* Read Z index state */
        uint8_t z_state = 0;
        mt6835_incremental_read_pins(&encoder, NULL, NULL, &z_state);

        /* Convert position to angle */
        mt6835_angle_t angle;
        mt6835_incremental_position_to_angle((int32_t)position,
                                            MT6835_ABZ_1024PPR, &angle);

        /* Print position and angle */
        ESP_LOGI(TAG, "Pos: %lld | Angle: %.2f deg | Z: %d",
                position, angle.angle_deg, z_state);

        /* Detect Z index pulse */
        if (z_state && !last_z_state) {
            ESP_LOGI(TAG, "*** Index pulse detected! ***");
            // Optionally reset position on index
            // pcnt_reset_position();
        }
        last_z_state = z_state;

        vTaskDelay(pdMS_TO_TICKS(100));
    }
}

/* ============================================================================
 * Application Entry Point
 * ============================================================================ */

void app_main(void)
{
    ESP_LOGI(TAG, "MT6835 ESP32 Incremental Example");
    ESP_LOGI(TAG, "=================================");

    /* Initialize SPI for configuration */
    spi_init();

    /* Initialize PCNT for quadrature decoding */
    pcnt_init();

    /* Initialize MT6835 */
    mt6835_init_encoder();

    /* Create reading task */
    xTaskCreate(mt6835_read_task, "mt6835_read", 4096, NULL, 5, NULL);
}
