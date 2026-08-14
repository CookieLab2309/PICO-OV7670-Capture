#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "pico/stdlib.h"
#include "hardware/gpio.h"

#define I2C_Channel i2c0

#define OV7670_XCLK_HZ 100000

void rp2040_update(bool enable);

void OV7670_delay_ms(uint32_t ms);

void OV7670_pin_output(OV7670_pin pin);

void OV7670_pin_write(OV7670_pin pin, bool value);

OV7670_status OV7670_arch_begin(OV7670_host *host);