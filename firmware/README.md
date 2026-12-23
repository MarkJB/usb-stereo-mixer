# Mixer firmware (rev E)

Firmware for the CH32X035G8U6 on the rev E mixer board. It reads the rotary
encoder, drives the three input LEDs and sets the PT2258 volume chip over I2C.

## Controls
- **Turn:** change the volume of the selected input, 1 dB per click (0 to -79 dB).
- **Short press:** select input 1, 2, 3, then all three, then back to 1.
- **Long press (0.8 s):** mute or unmute. The LEDs blink while muted.
- Levels and the selected input are saved 3 s after the last change and
  restored at power-up. First power-up starts every input at -20 dB.

## Build
1. Install a RISC-V GCC and a small C library
   (Ubuntu: `gcc-riscv64-unknown-elf picolibc-riscv64-unknown-elf`).
2. Clone ch32fun next to this folder: `git clone https://github.com/cnlohr/ch32fun ../ch32fun`
3. `make build` (on Ubuntu with picolibc add
   `NEWLIB=/usr/lib/picolibc/riscv64-unknown-elf/include`).

## Flash over USB-C (no programmer needed)
1. Unplug the mixer. Hold the encoder button (or the BOOT button, SW2) and plug it
   into a computer. With the encoder button, all three LEDs light briefly and the
   chip restarts into WCH's built-in USB bootloader.
2. Write `mixer.bin` with any WCH ISP tool, for example
   [wchisp](https://github.com/ch32-rs/wchisp): `wchisp flash mixer.bin`,
   or WCHISPTool on Windows.
3. Unplug and plug back in to run the new firmware.

The BOOT button always works, even if the firmware on the chip is broken.

## Flash and debug with a WCH-LinkE
Header J6 pinout: 1 = 5 V, 2 = SWDIO (PC18), 3 = SWCLK (PC19), 4 = GND.
The CH32X035 uses 2-wire debug, so connect both SWDIO and SWCLK. Then run
`make flash`, or debug with `minichlink -G` plus gdb, or use MounRiver Studio.

## Notes
- If clockwise turns the volume down, set `ENC_REVERSE` to 1 in `mixer.c`.
- Do not drive PC10 or PC11: on this package they share pads with the USB pins.
- PT2258 channel map: inputs 1-3 left are channels 1-3, inputs 1-3 right are channels 4-6.
