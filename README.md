# MT6835 Magnetic Encoder Driver

A portable, cross-platform driver for the **MT6835 21-bit magnetic encoder** with support for SPI, PWM, and incremental ABZ interfaces.

## Features

- ✅ **21-bit absolute position** (0-360° with 0.00017° resolution)
- ✅ **Multiple interface support**: SPI, PWM output, and incremental ABZ
- ✅ **Portable design** with Hardware Abstraction Layer (HAL)
- ✅ **Cross-platform compatibility**: Arduino, STM32, ESP32, and more
- ✅ **Easy integration** with clear API and examples
- ✅ **High performance**: SPI up to 16MHz, max 120,000 RPM
- ✅ **Comprehensive examples** for each platform and interface

## MT6835 Specifications

| Feature | Specification |
|---------|--------------|
| Resolution | 21-bit (2,097,152 counts per revolution) |
| Accuracy | ±0.07° after calibration |
| Max Speed | 120,000 RPM |
| Temperature Range | -40°C to 125°C |
| Output Delay | < 10 μs |
| SPI Interface | Mode 3 (CPOL=1, CPHA=1), up to 16MHz |
| PWM Output | 12-bit, 4119 clock periods per frame |
| Incremental Output | 1-16,384 PPR (configurable) |

## Directory Structure

```
mt6835/
├── include/
│   └── mt6835.h              # Main driver header
├── src/
│   └── mt6835.c              # Driver implementation
├── examples/
│   ├── arduino_spi_example.ino
│   ├── arduino_pwm_example.ino
│   ├── stm32_spi_example.c
│   ├── stm32_incremental_example.c
│   ├── esp32_spi_example.c
│   └── esp32_incremental_example.c
├── README.md
├── LICENSE
└── Makefile
```

## Quick Start

### 1. Hardware Connection

#### SPI Mode (Most Common)
```
MT6835 Pin    ->    MCU Pin
---------------------------------
VCC           ->    3.3V (or 5V)
GND           ->    GND
SCLK          ->    SPI SCK
MISO          ->    SPI MISO
MOSI          ->    SPI MOSI
CS            ->    Any GPIO (CS pin)
```

#### PWM Mode
```
MT6835 Pin    ->    MCU Pin
---------------------------------
VCC           ->    3.3V (or 5V)
GND           ->    GND
PWM_OUT       ->    Timer input / PWM capture pin
```

#### Incremental Mode (ABZ)
```
MT6835 Pin    ->    MCU Pin
---------------------------------
VCC           ->    3.3V (or 5V)
GND           ->    GND
A             ->    Encoder A input
B             ->    Encoder B input
Z             ->    Index pulse input
```

### 2. Software Integration

#### Arduino Example (SPI Mode)

```cpp
#include <SPI.h>
#include "mt6835.h"

#define CS_PIN 10

mt6835_t encoder;
mt6835_hal_t hal;

// HAL SPI transfer function
int arduino_spi_transfer(mt6835_t *handle, const uint8_t *tx_data,
                        uint8_t *rx_data, uint16_t length)
{
    digitalWrite(CS_PIN, LOW);
    for (uint16_t i = 0; i < length; i++) {
        rx_data[i] = SPI.transfer(tx_data[i]);
    }
    digitalWrite(CS_PIN, HIGH);
    return 0;
}

void setup() {
    SPI.begin();
    SPI.beginTransaction(SPISettings(8000000, MSBFIRST, SPI_MODE3));
    pinMode(CS_PIN, OUTPUT);
    digitalWrite(CS_PIN, HIGH);

    // Setup HAL
    hal.spi_transfer = arduino_spi_transfer;
    hal.delay_ms = delay;
    hal.cs_pin = CS_PIN;

    // Initialize encoder
    mt6835_config_t config;
    mt6835_get_default_config(&config);
    config.mode = MT6835_MODE_SPI;

    mt6835_init(&encoder, &hal, &config);
}

void loop() {
    mt6835_angle_t angle;

    if (mt6835_spi_read_angle(&encoder, &angle) == MT6835_OK) {
        Serial.print("Angle: ");
        Serial.print(angle.angle_deg);
        Serial.println(" degrees");
    }

    delay(100);
}
```

## API Reference

### Core Functions

#### `mt6835_init()`
Initialize the MT6835 encoder.

```c
int mt6835_init(mt6835_t *handle, mt6835_hal_t *hal, const mt6835_config_t *config);
```

**Parameters:**
- `handle` - Pointer to device handle
- `hal` - Hardware abstraction layer
- `config` - Configuration structure

**Returns:** `MT6835_OK` on success, negative error code on failure

#### `mt6835_get_default_config()`
Get default configuration.

```c
void mt6835_get_default_config(mt6835_config_t *config);
```

### SPI Interface Functions

#### `mt6835_spi_read_angle()`
Read absolute angle via SPI.

```c
int mt6835_spi_read_angle(mt6835_t *handle, mt6835_angle_t *angle);
```

**Returns:** Angle structure with raw value, degrees, and radians

#### `mt6835_spi_read_status()`
Read encoder status.

```c
int mt6835_spi_read_status(mt6835_t *handle, mt6835_status_t *status);
```

#### `mt6835_spi_set_zero()`
Set zero position offset.

```c
int mt6835_spi_set_zero(mt6835_t *handle, uint32_t zero_angle);
```

### PWM Interface Functions

#### `mt6835_pwm_configure()`
Configure PWM output.

```c
int mt6835_pwm_configure(mt6835_t *handle, const mt6835_pwm_config_t *config);
```

#### `mt6835_pwm_read_angle()`
Read angle from PWM signal.

```c
int mt6835_pwm_read_angle(mt6835_t *handle, mt6835_angle_t *angle);
```

### Incremental Interface Functions

#### `mt6835_incremental_configure()`
Configure incremental ABZ output.

```c
int mt6835_incremental_configure(mt6835_t *handle,
                                  const mt6835_incremental_config_t *config);
```

#### `mt6835_incremental_position_to_angle()`
Convert incremental position to angle.

```c
int mt6835_incremental_position_to_angle(int32_t position,
                                         mt6835_abz_resolution_t resolution,
                                         mt6835_angle_t *angle);
```

### Utility Functions

#### `mt6835_raw_to_degrees()`
Convert raw 21-bit value to degrees.

```c
float mt6835_raw_to_degrees(uint32_t raw_angle);
```

#### `mt6835_raw_to_radians()`
Convert raw 21-bit value to radians.

```c
float mt6835_raw_to_radians(uint32_t raw_angle);
```

## Hardware Abstraction Layer (HAL)

The driver uses a HAL to support multiple platforms. Implement these functions for your platform:

```c
typedef struct mt6835_hal {
    /* Required for SPI mode */
    mt6835_spi_transfer_fn spi_transfer;

    /* Required for GPIO operations */
    mt6835_gpio_read_fn gpio_read;
    mt6835_gpio_write_fn gpio_write;

    /* Required for PWM mode */
    mt6835_pwm_read_fn pwm_read;

    /* Timing functions */
    mt6835_delay_ms_fn delay_ms;
    mt6835_delay_us_fn delay_us;

    /* Pin assignments */
    uint8_t cs_pin;
    uint8_t pwm_pin;
    uint8_t a_pin;
    uint8_t b_pin;
    uint8_t z_pin;
} mt6835_hal_t;
```

## Platform-Specific Notes

### Arduino
- Use SPI library with mode 3
- PWM reading requires interrupt-capable pins
- See `examples/arduino_spi_example.ino`

### STM32 (HAL)
- Configure SPI in master mode, NSS software
- Use TIM in encoder mode for incremental
- Enable DWT for microsecond delays
- See `examples/stm32_spi_example.c`

### ESP32 (ESP-IDF)
- Use VSPI or HSPI with mode 3
- PCNT peripheral for quadrature decoding
- See `examples/esp32_spi_example.c`

### Raspberry Pi / Linux
- Use spidev for SPI communication
- GPIO library (WiringPi, pigpio) for pins
- Implement in userspace or kernel module

## Error Codes

| Code | Name | Description |
|------|------|-------------|
| 0 | `MT6835_OK` | Success |
| -1 | `MT6835_ERR_INVALID_PARAM` | Invalid parameter |
| -2 | `MT6835_ERR_COMM` | Communication error |
| -3 | `MT6835_ERR_TIMEOUT` | Timeout |
| -4 | `MT6835_ERR_NOT_INITIALIZED` | Not initialized |
| -5 | `MT6835_ERR_MAG_FIELD` | Magnetic field error |
| -6 | `MT6835_ERR_CALIBRATION` | Calibration error |

## Configuration Examples

### Setting Zero Position
```c
// Read current angle
mt6835_angle_t current;
mt6835_spi_read_angle(&encoder, &current);

// Set current position as zero
mt6835_spi_set_zero(&encoder, current.raw_angle);
```

### Configuring Incremental Output
```c
mt6835_incremental_config_t inc_config;
inc_config.resolution = MT6835_ABZ_1024PPR;  // 1024 pulses per revolution
inc_config.index_enabled = true;
inc_config.invert_a = false;
inc_config.invert_b = false;
inc_config.invert_z = false;

mt6835_incremental_configure(&encoder, &inc_config);
```

### PWM Mode Setup
```c
mt6835_pwm_config_t pwm_config;
pwm_config.pwm_freq_hz = 1000;
pwm_config.polarity = MT6835_PWM_ACTIVE_HIGH;
pwm_config.enabled = true;

mt6835_pwm_configure(&encoder, &pwm_config);
```

## Performance Considerations

- **SPI Frequency**: Use 8-16 MHz for optimal performance
- **Polling Rate**: Can achieve >10kHz update rate via SPI
- **Incremental Mode**: Supports up to 2MHz ABFreq with 16,384 PPR
- **PWM Frame Time**: ~4.1ms at typical PWM frequencies

## Troubleshooting

### No Communication
1. Check SPI wiring and voltage levels
2. Verify SPI mode 3 (CPOL=1, CPHA=1)
3. Ensure CS pin is properly controlled
4. Check power supply (3.3V or 5V)

### Inaccurate Readings
1. Check magnetic field strength (status register)
2. Ensure magnet is centered and at correct distance (0.5-3mm)
3. Perform auto-calibration
4. Verify magnet polarity

### Incremental Count Errors
1. Check quadrature wiring (A and B channels)
2. Enable pull-ups on ABZ signals
3. Use glitch filter for noise
4. Verify resolution configuration

## License

MIT License - See LICENSE file for details

## References

- [MT6835 Datasheet](https://www.magntek.com.cn/)
- [Application Notes](https://www.magntek.com.cn/)

## Contributing

Contributions are welcome! Please:
1. Fork the repository
2. Create a feature branch
3. Add tests for new features
4. Submit a pull request

## Support

For issues and questions:
- Open an issue on GitHub
- Check existing examples for your platform
- Review the API documentation

## Author

MT6835 Portable Driver
Version 1.0.0

---

**Happy Encoding! 🧲**
