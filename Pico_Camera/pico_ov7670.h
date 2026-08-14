#pragma once
#include "ov7670.h"

// ピン定義
#define PIN_SDA  20
#define PIN_SCL  21

void capture(OV7670_host* host);

OV7670_status arch_begin(OV7670_host* host_settings, OV7670_colorspace colorspace, OV7670_size size, float fps);
OV7670_status begin(OV7670_host* host, OV7670_colorspace colorspace, OV7670_size size, float fps, uint32_t bufsiz);

//extern命令で追加される関数群
void OV7670_print(char* str);
int OV7670_read_register(void* platform, uint8_t reg);
void OV7670_write_register(void* platform, uint8_t reg, uint8_t value);