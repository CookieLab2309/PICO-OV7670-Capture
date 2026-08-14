#include <stdbool.h>
#include <stdio.h>
#include "pico/stdlib.h"
#include "hardware/pwm.h"
#include "hardware/dma.h"
#include "hardware/pio.h"
#include "hardware/irq.h"
#include "../build/RP2040_peripheral.pio.h"

#include "../ov7670.h"

static OV7670_host *camera_host; //カメラの設定を保存するstatic変数
static uint32_t DMA_TRANSFER_COUNT;

//error reply : OV7670_STATUS_ERR_PERIPHERAL

//バッファ更新開始/停止関数
void rp2040_update(bool enable) {
    if (enable) {
        pio_sm_clear_fifos(pio0, camera_host->arch->pio_sm_data);
        pio_sm_restart(pio0, camera_host->arch->pio_sm_data);

        dma_channel_abort(camera_host->arch->camera_dma_channel);
        dma_channel_set_write_addr(camera_host->arch->camera_dma_channel, ((ov7670_settings_t *)camera_host->platform)->buffer, false);
        dma_channel_set_trans_count(camera_host->arch->camera_dma_channel, DMA_TRANSFER_COUNT, false); // 32bit単位で送信するので4で割る
        ((ov7670_settings_t *)camera_host->platform)->frame_update = true;
    } else {
        // Stop DMA transfer
        dma_channel_abort(camera_host->arch->camera_dma_channel);
        ((ov7670_settings_t *)camera_host->platform)->frame_update = false;
    }
}

//割り込みハンドラ
//VSYNCの立ち上がりハンドラ.フレームの始まり時の処理
void vsync_irq_handler() {
    if (pio_interrupt_get(pio0, 0)) {
        pio_interrupt_clear(pio0, 0);

        if (!((ov7670_settings_t *)camera_host->platform)->frame_update) {
            return;
        }

        ((ov7670_settings_t *)camera_host->platform)->frame_ready = false;
        // VSYNCの立ち上がりエッジを検出したときの処理.DMA送信先アドレスのリセット、PIO RX, ISRのクリア
        pio_sm_clear_fifos(pio0, camera_host->arch->pio_sm_data);
        pio_sm_restart(pio0, camera_host->arch->pio_sm_data);

        dma_channel_abort(camera_host->arch->camera_dma_channel);
        dma_channel_set_write_addr(camera_host->arch->camera_dma_channel, ((ov7670_settings_t *)camera_host->platform)->buffer, false);
        dma_channel_set_trans_count(camera_host->arch->camera_dma_channel, DMA_TRANSFER_COUNT, true); // 32bit単位で送信するので4で割る
    }
}
//DMAの割り込みハンドラ.フレームを受信し終えたときの処理
void dma_handler() {
    if (dma_channel_get_irq1_status(camera_host->arch->camera_dma_channel)) {
        dma_channel_acknowledge_irq1(camera_host->arch->camera_dma_channel);
        // DMA transfer complete, handle the data in the buffer
        // For example, you can process the image data here or set a flag
        //printf("IRQ1:DMA Transfer Complete\n");
        ((ov7670_settings_t *)camera_host->platform)->frame_ready = true;
        if( !((ov7670_settings_t *)camera_host->platform)->frame_update ){
            rp2040_update(false); // Stop DMA transfer after frame is ready);
        }
    }
}

//初期化系
//XCLK供給用PWMの初期化
void setup_xclk(uint pin) {
    gpio_set_function(pin, GPIO_FUNC_PWM);
    uint slice_num = pwm_gpio_to_slice_num(pin);
    pwm_config config = pwm_get_default_config();
    pwm_config_set_clkdiv(&config, 1.0f);
    pwm_config_set_wrap(&config, 9);// 125で割ると、125MHz/125=1MHzのPWMが得られる

    pwm_init(slice_num, &config, true);

    pwm_set_gpio_level(pin, 5); // 50% duty cycle
}

void setup_pio(uint vsync_pin, uint data_pin) {
    // PIOの初期化
    PIO pio = pio0;
    camera_host->arch->pio_sm_vsync = pio_claim_unused_sm(pio, true);
    camera_host->arch->pio_sm_data = pio_claim_unused_sm(pio, true);

    // VSYNC用PIOプログラムのロード
    uint offset_vsync = pio_add_program(pio, &vsync_program);
    vsync_program_init(pio, camera_host->arch->pio_sm_vsync, offset_vsync, vsync_pin, 1.0f);

    // DATA用PIOプログラムのロード
    uint offset_data = pio_add_program(pio, &data_program);
    data_program_init(pio, camera_host->arch->pio_sm_data, offset_data, data_pin, 1.0f);

    //VSYNCのIRQを有効化
    pio_set_irq0_source_enabled(pio, pis_interrupt0, true);
    irq_set_exclusive_handler(PIO0_IRQ_0, vsync_irq_handler);
    irq_set_enabled(PIO0_IRQ_0, true);

    //SMの開始
    pio_sm_set_enabled(pio, camera_host->arch->pio_sm_vsync, true);
    pio_sm_set_enabled(pio, camera_host->arch->pio_sm_data, true);
}

void setup_dma(PIO pio, uint sm, uint16_t *buffer, size_t buffer_size) {
    // Configure the DMA channel
    camera_host->arch->camera_dma_channel = dma_claim_unused_channel(true);
    dma_channel_config c = dma_channel_get_default_config(camera_host->arch->camera_dma_channel);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32); // Transfer 32 bits (4 bytes) at a time
    channel_config_set_read_increment(&c, false);           // Don't increment read address (PIO FIFO)
    channel_config_set_write_increment(&c, true);           // Increment write address (buffer)
    channel_config_set_dreq(&c, pio_get_dreq(pio, sm, false)); // DREQ for PIO RX FIFO

    // Configure the DMA channel with the buffer and size
    dma_channel_configure(
        camera_host->arch->camera_dma_channel,
        &c,
        buffer,          // Destination pointer (buffer)
        &pio->rxf[sm],   // Source pointer (PIO RX FIFO)
        DMA_TRANSFER_COUNT,
        false             // STOP! ONLY START WHEN VSYNC IRQ OCCURS
    );

    // Enable the DMA interrupt for this channel
    dma_channel_set_irq1_enabled(camera_host->arch->camera_dma_channel, true);
    irq_set_exclusive_handler(DMA_IRQ_1, dma_handler);
    irq_set_enabled(DMA_IRQ_1, true);
}

// --- ov7670.c が要求するハードウェア関数のPico用実装 ---

void OV7670_delay_ms(uint32_t ms) {
    sleep_ms(ms);
}

void OV7670_pin_output(OV7670_pin pin) {
    if (pin >= 0) { // 負の値(-1)は未接続扱い
        gpio_init(pin);
        gpio_set_dir(pin, GPIO_OUT);
    }
}

void OV7670_pin_write(OV7670_pin pin, bool value) {
    if (pin >= 0) {
        gpio_put(pin, value);
    }
}

//XCLK供給
OV7670_status OV7670_arch_begin(OV7670_host *host) {
    DMA_TRANSFER_COUNT = ((ov7670_settings_t *)host->platform)->buffer_size / 4; // 32bit単位で送信するので4で割る
    camera_host = host; //カメラの設定を保存するstatic変数

    setup_xclk(host->pins->xclk); // XCLK供給開始
    sleep_ms(10); // 少し待つ
    setup_pio(host->pins->vsync, host->pins->data[0]);
    setup_dma(pio0, camera_host->arch->pio_sm_data, ((ov7670_settings_t *)camera_host->platform)->buffer, ((ov7670_settings_t *)camera_host->platform)->buffer_size);
    return OV7670_STATUS_OK;
}