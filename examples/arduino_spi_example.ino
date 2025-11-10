/**
 * @file arduino_spi_example.ino
 * @brief MT6835 Arduino SPI Example
 *
 * This example demonstrates how to use the MT6835 driver with Arduino
 * using the SPI interface to read absolute angle position.
 *
 * Hardware Connections:
 * - MT6835 VCC  -> Arduino 3.3V/5V
 * - MT6835 GND  -> Arduino GND
 * - MT6835 SCLK -> Arduino SCK (Pin 13 on Uno)
 * - MT6835 MISO -> Arduino MISO (Pin 12 on Uno)
 * - MT6835 MOSI -> Arduino MOSI (Pin 11 on Uno)
 * - MT6835 CS   -> Arduino Pin 10
 */

#include <SPI.h>
#include "mt6835.h"

/* Pin definitions */
#define MT6835_CS_PIN   10

/* Global variables */
mt6835_t encoder;
mt6835_hal_t hal;

/* ============================================================================
 * HAL Implementation for Arduino
 * ============================================================================ */

int arduino_spi_transfer(mt6835_t *handle, const uint8_t *tx_data,
                        uint8_t *rx_data, uint16_t length)
{
    digitalWrite(MT6835_CS_PIN, LOW);

    for (uint16_t i = 0; i < length; i++) {
        rx_data[i] = SPI.transfer(tx_data[i]);
    }

    digitalWrite(MT6835_CS_PIN, HIGH);

    return 0;
}

void arduino_delay_ms(uint32_t ms)
{
    delay(ms);
}

void arduino_delay_us(uint32_t us)
{
    delayMicroseconds(us);
}

/* ============================================================================
 * Setup and Main Loop
 * ============================================================================ */

void setup()
{
    /* Initialize serial */
    Serial.begin(115200);
    while (!Serial) {
        ; // Wait for serial port to connect
    }
    Serial.println("MT6835 Arduino SPI Example");
    Serial.println("===========================");

    /* Initialize SPI */
    pinMode(MT6835_CS_PIN, OUTPUT);
    digitalWrite(MT6835_CS_PIN, HIGH);

    SPI.begin();
    SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE3));

    /* Setup HAL */
    memset(&hal, 0, sizeof(mt6835_hal_t));
    hal.spi_transfer = arduino_spi_transfer;
    hal.delay_ms = arduino_delay_ms;
    hal.delay_us = arduino_delay_us;
    hal.cs_pin = MT6835_CS_PIN;

    /* Get default configuration */
    mt6835_config_t config;
    mt6835_get_default_config(&config);
    config.mode = MT6835_MODE_SPI;

    /* Initialize encoder */
    int ret = mt6835_init(&encoder, &hal, &config);
    if (ret != MT6835_OK) {
        Serial.print("Error initializing MT6835: ");
        Serial.println(ret);
        while (1) {
            digitalWrite(LED_BUILTIN, !digitalRead(LED_BUILTIN));
            delay(100);
        }
    }

    /* Perform self-test */
    ret = mt6835_self_test(&encoder);
    if (ret != MT6835_OK) {
        Serial.print("Self-test failed: ");
        Serial.println(ret);
    } else {
        Serial.println("Self-test passed!");
    }

    /* Read and print status */
    mt6835_status_t status;
    ret = mt6835_spi_read_status(&encoder, &status);
    if (ret == MT6835_OK) {
        Serial.println("\nStatus:");
        Serial.print("  Mag field high: ");
        Serial.println(status.mag_field_high ? "YES" : "NO");
        Serial.print("  Mag field low: ");
        Serial.println(status.mag_field_low ? "YES" : "NO");
        Serial.print("  Error: ");
        Serial.println(status.error ? "YES" : "NO");
    }

    Serial.println("\nStarting angle readings...");
    Serial.println("Angle (deg)\tAngle (rad)\tRaw Value");
    Serial.println("--------------------------------------------");
}

void loop()
{
    mt6835_angle_t angle;

    /* Read angle */
    int ret = mt6835_spi_read_angle(&encoder, &angle);

    if (ret == MT6835_OK) {
        /* Print angle data */
        Serial.print(angle.angle_deg, 2);
        Serial.print("\t\t");
        Serial.print(angle.angle_rad, 4);
        Serial.print("\t\t");
        Serial.println(angle.raw_angle);
    } else {
        Serial.print("Error reading angle: ");
        Serial.println(ret);
    }

    delay(100);  // Update every 100ms
}
