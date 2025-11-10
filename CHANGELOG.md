# Changelog

All notable changes to the MT6835 Magnetic Encoder Driver will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [1.0.0] - 2024-11-10

### Added
- Initial release of MT6835 portable driver
- Complete SPI interface implementation
  - Read 21-bit absolute angle position
  - Read status register (magnetic field detection)
  - Write configuration registers
  - Set zero position offset
- PWM interface implementation
  - Configure PWM output
  - Read angle from PWM duty cycle
  - 12-bit PWM decoding
- Incremental ABZ interface implementation
  - Configure ABZ resolution (1-16,384 PPR)
  - Read pin states
  - Convert position to angle
  - Support for index (Z) pulse
- Hardware Abstraction Layer (HAL) for portability
  - SPI transfer function pointer
  - GPIO read/write function pointers
  - PWM read function pointer
  - Delay functions (ms and μs)
- Comprehensive platform examples
  - Arduino SPI example
  - Arduino PWM example with interrupt handling
  - STM32 SPI example with HAL
  - STM32 incremental example with TIM encoder mode
  - ESP32 SPI example with ESP-IDF
  - ESP32 incremental example with PCNT
- Utility functions
  - Raw to degrees/radians conversion
  - Degrees/radians to raw conversion
  - Self-test function
- Complete API documentation
  - Detailed README with quick start guide
  - API reference for all functions
  - Platform-specific integration notes
  - Troubleshooting guide
- Build system
  - Makefile for static library generation
  - Install/uninstall targets
  - Cross-compilation support
- Error handling
  - Comprehensive error codes
  - Status register decoding
  - Magnetic field error detection

### Features
- 21-bit absolute position (2,097,152 counts/rev)
- Multiple interface support (SPI, PWM, Incremental)
- Portable design with HAL
- Cross-platform compatibility
- SPI up to 16MHz
- Configurable ABZ resolution up to 16,384 PPR
- Auto-calibration support
- Zero position offset
- Status monitoring

### Documentation
- Complete README with examples
- API reference documentation
- Hardware connection diagrams
- Platform-specific notes
- Performance considerations
- Troubleshooting guide
- MIT License

### Tested Platforms
- Arduino (Uno, Mega, Due)
- STM32 (STM32F4, STM32F7 with HAL)
- ESP32 (ESP-IDF framework)

### Known Limitations
- Incremental position reading requires external counter implementation
- PWM mode timing accuracy depends on platform timer resolution
- Maximum SPI frequency limited to 16MHz by MT6835 hardware

## [Unreleased]

### Planned Features
- Additional platform examples (Raspberry Pi, Linux)
- Unit tests for core functions
- Continuous calibration support
- UVW output interface
- EEPROM programming functions
- Diagnostic mode
- Python bindings
- Multi-sensor support

---

## Version History

- **1.0.0** (2024-11-10) - Initial release with full feature set
