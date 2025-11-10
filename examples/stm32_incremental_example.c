/**
 * @file stm32_incremental_example.c
 * @brief MT6835 STM32 Incremental ABZ Example
 *
 * This example demonstrates how to use the MT6835 driver with STM32
 * reading incremental ABZ quadrature encoder signals using hardware timer
 * in encoder mode.
 *
 * Hardware Setup:
 * - Configure via SPI first to set ABZ resolution
 * - TIM2 CH1 (PA0) -> MT6835 A output
 * - TIM2 CH2 (PA1) -> MT6835 B output
 * - Any GPIO (PA2) -> MT6835 Z output
 *
 * STM32CubeMX Configuration:
 * - TIM2: Combined Channels as Encoder Mode
 * - Encoder Mode: TI1 and TI2
 * - Counter Period: 65535 (or 4 x PPR - 1)
 */

#include "main.h"
#include "mt6835.h"
#include <stdio.h>
#include <string.h>

/* External handles */
extern SPI_HandleTypeDef hspi1;
extern TIM_HandleTypeDef htim2;
extern UART_HandleTypeDef huart2;

/* MT6835 instance */
static mt6835_t encoder;
static mt6835_hal_t hal;

/* Pin definitions */
#define MT6835_CS_PORT      GPIOA
#define MT6835_CS_PIN       GPIO_PIN_4
#define MT6835_Z_PORT       GPIOA
#define MT6835_Z_PIN        GPIO_PIN_2

/* Position tracking */
static int32_t position_offset = 0;
static uint32_t last_timer_value = 0;
static int32_t total_position = 0;

/* ============================================================================
 * HAL Implementation for STM32
 * ============================================================================ */

int stm32_spi_transfer(mt6835_t *handle, const uint8_t *tx_data,
                       uint8_t *rx_data, uint16_t length)
{
    HAL_StatusTypeDef status;

    HAL_GPIO_WritePin(MT6835_CS_PORT, MT6835_CS_PIN, GPIO_PIN_RESET);
    status = HAL_SPI_TransmitReceive(&hspi1, (uint8_t*)tx_data, rx_data,
                                     length, HAL_MAX_DELAY);
    HAL_GPIO_WritePin(MT6835_CS_PORT, MT6835_CS_PIN, GPIO_PIN_SET);

    return (status == HAL_OK) ? 0 : -1;
}

uint8_t stm32_gpio_read(mt6835_t *handle, uint8_t pin)
{
    if (pin == MT6835_Z_PIN) {
        return HAL_GPIO_ReadPin(MT6835_Z_PORT, MT6835_Z_PIN);
    }
    return 0;
}

void stm32_delay_ms(uint32_t ms)
{
    HAL_Delay(ms);
}

void stm32_delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t cycles = (SystemCoreClock / 1000000) * us;
    while ((DWT->CYCCNT - start) < cycles) {
        __NOP();
    }
}

/* ============================================================================
 * Position Tracking with Overflow Handling
 * ============================================================================ */

int32_t MT6835_GetPosition(void)
{
    /* Read current timer value */
    uint32_t current_value = __HAL_TIM_GET_COUNTER(&htim2);

    /* Detect overflow/underflow */
    int32_t delta = (int32_t)current_value - (int32_t)last_timer_value;

    /* Handle 16-bit overflow */
    if (delta > 32768) {
        delta -= 65536;
    } else if (delta < -32768) {
        delta += 65536;
    }

    /* Update total position */
    total_position += delta;
    last_timer_value = current_value;

    return total_position;
}

void MT6835_ResetPosition(void)
{
    __HAL_TIM_SET_COUNTER(&htim2, 0);
    last_timer_value = 0;
    total_position = 0;
    position_offset = 0;
}

/* ============================================================================
 * MT6835 Initialization
 * ============================================================================ */

void MT6835_Incremental_Init(void)
{
    printf("MT6835 STM32 Incremental Example\r\n");
    printf("==================================\r\n");

    /* Enable DWT */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    /* Setup HAL */
    memset(&hal, 0, sizeof(mt6835_hal_t));
    hal.spi_transfer = stm32_spi_transfer;
    hal.gpio_read = stm32_gpio_read;
    hal.delay_ms = stm32_delay_ms;
    hal.delay_us = stm32_delay_us;
    hal.cs_pin = MT6835_CS_PIN;
    hal.z_pin = MT6835_Z_PIN;

    /* Get default configuration */
    mt6835_config_t config;
    mt6835_get_default_config(&config);
    config.mode = MT6835_MODE_MIXED;  /* Use SPI for config, ABZ for reading */

    /* Configure incremental output */
    config.inc_config.resolution = MT6835_ABZ_1024PPR;
    config.inc_config.index_enabled = true;
    config.inc_config.invert_a = false;
    config.inc_config.invert_b = false;
    config.inc_config.invert_z = false;

    /* Initialize encoder */
    int ret = mt6835_init(&encoder, &hal, &config);
    if (ret != MT6835_OK) {
        printf("Error initializing MT6835: %d\r\n", ret);
        Error_Handler();
    }

    /* Start encoder timer */
    HAL_TIM_Encoder_Start(&htim2, TIM_CHANNEL_ALL);

    /* Reset position */
    MT6835_ResetPosition();

    printf("Incremental mode configured:\r\n");
    printf("  Resolution: %d PPR\r\n", config.inc_config.resolution);
    printf("  Counts per rev: %d\r\n", config.inc_config.resolution * 4);
    printf("\r\nStarting position readings...\r\n");
}

/* ============================================================================
 * MT6835 Update
 * ============================================================================ */

void MT6835_Incremental_Update(void)
{
    /* Get current position */
    int32_t position = MT6835_GetPosition();

    /* Read Z index state */
    uint8_t z_state = 0;
    mt6835_incremental_read_pins(&encoder, NULL, NULL, &z_state);

    /* Convert position to angle */
    mt6835_angle_t angle;
    mt6835_incremental_position_to_angle(position, MT6835_ABZ_1024PPR, &angle);

    /* Print position and angle */
    printf("Position: %ld | Angle: %.2f deg | Z: %d\r\n",
           position, angle.angle_deg, z_state);

    /* Optional: Reset on Z index pulse */
    static uint8_t last_z_state = 0;
    if (z_state && !last_z_state) {
        printf("*** Index pulse detected! ***\r\n");
        // Optionally reset position here
        // MT6835_ResetPosition();
    }
    last_z_state = z_state;
}

/* ============================================================================
 * Example main() usage
 * ============================================================================ */

#ifdef EXAMPLE_MAIN

int main(void)
{
    /* HAL initialization */
    HAL_Init();
    SystemClock_Config();

    /* Initialize peripherals */
    MX_GPIO_Init();
    MX_SPI1_Init();
    MX_TIM2_Init();
    MX_USART2_UART_Init();

    /* Initialize MT6835 */
    MT6835_Incremental_Init();

    /* Main loop */
    while (1)
    {
        MT6835_Incremental_Update();
        HAL_Delay(100);
    }
}

#endif /* EXAMPLE_MAIN */
