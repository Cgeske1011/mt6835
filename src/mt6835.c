/**
 * @file mt6835.c
 * @brief MT6835 21-bit Magnetic Encoder Driver Implementation
 */

#include "mt6835.h"
#include <string.h>
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* ============================================================================
 * Private Helper Functions
 * ============================================================================ */

/**
 * @brief Validate device handle
 */
static inline bool is_handle_valid(const mt6835_t *handle)
{
    return (handle != NULL && handle->hal != NULL);
}

/**
 * @brief Validate angle value (21-bit)
 */
static inline bool is_angle_valid(uint32_t angle)
{
    return (angle <= MT6835_RESOLUTION_21BIT);
}

/* ============================================================================
 * Core API Implementation
 * ============================================================================ */

void mt6835_get_default_config(mt6835_config_t *config)
{
    if (config == NULL) {
        return;
    }

    memset(config, 0, sizeof(mt6835_config_t));

    /* Default to SPI mode */
    config->mode = MT6835_MODE_SPI;
    config->zero_offset = 0;
    config->auto_calibration = false;

    /* PWM defaults */
    config->pwm_config.pwm_freq_hz = 1000;
    config->pwm_config.polarity = MT6835_PWM_ACTIVE_HIGH;
    config->pwm_config.enabled = false;

    /* Incremental defaults */
    config->inc_config.resolution = MT6835_ABZ_1024PPR;
    config->inc_config.index_enabled = true;
    config->inc_config.invert_a = false;
    config->inc_config.invert_b = false;
    config->inc_config.invert_z = false;
}

int mt6835_init(mt6835_t *handle, mt6835_hal_t *hal, const mt6835_config_t *config)
{
    if (handle == NULL || hal == NULL || config == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Initialize handle */
    memset(handle, 0, sizeof(mt6835_t));
    handle->hal = hal;
    memcpy(&handle->config, config, sizeof(mt6835_config_t));

    /* Small delay for device power-up */
    if (hal->delay_ms) {
        hal->delay_ms(10);
    }

    /* Verify communication if SPI mode */
    if (config->mode == MT6835_MODE_SPI || config->mode == MT6835_MODE_MIXED) {
        mt6835_status_t status;
        int ret = mt6835_spi_read_status(handle, &status);
        if (ret != MT6835_OK) {
            return MT6835_ERR_COMM;
        }
    }

    /* Apply zero offset if configured */
    if (config->zero_offset != 0 &&
        (config->mode == MT6835_MODE_SPI || config->mode == MT6835_MODE_MIXED)) {
        int ret = mt6835_spi_set_zero(handle, config->zero_offset);
        if (ret != MT6835_OK) {
            return ret;
        }
    }

    /* Configure PWM if enabled */
    if (config->pwm_config.enabled) {
        int ret = mt6835_pwm_configure(handle, &config->pwm_config);
        if (ret != MT6835_OK) {
            return ret;
        }
    }

    /* Configure incremental if in that mode */
    if (config->mode == MT6835_MODE_INCREMENTAL || config->mode == MT6835_MODE_MIXED) {
        int ret = mt6835_incremental_configure(handle, &config->inc_config);
        if (ret != MT6835_OK) {
            return ret;
        }
    }

    return MT6835_OK;
}

int mt6835_deinit(mt6835_t *handle)
{
    if (!is_handle_valid(handle)) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Clear handle */
    memset(handle, 0, sizeof(mt6835_t));

    return MT6835_OK;
}

/* ============================================================================
 * SPI Interface Implementation
 * ============================================================================ */

int mt6835_spi_read_register(mt6835_t *handle, uint8_t reg_addr, uint8_t *value)
{
    if (!is_handle_valid(handle) || value == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    if (handle->hal->spi_transfer == NULL) {
        return MT6835_ERR_NOT_INITIALIZED;
    }

    uint8_t tx_data[2];
    uint8_t rx_data[2];

    /* Prepare read command */
    tx_data[0] = MT6835_CMD_READ | (reg_addr & 0x7F);
    tx_data[1] = 0x00;

    /* Perform SPI transfer */
    int ret = handle->hal->spi_transfer(handle, tx_data, rx_data, 2);
    if (ret != 0) {
        return MT6835_ERR_COMM;
    }

    *value = rx_data[1];

    return MT6835_OK;
}

int mt6835_spi_write_register(mt6835_t *handle, uint8_t reg_addr, uint8_t value)
{
    if (!is_handle_valid(handle)) {
        return MT6835_ERR_INVALID_PARAM;
    }

    if (handle->hal->spi_transfer == NULL) {
        return MT6835_ERR_NOT_INITIALIZED;
    }

    uint8_t tx_data[2];
    uint8_t rx_data[2];

    /* Prepare write command */
    tx_data[0] = MT6835_CMD_WRITE | (reg_addr & 0x7F);
    tx_data[1] = value;

    /* Perform SPI transfer */
    int ret = handle->hal->spi_transfer(handle, tx_data, rx_data, 2);
    if (ret != 0) {
        return MT6835_ERR_COMM;
    }

    return MT6835_OK;
}

int mt6835_spi_read_angle(mt6835_t *handle, mt6835_angle_t *angle)
{
    if (!is_handle_valid(handle) || angle == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    uint8_t data[3];
    int ret;

    /* Read angle data registers (21-bit across 3 bytes) */
    ret = mt6835_spi_read_register(handle, MT6835_REG_ANGLE_DATA_0, &data[0]);
    if (ret != MT6835_OK) return ret;

    ret = mt6835_spi_read_register(handle, MT6835_REG_ANGLE_DATA_1, &data[1]);
    if (ret != MT6835_OK) return ret;

    ret = mt6835_spi_read_register(handle, MT6835_REG_ANGLE_DATA_2, &data[2]);
    if (ret != MT6835_OK) return ret;

    /* Combine into 21-bit value */
    angle->raw_angle = ((uint32_t)data[2] << 16) |
                       ((uint32_t)data[1] << 8) |
                       ((uint32_t)data[0]);
    angle->raw_angle &= MT6835_RESOLUTION_21BIT;

    /* Convert to degrees and radians */
    angle->angle_deg = mt6835_raw_to_degrees(angle->raw_angle);
    angle->angle_rad = mt6835_raw_to_radians(angle->raw_angle);

    return MT6835_OK;
}

int mt6835_spi_read_status(mt6835_t *handle, mt6835_status_t *status)
{
    if (!is_handle_valid(handle) || status == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    uint8_t status_reg;
    int ret = mt6835_spi_read_register(handle, MT6835_REG_STATUS, &status_reg);
    if (ret != MT6835_OK) {
        return ret;
    }

    status->raw_status = status_reg;
    status->mag_field_high = (status_reg & MT6835_STATUS_MAG_HIGH) != 0;
    status->mag_field_low = (status_reg & MT6835_STATUS_MAG_LOW) != 0;
    status->error = (status_reg & MT6835_STATUS_ERROR) != 0;

    return MT6835_OK;
}

int mt6835_spi_set_zero(mt6835_t *handle, uint32_t zero_angle)
{
    if (!is_handle_valid(handle)) {
        return MT6835_ERR_INVALID_PARAM;
    }

    if (!is_angle_valid(zero_angle)) {
        return MT6835_ERR_INVALID_PARAM;
    }

    int ret;

    /* Write zero offset registers (21-bit across 3 bytes) */
    ret = mt6835_spi_write_register(handle, MT6835_REG_ZERO_OFFSET_0,
                                     (uint8_t)(zero_angle & 0xFF));
    if (ret != MT6835_OK) return ret;

    ret = mt6835_spi_write_register(handle, MT6835_REG_ZERO_OFFSET_1,
                                     (uint8_t)((zero_angle >> 8) & 0xFF));
    if (ret != MT6835_OK) return ret;

    ret = mt6835_spi_write_register(handle, MT6835_REG_ZERO_OFFSET_2,
                                     (uint8_t)((zero_angle >> 16) & 0x1F));
    if (ret != MT6835_OK) return ret;

    /* Update config */
    handle->config.zero_offset = zero_angle;

    return MT6835_OK;
}

/* ============================================================================
 * PWM Interface Implementation
 * ============================================================================ */

int mt6835_pwm_configure(mt6835_t *handle, const mt6835_pwm_config_t *config)
{
    if (!is_handle_valid(handle) || config == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Update configuration if SPI available */
    if (handle->hal->spi_transfer != NULL) {
        uint8_t pwm_reg = 0;

        if (config->enabled) {
            pwm_reg |= (1 << 0);  /* Enable PWM */
        }

        if (config->polarity == MT6835_PWM_ACTIVE_LOW) {
            pwm_reg |= (1 << 1);  /* Invert polarity */
        }

        int ret = mt6835_spi_write_register(handle, MT6835_REG_PWM_CONFIG, pwm_reg);
        if (ret != MT6835_OK) {
            return ret;
        }
    }

    /* Update handle config */
    memcpy(&handle->config.pwm_config, config, sizeof(mt6835_pwm_config_t));

    return MT6835_OK;
}

int mt6835_pwm_read_angle(mt6835_t *handle, mt6835_angle_t *angle)
{
    if (!is_handle_valid(handle) || angle == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    if (handle->hal->pwm_read == NULL) {
        return MT6835_ERR_NOT_INITIALIZED;
    }

    /* Read PWM duty cycle */
    uint16_t duty_cycle = handle->hal->pwm_read(handle);

    /* Decode to angle (assuming 12-bit PWM output, 4096 max) */
    return mt6835_pwm_decode_angle(duty_cycle, 4096, angle);
}

int mt6835_pwm_decode_angle(uint16_t duty_cycle, uint16_t max_duty, mt6835_angle_t *angle)
{
    if (angle == NULL || max_duty == 0) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Convert duty cycle to 21-bit raw angle */
    /* PWM duty cycle represents 12-bit angle, scale to 21-bit */
    uint32_t raw_12bit = (duty_cycle * 4096UL) / max_duty;
    if (raw_12bit > 4095) {
        raw_12bit = 4095;
    }

    /* Scale 12-bit to 21-bit */
    angle->raw_angle = (raw_12bit << 9);  /* Shift left 9 bits: 12+9=21 */
    angle->angle_deg = mt6835_raw_to_degrees(angle->raw_angle);
    angle->angle_rad = mt6835_raw_to_radians(angle->raw_angle);

    return MT6835_OK;
}

/* ============================================================================
 * Incremental Interface Implementation
 * ============================================================================ */

int mt6835_incremental_configure(mt6835_t *handle, const mt6835_incremental_config_t *config)
{
    if (!is_handle_valid(handle) || config == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Configure via SPI if available */
    if (handle->hal->spi_transfer != NULL) {
        uint8_t abz_config = 0;
        uint16_t resolution = (uint16_t)config->resolution;

        /* Set configuration bits */
        if (config->index_enabled) {
            abz_config |= (1 << 0);
        }
        if (config->invert_a) {
            abz_config |= (1 << 1);
        }
        if (config->invert_b) {
            abz_config |= (1 << 2);
        }
        if (config->invert_z) {
            abz_config |= (1 << 3);
        }

        int ret;
        ret = mt6835_spi_write_register(handle, MT6835_REG_ABZ_CONFIG_0, abz_config);
        if (ret != MT6835_OK) return ret;

        /* Write resolution */
        ret = mt6835_spi_write_register(handle, MT6835_REG_ABZ_CONFIG_1,
                                        (uint8_t)(resolution & 0xFF));
        if (ret != MT6835_OK) return ret;

        ret = mt6835_spi_write_register(handle, MT6835_REG_ABZ_CONFIG_2,
                                        (uint8_t)((resolution >> 8) & 0xFF));
        if (ret != MT6835_OK) return ret;
    }

    /* Update handle config */
    memcpy(&handle->config.inc_config, config, sizeof(mt6835_incremental_config_t));

    return MT6835_OK;
}

int mt6835_incremental_read_pins(mt6835_t *handle, uint8_t *a_state,
                                  uint8_t *b_state, uint8_t *z_state)
{
    if (!is_handle_valid(handle)) {
        return MT6835_ERR_INVALID_PARAM;
    }

    if (handle->hal->gpio_read == NULL) {
        return MT6835_ERR_NOT_INITIALIZED;
    }

    if (a_state != NULL) {
        *a_state = handle->hal->gpio_read(handle, handle->hal->a_pin);
    }
    if (b_state != NULL) {
        *b_state = handle->hal->gpio_read(handle, handle->hal->b_pin);
    }
    if (z_state != NULL) {
        *z_state = handle->hal->gpio_read(handle, handle->hal->z_pin);
    }

    return MT6835_OK;
}

int mt6835_incremental_read_position(mt6835_t *handle, int32_t *position)
{
    if (!is_handle_valid(handle) || position == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Note: This requires external quadrature decoder/counter
     * This is a placeholder - implementation depends on platform */
    *position = 0;

    return MT6835_ERR_NOT_INITIALIZED;  /* User must implement counter */
}

int mt6835_incremental_position_to_angle(int32_t position,
                                         mt6835_abz_resolution_t resolution,
                                         mt6835_angle_t *angle)
{
    if (angle == NULL) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Calculate angle from position */
    /* Position is in quadrature counts (4x PPR) */
    int32_t counts_per_rev = (int32_t)resolution * 4;

    /* Normalize position to 0 - counts_per_rev */
    int32_t normalized_pos = position % counts_per_rev;
    if (normalized_pos < 0) {
        normalized_pos += counts_per_rev;
    }

    /* Convert to raw angle (21-bit) */
    angle->raw_angle = ((uint32_t)normalized_pos * MT6835_RESOLUTION_21BIT) / counts_per_rev;
    angle->angle_deg = mt6835_raw_to_degrees(angle->raw_angle);
    angle->angle_rad = mt6835_raw_to_radians(angle->raw_angle);

    return MT6835_OK;
}

/* ============================================================================
 * Utility Functions
 * ============================================================================ */

float mt6835_raw_to_degrees(uint32_t raw_angle)
{
    /* 21-bit resolution: 0 to 2097151 maps to 0 to 360 degrees */
    return (float)raw_angle * 360.0f / (float)(MT6835_RESOLUTION_21BIT + 1);
}

float mt6835_raw_to_radians(uint32_t raw_angle)
{
    /* 21-bit resolution: 0 to 2097151 maps to 0 to 2π radians */
    return (float)raw_angle * 2.0f * M_PI / (float)(MT6835_RESOLUTION_21BIT + 1);
}

uint32_t mt6835_degrees_to_raw(float degrees)
{
    /* Normalize to 0-360 */
    while (degrees < 0.0f) degrees += 360.0f;
    while (degrees >= 360.0f) degrees -= 360.0f;

    uint32_t raw = (uint32_t)(degrees * (float)(MT6835_RESOLUTION_21BIT + 1) / 360.0f);
    if (raw > MT6835_RESOLUTION_21BIT) {
        raw = MT6835_RESOLUTION_21BIT;
    }

    return raw;
}

uint32_t mt6835_radians_to_raw(float radians)
{
    /* Normalize to 0-2π */
    while (radians < 0.0f) radians += 2.0f * M_PI;
    while (radians >= 2.0f * M_PI) radians -= 2.0f * M_PI;

    uint32_t raw = (uint32_t)(radians * (float)(MT6835_RESOLUTION_21BIT + 1) / (2.0f * M_PI));
    if (raw > MT6835_RESOLUTION_21BIT) {
        raw = MT6835_RESOLUTION_21BIT;
    }

    return raw;
}

int mt6835_self_test(mt6835_t *handle)
{
    if (!is_handle_valid(handle)) {
        return MT6835_ERR_INVALID_PARAM;
    }

    /* Only works in SPI mode */
    if (handle->config.mode != MT6835_MODE_SPI &&
        handle->config.mode != MT6835_MODE_MIXED) {
        return MT6835_ERR_NOT_INITIALIZED;
    }

    /* Read status */
    mt6835_status_t status;
    int ret = mt6835_spi_read_status(handle, &status);
    if (ret != MT6835_OK) {
        return ret;
    }

    /* Check for errors */
    if (status.mag_field_high || status.mag_field_low) {
        return MT6835_ERR_MAG_FIELD;
    }

    if (status.error) {
        return MT6835_ERR_COMM;
    }

    /* Read angle to verify communication */
    mt6835_angle_t angle;
    ret = mt6835_spi_read_angle(handle, &angle);
    if (ret != MT6835_OK) {
        return ret;
    }

    return MT6835_OK;
}
