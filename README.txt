MIT License

Copyright (c) 2026 CookieLab2309

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.

---

This is a Raspberry Pi Pico SDK program(library) that allows it to capture a frame of data from an OV7670 image processor, and spit it out on the USB Serial.
The include files are categorized by their arbitrary layer.
It uses the ov7670.c / .h files created by Adafruit (shout out a huge thanks to them! Saved tons of time thanks to their register value arrays and process framework)




[File Dependencies / Functions]
Pico_Camera.c
 the main program. captures a single frame of camera data and sends it to USB Serial a few seconds after it detects the COM port open.
  |
pico_ov7670.c / .h
 a library providing the user with higher level APIs. This part is kind of purpose-specific. 
 You can make your own set of orders by using the functions provided in OV7670.c/.h. 
 However, the initialization functions, as well as definitions of some extern funcs from ov7670.h is REQUIRED
  |
OV7670.c / .h
 a hardware-agnostic library built by Adafruit. This contains all the necessary functions needed to initialize, and configure the OV7670 image processor.
 Note that there is a very ugly #include code and struct def hidden in the .h file. Sorry but I couldn't think of anywhere else to put it.
  |
arch/rp2040.c / .h
 a hardware-specific library. All the PIO settings, DMA settings, and IRQ handlers are written here.
 There is also a "rp2040_update(bool enable)" function that forcibly resets the DMA/PIO or stops the DMA transfer, depending on "bool enable". This is used in the higher layers when capturing a frame,
 when its preferred for the buffer to be static like during a Serial buffer output. It is worth noting here that although it will cause the "tear" of the image data, it is indeed possible to access the frame buffer whilst the DMA is still running.
 The processor allows this by a multi bus access system. Refer to the RP2040 datasheet for more info.
  |
RP2040_peripheral.pio
 an assembly code ( pioasm ) and some c initialization functions for 2 PIO state machines we will be using in this program.
 One is used to set the IRQ flag (which then causes the IRQ0 interruption in the core's NVIC) when VSYNC goes up,
 and the other is used to poll data from ov7670's 8-bit parallel data bus, and then send it to the RX-FIFO.



[Pin settings]
While there is a structure that saves pin data in the Pico_Camera.c, some of them are not used.
Here are some things worth noting here.
  The xclk, sda, scl, vref pin settings in this struct is valid, However there is a I2C_INSTANCE macro that decides which i2c instance the machine is going to use in some places, and the consistency is lost here, so keep that in mind.
  The D0-D7 pin settings is partially valid. the program reads only data[0], and assigns consecutive 8 pins starting from that data[0] to be the parallel input pins, and adds 4 more so that 
  the program has access to the HREF pin. This number changes depending on how you connect the pins, but no matter what, THE DATA PINS MUST BE ADJACENT TO EACH OTHER IN ASCENDING ORDER.



It is my first time to actually tackle with a well structured program like the Adafruit OV7670, and I hoped I learned a lot from this project,
like how sophisticated c programs use struct pointers to pass device-specific values and defs down the HAL layer, and how they try to organize things.
It was so much fun making this, and I hope this helps some other folks trying to connect an ov7670 to a pi pico.
