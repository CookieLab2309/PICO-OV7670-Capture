#ifndef PICO_OV7670_H
#define PICO_OV7670_H

#include <stdio.h>
#include <stdlib.h>
#include "pico/stdlib.h"
#include "ov7670.h"
#include "pico_ov7670.h"

void SendFrameToSerial(OV7670_host* host) {
    ov7670_settings_t* settings = (ov7670_settings_t*)host->platform;
    if (settings->frame_ready) {
        // 画像データをシリアルに送信
        for (size_t i = 0; i < settings->buffer_size / 2; i++) {
            uint16_t pixel = settings->buffer[i];
            // ピクセルデータをシリアルに送信（例: 2バイトずつ送信）
            printf("%02X", (uint8_t)(pixel & 0xFF));        // 下位バイト
            printf("%02X", (uint8_t)((pixel >> 8) & 0xFF)); // 上位バイト
        }
        printf("\n"); // 送信完了後に改行を追加
    }
}

void capture(OV7670_host* host){
    if(!((ov7670_settings_t*)host->platform)->frame_ready){
        ((ov7670_settings_t*)host->platform)->frame_update = false;//今処理中のフレーム処理が終了した時点で更新停止（rp2040.cのIRQ-DMAハンドラ内）
    } else {
        rp2040_update(false);//フレーム更新停止 (HREF - INACTIVE)の状態でDMA送信を停止する
    }
    printf("Capture Start\n");
    while(!((ov7670_settings_t*)host->platform)->frame_ready);
    SendFrameToSerial(host);
    printf("Capture Complete\n");
    rp2040_update(true);
}

OV7670_status arch_begin(OV7670_host* host_settings, OV7670_colorspace colorspace, OV7670_size size, float fps){

    OV7670_status status = OV7670_begin(host_settings, colorspace, size, fps);
    if (status != OV7670_STATUS_OK) {
        return status;
    }
    //DMA/PIOの初期化

    return status;
}

OV7670_status begin(OV7670_host* host, OV7670_colorspace colorspace, OV7670_size size, float fps, uint32_t bufsiz) {

    i2c_init(i2c0, 100 * 1000);
    gpio_set_function(host->pins->sda, GPIO_FUNC_I2C);
    gpio_set_function(host->pins->scl, GPIO_FUNC_I2C);
    //gpio_disable_pulls(host->pins->sda); // 外部抵抗があるため内蔵OFF
    //gpio_disable_pulls(host->pins->scl);

    ((ov7670_settings_t*)host->platform) ->_width = 640 >> (int)size;  // 640, 320, 160, 80, 40
    ((ov7670_settings_t*)host->platform) ->_height = 480 >> (int)size; // 480, 240, 120, 60, 30
    ((ov7670_settings_t*)host->platform) ->colorspace = colorspace;

    // Allocate buffer for camera
    ((ov7670_settings_t*)host->platform) ->buffer_size = bufsiz ? bufsiz : ((ov7670_settings_t*)host->platform) ->_width * ((ov7670_settings_t*)host->platform) ->_height * sizeof(uint16_t);
    ((ov7670_settings_t*)host->platform) ->buffer = (uint16_t*)malloc(((ov7670_settings_t*)host->platform) ->buffer_size);
    if (((ov7670_settings_t*)host->platform) ->buffer == NULL) {
        ((ov7670_settings_t*)host->platform) ->buffer_size = 0;
        return OV7670_STATUS_ERR_MALLOC;
    }

    return arch_begin(host, colorspace, size, fps); // Device-specific setup. arch_begin()が最上位の関数で、これがov7670_begin()を呼び、それがさらにOV7670_arch_begin()を呼ぶ。最終的にarch/rp2040.cのOV7670_arch_begin()に到達する。
}


void OV7670_print(char* str){
    printf("%s", str);
};

int OV7670_read_register(void* platform, uint8_t reg){
    uint8_t value = 0;
    int ret = i2c_write_timeout_us(I2C_Channel, OV7670_ADDR, &reg, 1, false, 10000);
    if (ret < 0) {
        printf("I2C Write Error: %d\n", ret);
        return -1; // エラーコードを返す
    }
    sleep_us(50); // 少し待つ
    ret = i2c_read_timeout_us(I2C_Channel, OV7670_ADDR, &value, 1, false, 10000);
    if (ret < 0) {
        printf("I2C Read Error: %d\n", ret);
        return -1; // エラーコードを返す
    }
    return value;
};

void OV7670_write_register(void* platform, uint8_t reg, uint8_t value){
    uint8_t data[2] = {reg, value};
    int ret = i2c_write_timeout_us(I2C_Channel, OV7670_ADDR, data, 2, false, 10000);
    if (ret < 0) {
        printf("I2C Write Error: %d\n", ret);
    }
};

#endif // PICO_OV7670_H