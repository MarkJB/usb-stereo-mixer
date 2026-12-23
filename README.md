# USB stereo mixer

A small USB-C powered mixer that combines the 3.5 mm headphone outputs of up to
three computers into one 3.5 mm output for an amplifier. One rotary encoder sets
the volume of each input.

> **Not built or tested yet.** The design passes KiCad's checks, but no board has
> been made and the firmware has not run on real hardware.

![Top (Front) of the board](docs/board_top_front.png)
![Top (Rear) of the board](docs/board_top_rear.png)

(Only the sockets and the encoder have 3D models in this picture.)

## How it works

- Each input goes through a difference amplifier (OPA1678) that subtracts the
  computer's own ground, to reject hum from ground loops.
- A PT2258 volume chip sets the level of each input, 0 to -79 dB in 1 dB steps.
- An op-amp stage sums the three inputs and drives the output socket.
- A CH32X035 microcontroller reads the encoder and controls the PT2258. Its firmware
  can be updated over the USB-C socket.
- USB 5 V is boosted to about 12 V, then regulated to a quiet 9 V for the audio.

The board is 70 x 56 mm with 2 copper layers, placed and routed by hand.

## What is here

| Path | Contents |
|---|---|
| `hardware/usb_stereo_mixer.kicad_pro` | The KiCad 9 project. Open this one. |
| `hardware/mixer.kicad_sym`, `sym-lib-table` | Custom symbols the schematic uses |
| `hardware/*.step` | 3D models of the PJ-320D socket and the encoder, linked from the board |
| `hardware/fabrication/` | Gerbers and drill files, parts list with LCSC numbers, and part positions |
| `firmware/` | Firmware source, a built `mixer.bin`, and [build and flashing steps](firmware/README.md) |
| `docs/` | Schematic as a PDF, and pictures of the board |

Keep the symbol library, its table and the STEP files beside the KiCad project,
because the project finds them by that location.

## Things to know before changing or ordering the board

- **Socket pin R2 is left unconnected on purpose.** On the PJ-320D, R2 touches the
  *sleeve* of a normal 3-pole plug. The symbol wrongly ties R2 to R1 (ring), which
  would short the right channel to ground, so the tracks to R2 on J1-J4 were removed.
  Do not reconnect them. The proper fix is to join R2 to S in the symbol, then update the board.
- **U9's D+ and D- pairs are not joined in copper.** Pins 1 and 6, and pins 3 and 4,
  are joined inside the USBLC6-2SC6.
- KiCad's design rule check lists these six items as unconnected, plus four thermal
  relief errors on J5 and SW1. All ten are marked as excluded in the project.
- SW1 (encoder) and J6 (debug header) are in the parts list but not in the positions
  file. Solder them by hand. LCSC had no stock of the encoder in December 2026.
- `usb_stereo_mixer_positions.csv` has its headings renamed for JLCPCB. Several part
  rotations needed correcting by hand in JLCPCB's preview, so check every one there.
- Some USB chargers hold D+ at a voltage that might start U8 in its bootloader. This is untested.

## Datasheets

- CH32X035 microcontroller: [WCH's repository](https://github.com/openwch/ch32x035), [LCSC C7437027](https://www.lcsc.com/product-detail/C7437027.html)
- PEC12R encoder: [Bourns](https://www.bourns.com/docs/product-datasheets/pec12r.pdf)
- Other parts: look up the LCSC number in the [parts list](hardware/fabrication/usb_stereo_mixer_bom.csv)
