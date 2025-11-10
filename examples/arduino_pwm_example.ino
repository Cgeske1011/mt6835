/**
 * @file arduino_pwm_example.ino
 * @brief MT6835 Arduino PWM Example
 *
 * This example demonstrates how to use the MT6835 driver with Arduino
 * reading angle data from the PWM output signal.
 *
 * Hardware Connections:
 * - MT6835 VCC     -> Arduino 3.3V/5V
 * - MT6835 GND     -> Arduino GND
 * - MT6835 PWM_OUT -> Arduino Pin 2 (INT0)
 *
 * Note: PWM mode requires precise timing. This example uses
 * input capture for accurate PWM duty cycle measurement.
 */

#include "mt6835.h"

/* Pin definitions */
#define MT6835_PWM_PIN  2  // Must be interrupt-capable pin

/* Global variables */
mt6835_t encoder;
mt6835_hal_t hal;

volatile uint32_t pwm_high_time = 0;
volatile uint32_t pwm_period = 0;
volatile uint32_t pwm_start_time = 0;
volatile bool pwm_data_ready = false;

/* ============================================================================
 * HAL Implementation for Arduino PWM Mode
 * ============================================================================ */

uint16_t arduino_pwm_read(mt6835_t *handle)
{
    /* Wait for new PWM data */
    uint32_t timeout = millis() + 100;
    while (!pwm_data_ready && millis() < timeout) {
        delay(1);
    }

    if (!pwm_data_ready) {
        return 0;
    }

    /* Calculate duty cycle */
    uint16_t duty = 0;
    if (pwm_period > 0) {
        duty = (uint16_t)((pwm_high_time * 4096UL) / pwm_period);
    }

    pwm_data_ready = false;

    return duty;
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
 * PWM Interrupt Handler
 * ============================================================================ */

void pwm_interrupt_handler()
{
    static bool high_level = false;
    uint32_t current_time = micros();

    if (digitalRead(MT6835_PWM_PIN) == HIGH) {
        /* Rising edge - start of high period */
        if (!high_level) {
            pwm_start_time = current_time;
            high_level = true;
        }
    } else {
        /* Falling edge - end of high period */
        if (high_level) {
            pwm_high_time = current_time - pwm_start_time;

            /* If we have a previous period, calculate full period */
            static uint32_t last_rising_edge = 0;
            if (last_rising_edge > 0) {
                pwm_period = pwm_start_time - last_rising_edge;
                pwm_data_ready = true;
            }
            last_rising_edge = pwm_start_time;

            high_level = false;
        }
    }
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
    Serial.println("MT6835 Arduino PWM Example");
    Serial.println("===========================");

    /* Setup PWM input pin */
    pinMode(MT6835_PWM_PIN, INPUT);
    attachInterrupt(digitalPinToInterrupt(MT6835_PWM_PIN),
                   pwm_interrupt_handler, CHANGE);

    /* Setup HAL */
    memset(&hal, 0, sizeof(mt6835_hal_t));
    hal.pwm_read = arduino_pwm_read;
    hal.delay_ms = arduino_delay_ms;
    hal.delay_us = arduino_delay_us;
    hal.pwm_pin = MT6835_PWM_PIN;

    /* Get default configuration */
    mt6835_config_t config;
    mt6835_get_default_config(&config);
    config.mode = MT6835_MODE_PWM;
    config.pwm_config.enabled = true;
    config.pwm_config.polarity = MT6835_PWM_ACTIVE_HIGH;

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

    Serial.println("\nStarting PWM angle readings...");
    Serial.println("Angle (deg)\tAngle (rad)\tDuty Cycle");
    Serial.println("--------------------------------------------");
}

void loop()
{
    mt6835_angle_t angle;

    /* Read angle from PWM */
    int ret = mt6835_pwm_read_angle(&encoder, &angle);

    if (ret == MT6835_OK && pwm_period > 0) {
        /* Calculate duty cycle percentage */
        float duty_percent = (float)pwm_high_time * 100.0f / (float)pwm_period;

        /* Print angle data */
        Serial.print(angle.angle_deg, 2);
        Serial.print("\t\t");
        Serial.print(angle.angle_rad, 4);
        Serial.print("\t\t");
        Serial.print(duty_percent, 2);
        Serial.println("%");
    } else if (ret != MT6835_OK) {
        Serial.print("Error reading PWM: ");
        Serial.println(ret);
    }

    delay(100);  // Update every 100ms
}
