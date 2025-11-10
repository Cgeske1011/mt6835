/**
 * @file esp32_spi_example.c
 * @brief MT6835 ESP32 SPI Example using ESP-IDF
 *
 * This example demonstrates how to use the MT6835 driver with ESP32
 * using ESP-IDF framework and SPI interface.
 *
 * Hardware Connections:
 * - MT6835 VCC  -> ESP32 3.3V
 * - MT6835 GND  -> ESP32 GND
 * - MT6835 SCLK -> GPIO 18 (VSPI SCK)
 * - MT6835 MISO -> GPIO 19 (VSPI MISO)
 * - MT6835 MOSI -> GPIO 23 (VSPI MOSI)
 * - MT6835 CS   -> GPIO 5
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/spi_master.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "mt6835.h"

/* Pin definitions */
#define PIN_NUM_MISO    19
#define PIN_NUM_MOSI    23
#define PIN_NUM_CLK     18
#define PIN_NUM_CS      5

/* SPI configuration */
#define SPI_CLOCK_HZ    8000000  // 8 MHz (max 16MHz for MT6835)

static const char *TAG = "MT6835_SPI";

/* SPI device handle */
static spi_device_handle_t spi_handle;

/* MT6835 instance */
static mt6835_t encoder;
static mt6835_hal_t hal;

/* ============================================================================
 * HAL Implementation for ESP32
 * ============================================================================ */

int esp32_spi_transfer(mt6835_t *handle, const uint8_t *tx_data,
                       uint8_t *rx_data, uint16_t length)
{
    esp_err_t ret;
    spi_transaction_t t;

    memset(&t, 0, sizeof(t));
    t.length = length * 8;  // Length in bits
    t.tx_buffer = tx_data;
    t.rx_buffer = rx_data;

    ret = spi_device_transmit(spi_handle, &t);

    return (ret == ESP_OK) ? 0 : -1;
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
 * SPI Initialization
 * ============================================================================ */

static void spi_init(void)
{
    esp_err_t ret;

    /* SPI bus configuration */
    spi_bus_config_t buscfg = {
        .miso_io_num = PIN_NUM_MISO,
        .mosi_io_num = PIN_NUM_MOSI,
        .sclk_io_num = PIN_NUM_CLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 32,
    };

    /* SPI device configuration */
    spi_device_interface_config_t devcfg = {
        .clock_speed_hz = SPI_CLOCK_HZ,
        .mode = 3,  // SPI mode 3 (CPOL=1, CPHA=1)
        .spics_io_num = PIN_NUM_CS,
        .queue_size = 7,
        .flags = 0,
        .pre_cb = NULL,
    };

    /* Initialize the SPI bus */
    ret = spi_bus_initialize(VSPI_HOST, &buscfg, SPI_DMA_CH_AUTO);
    ESP_ERROR_CHECK(ret);

    /* Attach the MT6835 to the SPI bus */
    ret = spi_bus_add_device(VSPI_HOST, &devcfg, &spi_handle);
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "SPI initialized successfully");
}

/* ============================================================================
 * MT6835 Initialization
 * ============================================================================ */

static void mt6835_init_encoder(void)
{
    ESP_LOGI(TAG, "Initializing MT6835...");

    /* Setup HAL */
    memset(&hal, 0, sizeof(mt6835_hal_t));
    hal.spi_transfer = esp32_spi_transfer;
    hal.delay_ms = esp32_delay_ms;
    hal.delay_us = esp32_delay_us;
    hal.cs_pin = PIN_NUM_CS;

    /* Get default configuration */
    mt6835_config_t config;
    mt6835_get_default_config(&config);
    config.mode = MT6835_MODE_SPI;

    /* Initialize encoder */
    int ret = mt6835_init(&encoder, &hal, &config);
    if (ret != MT6835_OK) {
        ESP_LOGE(TAG, "Error initializing MT6835: %d", ret);
        return;
    }

    /* Perform self-test */
    ret = mt6835_self_test(&encoder);
    if (ret != MT6835_OK) {
        ESP_LOGE(TAG, "Self-test failed: %d", ret);
    } else {
        ESP_LOGI(TAG, "Self-test passed!");
    }

    /* Read and print status */
    mt6835_status_t status;
    ret = mt6835_spi_read_status(&encoder, &status);
    if (ret == MT6835_OK) {
        ESP_LOGI(TAG, "Status:");
        ESP_LOGI(TAG, "  Mag field high: %s", status.mag_field_high ? "YES" : "NO");
        ESP_LOGI(TAG, "  Mag field low: %s", status.mag_field_low ? "YES" : "NO");
        ESP_LOGI(TAG, "  Error: %s", status.error ? "YES" : "NO");
    }

    ESP_LOGI(TAG, "MT6835 initialized successfully");
}

/* ============================================================================
 * Main Task
 * ============================================================================ */

static void mt6835_read_task(void *pvParameters)
{
    mt6835_angle_t angle;

    ESP_LOGI(TAG, "Starting angle readings...");

    while (1) {
        /* Read angle */
        int ret = mt6835_spi_read_angle(&encoder, &angle);

        if (ret == MT6835_OK) {
            /* Print angle data */
            ESP_LOGI(TAG, "Angle: %.2f deg (%.4f rad) | Raw: %lu",
                    angle.angle_deg, angle.angle_rad, angle.raw_angle);
        } else {
            ESP_LOGE(TAG, "Error reading angle: %d", ret);
        }

        vTaskDelay(pdMS_TO_TICKS(100));  // Read every 100ms
    }
}

/* ============================================================================
 * Application Entry Point
 * ============================================================================ */

void app_main(void)
{
    ESP_LOGI(TAG, "MT6835 ESP32 SPI Example");
    ESP_LOGI(TAG, "========================");

    /* Initialize SPI */
    spi_init();

    /* Initialize MT6835 */
    mt6835_init_encoder();

    /* Create reading task */
    xTaskCreate(mt6835_read_task, "mt6835_read", 4096, NULL, 5, NULL);
}
