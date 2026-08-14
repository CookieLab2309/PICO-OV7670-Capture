#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/i2c.h"
#include "pico_ov7670.h"

//カメラの構造体定義
OV7670_pins camera_pins = {
    .xclk = 8,
    .pclk = 9,// PIOで定義されるから意味をなさない
    .vsync = 10,
    .hsync = 11,// PIOで定義されるから意味をなさない
    .data = {0, 1, 2, 3, 4, 5, 6, 7},
    .sda = 20,
    .scl = 21
};

ov7670_settings_t camera_settings = {
    .frame_update = true,
    .frame_ready = false,
    .buffer = NULL,
    .buffer_size = 0,
    ._width = 0,
    ._height = 0,
    .colorspace = OV7670_COLOR_RGB
};

OV7670_arch camera_arch = {
    .pio_sm_vsync = 0,
    .pio_sm_data = 0,
    .camera_dma_channel = 0,
    .i2c_instance = i2c0
};

OV7670_host camera_host = {
    .arch = &camera_arch,
    .pins = &camera_pins,
    .platform = &camera_settings
};


int main() {
    stdio_init_all();
    
    // USBシリアルの接続を待つ（TeraTerm等を繋ぐまで待機）
    while (!stdio_usb_connected()) {
        sleep_ms(100);
    }
    sleep_ms(1000);

    //OV7670の初期化
    printf("OV7670 Start Setup...\n");
    OV7670_status status = begin(&camera_host, OV7670_COLOR_RGB, OV7670_SIZE_DIV4, 10.0f,0);//buffer sizeはNULLで自動計算させる
    if (status != OV7670_STATUS_OK) {
        printf("OV7670 Setup Failed! Status: %d\n", status);
        return -1;
    }

    // 3. I2C通信テスト（OV7670のPIDレジスタ:0x0Aを読み込む）
    uint8_t reg = 0x0A; // PIDレジスタ
    uint8_t pid = 0;

    pid = OV7670_read_register(NULL, reg);

    printf("OV7670 PID: 0x%02X\n", pid);

    OV7670_test_pattern(&camera_host, OV7670_TEST_PATTERN_NONE); // テストパターンを有効化
    sleep_ms(1000); // 少し待つ
    capture(&camera_host); // 画像をキャプチャしてシリアルに送信

    while (true) {
        // メインループでの処理
        sleep_ms(5000);

    }
    
    return 0;
}