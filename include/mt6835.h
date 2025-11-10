/**
 * @file mt6835.h
 * @brief MT6835 21-bit Magnetic Encoder Driver
 *
 * Portable driver for MT6835 magnetic encoder supporting:
 * - SPI interface (Mode 3, up to 16MHz)
 * - PWM output (12-bit)
 * - Incremental ABZ output (1-16,384 PPR)
 *
 * @author MT6835 Driver
 * @version 1.0.0
 */

#ifndef MT6835_H
#define MT6835_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * MT6835 Register Definitions
 * ============================================================================ */

/* Read-only registers */
#define MT6835_REG_ANGLE_DATA_0         0x03    /**< Angle data [7:0] */
#define MT6835_REG_ANGLE_DATA_1         0x04    /**< Angle data [15:8] */
#define MT6835_REG_ANGLE_DATA_2         0x05    /**< Angle data [20:16] */
#define MT6835_REG_STATUS               0x06    /**< Status register */

/* Configuration registers */
#define MT6835_REG_ABZ_CONFIG_0         0x0A    /**< ABZ configuration */
#define MT6835_REG_ABZ_CONFIG_1         0x0B    /**< ABZ resolution [7:0] */
#define MT6835_REG_ABZ_CONFIG_2         0x0C    /**< ABZ resolution [15:8] */
#define MT6835_REG_PWM_CONFIG           0x0D    /**< PWM configuration */
#define MT6835_REG_UVW_CONFIG           0x0E    /**< UVW configuration */
#define MT6835_REG_CALIB_CONFIG         0x0F    /**< Calibration config */

/* EEPROM registers */
#define MT6835_REG_EEPROM_CTRL          0x20    /**< EEPROM control */
#define MT6835_REG_ZERO_OFFSET_0        0x30    /**< Zero offset [7:0] */
#define MT6835_REG_ZERO_OFFSET_1        0x31    /**< Zero offset [15:8] */
#define MT6835_REG_ZERO_OFFSET_2        0x32    /**< Zero offset [20:16] */

/* SPI command codes */
#define MT6835_CMD_READ                 0x00    /**< Read register */
#define MT6835_CMD_WRITE                0x80    /**< Write register */

/* Status register bits */
#define MT6835_STATUS_MAG_HIGH          (1 << 0)    /**< Magnetic field too high */
#define MT6835_STATUS_MAG_LOW           (1 << 1)    /**< Magnetic field too low */
#define MT6835_STATUS_ERROR             (1 << 2)    /**< General error flag */

/* Configuration constants */
#define MT6835_RESOLUTION_21BIT         0x1FFFFF    /**< 21-bit resolution mask */
#define MT6835_MAX_SPI_FREQ_HZ          16000000    /**< Max SPI frequency: 16MHz */
#define MT6835_MAX_RPM                  120000      /**< Max rotation speed: 120k RPM */
#define MT6835_PWM_FRAME_PERIODS        4119        /**< PWM frame clock periods */

/* ============================================================================
 * Data Types
 * ============================================================================ */

/**
 * @brief MT6835 interface mode
 */
typedef enum {
    MT6835_MODE_SPI         = 0,    /**< SPI interface mode */
    MT6835_MODE_PWM         = 1,    /**< PWM output mode */
    MT6835_MODE_INCREMENTAL = 2,    /**< Incremental ABZ mode */
    MT6835_MODE_MIXED       = 3     /**< Mixed mode (SPI + others) */
} mt6835_mode_t;

/**
 * @brief MT6835 PWM polarity
 */
typedef enum {
    MT6835_PWM_ACTIVE_HIGH = 0,
    MT6835_PWM_ACTIVE_LOW  = 1
} mt6835_pwm_polarity_t;

/**
 * @brief MT6835 ABZ resolution (pulses per revolution)
 */
typedef enum {
    MT6835_ABZ_1PPR      = 1,
    MT6835_ABZ_128PPR    = 128,
    MT6835_ABZ_256PPR    = 256,
    MT6835_ABZ_512PPR    = 512,
    MT6835_ABZ_1024PPR   = 1024,
    MT6835_ABZ_2048PPR   = 2048,
    MT6835_ABZ_4096PPR   = 4096,
    MT6835_ABZ_8192PPR   = 8192,
    MT6835_ABZ_16384PPR  = 16384
} mt6835_abz_resolution_t;

/**
 * @brief MT6835 status structure
 */
typedef struct {
    bool mag_field_high;    /**< Magnetic field too high */
    bool mag_field_low;     /**< Magnetic field too low */
    bool error;             /**< General error flag */
    uint8_t raw_status;     /**< Raw status register value */
} mt6835_status_t;

/**
 * @brief MT6835 angle data structure
 */
typedef struct {
    uint32_t raw_angle;     /**< Raw 21-bit angle value (0-2097151) */
    float angle_deg;        /**< Angle in degrees (0-360) */
    float angle_rad;        /**< Angle in radians (0-2π) */
} mt6835_angle_t;

/**
 * @brief MT6835 PWM configuration
 */
typedef struct {
    uint32_t pwm_freq_hz;               /**< PWM carrier frequency */
    mt6835_pwm_polarity_t polarity;     /**< PWM polarity */
    bool enabled;                       /**< PWM output enabled */
} mt6835_pwm_config_t;

/**
 * @brief MT6835 incremental configuration
 */
typedef struct {
    mt6835_abz_resolution_t resolution; /**< ABZ pulses per revolution */
    bool index_enabled;                 /**< Z index pulse enabled */
    bool invert_a;                      /**< Invert A channel */
    bool invert_b;                      /**< Invert B channel */
    bool invert_z;                      /**< Invert Z channel */
} mt6835_incremental_config_t;

/**
 * @brief MT6835 configuration structure
 */
typedef struct {
    mt6835_mode_t mode;                         /**< Operating mode */
    uint32_t zero_offset;                       /**< Zero position offset (21-bit) */
    mt6835_pwm_config_t pwm_config;            /**< PWM configuration */
    mt6835_incremental_config_t inc_config;    /**< Incremental configuration */
    bool auto_calibration;                      /**< Enable auto-calibration */
} mt6835_config_t;

/**
 * @brief Forward declaration of HAL structure
 */
typedef struct mt6835_hal mt6835_hal_t;

/**
 * @brief MT6835 device handle
 */
typedef struct {
    mt6835_hal_t *hal;          /**< Hardware abstraction layer */
    mt6835_config_t config;     /**< Device configuration */
    void *user_data;            /**< User-defined data pointer */
} mt6835_t;

/* ============================================================================
 * Hardware Abstraction Layer (HAL) Interface
 * ============================================================================ */

/**
 * @brief SPI transfer function pointer
 * @param handle Device handle
 * @param tx_data Data to transmit
 * @param rx_data Buffer for received data
 * @param length Number of bytes to transfer
 * @return 0 on success, negative error code on failure
 */
typedef int (*mt6835_spi_transfer_fn)(mt6835_t *handle, const uint8_t *tx_data,
                                      uint8_t *rx_data, uint16_t length);

/**
 * @brief GPIO read function pointer
 * @param handle Device handle
 * @param pin Pin identifier
 * @return Pin state (0 or 1)
 */
typedef uint8_t (*mt6835_gpio_read_fn)(mt6835_t *handle, uint8_t pin);

/**
 * @brief GPIO write function pointer
 * @param handle Device handle
 * @param pin Pin identifier
 * @param state Pin state to write (0 or 1)
 */
typedef void (*mt6835_gpio_write_fn)(mt6835_t *handle, uint8_t pin, uint8_t state);

/**
 * @brief PWM read function pointer (reads duty cycle)
 * @param handle Device handle
 * @return PWM duty cycle (0-65535)
 */
typedef uint16_t (*mt6835_pwm_read_fn)(mt6835_t *handle);

/**
 * @brief Delay function pointer
 * @param ms Milliseconds to delay
 */
typedef void (*mt6835_delay_ms_fn)(uint32_t ms);

/**
 * @brief Delay function pointer (microseconds)
 * @param us Microseconds to delay
 */
typedef void (*mt6835_delay_us_fn)(uint32_t us);

/**
 * @brief Hardware abstraction layer structure
 */
struct mt6835_hal {
    /* SPI interface */
    mt6835_spi_transfer_fn spi_transfer;

    /* GPIO interface (for incremental/PWM modes) */
    mt6835_gpio_read_fn gpio_read;
    mt6835_gpio_write_fn gpio_write;

    /* PWM input capture (for PWM mode) */
    mt6835_pwm_read_fn pwm_read;

    /* Delay functions */
    mt6835_delay_ms_fn delay_ms;
    mt6835_delay_us_fn delay_us;

    /* Pin definitions (platform-specific) */
    uint8_t cs_pin;
    uint8_t pwm_pin;
    uint8_t a_pin;
    uint8_t b_pin;
    uint8_t z_pin;
};

/* ============================================================================
 * Core API Functions
 * ============================================================================ */

/**
 * @brief Initialize MT6835 device
 * @param handle Device handle pointer
 * @param hal Hardware abstraction layer
 * @param config Configuration structure
 * @return 0 on success, negative error code on failure
 */
int mt6835_init(mt6835_t *handle, mt6835_hal_t *hal, const mt6835_config_t *config);

/**
 * @brief Deinitialize MT6835 device
 * @param handle Device handle
 * @return 0 on success, negative error code on failure
 */
int mt6835_deinit(mt6835_t *handle);

/**
 * @brief Get default configuration
 * @param config Configuration structure to fill
 */
void mt6835_get_default_config(mt6835_config_t *config);

/* ============================================================================
 * SPI Interface Functions
 * ============================================================================ */

/**
 * @brief Read angle via SPI
 * @param handle Device handle
 * @param angle Pointer to angle structure
 * @return 0 on success, negative error code on failure
 */
int mt6835_spi_read_angle(mt6835_t *handle, mt6835_angle_t *angle);

/**
 * @brief Read status via SPI
 * @param handle Device handle
 * @param status Pointer to status structure
 * @return 0 on success, negative error code on failure
 */
int mt6835_spi_read_status(mt6835_t *handle, mt6835_status_t *status);

/**
 * @brief Read register via SPI
 * @param handle Device handle
 * @param reg_addr Register address
 * @param value Pointer to store read value
 * @return 0 on success, negative error code on failure
 */
int mt6835_spi_read_register(mt6835_t *handle, uint8_t reg_addr, uint8_t *value);

/**
 * @brief Write register via SPI
 * @param handle Device handle
 * @param reg_addr Register address
 * @param value Value to write
 * @return 0 on success, negative error code on failure
 */
int mt6835_spi_write_register(mt6835_t *handle, uint8_t reg_addr, uint8_t value);

/**
 * @brief Set zero position via SPI
 * @param handle Device handle
 * @param zero_angle Zero position (21-bit)
 * @return 0 on success, negative error code on failure
 */
int mt6835_spi_set_zero(mt6835_t *handle, uint32_t zero_angle);

/* ============================================================================
 * PWM Interface Functions
 * ============================================================================ */

/**
 * @brief Configure PWM output
 * @param handle Device handle
 * @param config PWM configuration
 * @return 0 on success, negative error code on failure
 */
int mt6835_pwm_configure(mt6835_t *handle, const mt6835_pwm_config_t *config);

/**
 * @brief Read angle from PWM signal
 * @param handle Device handle
 * @param angle Pointer to angle structure
 * @return 0 on success, negative error code on failure
 */
int mt6835_pwm_read_angle(mt6835_t *handle, mt6835_angle_t *angle);

/**
 * @brief Decode PWM duty cycle to angle
 * @param duty_cycle PWM duty cycle (0-65535 for 16-bit, or raw capture value)
 * @param max_duty Maximum duty cycle value
 * @param angle Pointer to angle structure
 * @return 0 on success, negative error code on failure
 */
int mt6835_pwm_decode_angle(uint16_t duty_cycle, uint16_t max_duty, mt6835_angle_t *angle);

/* ============================================================================
 * Incremental Interface Functions
 * ============================================================================ */

/**
 * @brief Configure incremental ABZ output
 * @param handle Device handle
 * @param config Incremental configuration
 * @return 0 on success, negative error code on failure
 */
int mt6835_incremental_configure(mt6835_t *handle, const mt6835_incremental_config_t *config);

/**
 * @brief Read current position from incremental counter
 * @param handle Device handle
 * @param position Pointer to store position (in counts)
 * @return 0 on success, negative error code on failure
 */
int mt6835_incremental_read_position(mt6835_t *handle, int32_t *position);

/**
 * @brief Convert incremental position to angle
 * @param position Position in counts
 * @param resolution ABZ resolution (PPR)
 * @param angle Pointer to angle structure
 * @return 0 on success, negative error code on failure
 */
int mt6835_incremental_position_to_angle(int32_t position,
                                         mt6835_abz_resolution_t resolution,
                                         mt6835_angle_t *angle);

/**
 * @brief Read ABZ pin states directly
 * @param handle Device handle
 * @param a_state Pointer to store A channel state
 * @param b_state Pointer to store B channel state
 * @param z_state Pointer to store Z channel state
 * @return 0 on success, negative error code on failure
 */
int mt6835_incremental_read_pins(mt6835_t *handle, uint8_t *a_state,
                                  uint8_t *b_state, uint8_t *z_state);

/* ============================================================================
 * Utility Functions
 * ============================================================================ */

/**
 * @brief Convert raw angle value to degrees
 * @param raw_angle Raw 21-bit angle value
 * @return Angle in degrees (0-360)
 */
float mt6835_raw_to_degrees(uint32_t raw_angle);

/**
 * @brief Convert raw angle value to radians
 * @param raw_angle Raw 21-bit angle value
 * @return Angle in radians (0-2π)
 */
float mt6835_raw_to_radians(uint32_t raw_angle);

/**
 * @brief Convert degrees to raw angle value
 * @param degrees Angle in degrees
 * @return Raw 21-bit angle value
 */
uint32_t mt6835_degrees_to_raw(float degrees);

/**
 * @brief Convert radians to raw angle value
 * @param radians Angle in radians
 * @return Raw 21-bit angle value
 */
uint32_t mt6835_radians_to_raw(float radians);

/**
 * @brief Perform self-test
 * @param handle Device handle
 * @return 0 on success, negative error code on failure
 */
int mt6835_self_test(mt6835_t *handle);

/* Error codes */
#define MT6835_OK                   0
#define MT6835_ERR_INVALID_PARAM    -1
#define MT6835_ERR_COMM             -2
#define MT6835_ERR_TIMEOUT          -3
#define MT6835_ERR_NOT_INITIALIZED  -4
#define MT6835_ERR_MAG_FIELD        -5
#define MT6835_ERR_CALIBRATION      -6

#ifdef __cplusplus
}
#endif

#endif /* MT6835_H */
