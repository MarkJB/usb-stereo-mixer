/*
 * USB stereo mixer, rev E firmware for CH32X035G8U6.
 *
 * Hardware (see schematic rev E):
 *   PB3 = I2C SDA, PB4 = I2C SCL  -> PT2258 (address 0x80), 4.7k pull-ups to 5 V
 *   PB6 = encoder A, PB7 = encoder B, PB8 = encoder push switch (to GND)
 *   PA0 / PA1 / PA2 = LEDs for input 1 / 2 / 3 (active high)
 *   PC16 / PC17 = USB D- / D+ (used only by the WCH USB bootloader for now)
 *   PC18 / PC19 = SWDIO / SWCLK on debug header J6.  Never drive PC10 / PC11: they share pads with PC17 / PC16.
 *
 * Firmware update over USB-C: hold the encoder button while plugging in (all LEDs light,
 * then the chip restarts into WCH's USB bootloader), or hold the BOOT button SW2.
 *
 * PT2258 channel map: inputs 1-3 left = channels 1-3, inputs 1-3 right = channels 4-6.
 *
 * Controls:
 *   Turn          change attenuation of the selected input (1 dB per detent)
 *   Short press   select input 1 -> 2 -> 3 -> all -> 1 ...
 *   Long press    mute / unmute (LEDs blink while muted)
 * Levels are saved to the last flash page 3 s after the last change.
 */
#include "ch32fun.h"

#define PIN_SDA   PB3
#define PIN_SCL   PB4
#define PIN_ENC_A PB6
#define PIN_ENC_B PB7
#define PIN_ENC_S PB8
#define PIN_LED1  PA0
#define PIN_LED2  PA1
#define PIN_LED3  PA2

#define PT2258_ADDR   0x80
#define ATT_MAX       79          /* dB, PT2258 range is 0..79 */
#define ATT_DEFAULT   20
#define SEL_ALL       3
#define SAVE_DELAY_MS 3000
#define LONG_PRESS_MS 800
#define ENC_REVERSE   0           /* set to 1 if clockwise turns the volume down */

/* ---------------------------------------------------------------- bit-banged I2C (100 kHz max) */
static void i2c_delay(void) { Delay_Us(5); }
static void sda_hi(void) { funDigitalWrite(PIN_SDA, FUN_HIGH); }   /* open-drain: release */
static void sda_lo(void) { funDigitalWrite(PIN_SDA, FUN_LOW); }
static void scl_hi(void) { funDigitalWrite(PIN_SCL, FUN_HIGH); }
static void scl_lo(void) { funDigitalWrite(PIN_SCL, FUN_LOW); }

static void i2c_start(void) { sda_hi(); scl_hi(); i2c_delay(); sda_lo(); i2c_delay(); scl_lo(); i2c_delay(); }
static void i2c_stop(void)  { sda_lo(); i2c_delay(); scl_hi(); i2c_delay(); sda_hi(); i2c_delay(); }
static int i2c_write(uint8_t b)
{
	for (int i = 0; i < 8; i++) {
		if (b & 0x80) sda_hi(); else sda_lo();
		b <<= 1;
		i2c_delay(); scl_hi(); i2c_delay(); scl_lo();
	}
	sda_hi(); i2c_delay(); scl_hi(); i2c_delay();
	int nack = funDigitalRead(PIN_SDA);
	scl_lo(); i2c_delay();
	return !nack;
}

static void pt_send(const uint8_t *bytes, int n)
{
	i2c_start();
	i2c_write(PT2258_ADDR);
	for (int i = 0; i < n; i++) i2c_write(bytes[i]);
	i2c_stop();
}

/* -10 dB / -1 dB command prefixes for PT2258 channels 1..6 (datasheet function table) */
static const uint8_t ch_tens[6] = { 0x80, 0x40, 0x00, 0x20, 0x60, 0xA0 };
static const uint8_t ch_ones[6] = { 0x90, 0x50, 0x10, 0x30, 0x70, 0xB0 };

static void pt_set_channel(int ch, int att)
{
	uint8_t b[2] = { (uint8_t)(ch_tens[ch] | (att / 10)), (uint8_t)(ch_ones[ch] | (att % 10)) };
	pt_send(b, 2);
}

static void pt_mute(int on)
{
	uint8_t b = on ? 0xF9 : 0xF8;
	pt_send(&b, 1);
}

/* ---------------------------------------------------------------- settings in flash */
#define SETTINGS_ADDR 0x0800F700u   /* last 256-byte page of the 62 kB flash */
#define PAGE_WORDS    64
#define MAGIC         0x4D495844u   /* "MIXD" */

typedef struct { uint32_t magic; uint8_t att[3]; uint8_t sel; uint32_t pad[PAGE_WORDS - 2]; } settings_t;

static uint8_t att[3] = { ATT_DEFAULT, ATT_DEFAULT, ATT_DEFAULT };
static uint8_t sel = SEL_ALL;
static uint8_t muted = 0;

static void settings_load(void)
{
	const settings_t *s = (const settings_t *)SETTINGS_ADDR;
	if (s->magic != MAGIC) return;
	for (int i = 0; i < 3; i++) att[i] = s->att[i] > ATT_MAX ? ATT_DEFAULT : s->att[i];
	sel = s->sel > SEL_ALL ? SEL_ALL : s->sel;
}

static void settings_save(void)
{
	settings_t s = { 0 };
	s.magic = MAGIC;
	for (int i = 0; i < 3; i++) s.att[i] = att[i];
	s.sel = sel;
	const uint32_t *src = (const uint32_t *)&s;
	volatile uint32_t *dst = (volatile uint32_t *)SETTINGS_ADDR;

	FLASH->KEYR = FLASH_KEY1;      FLASH->KEYR = FLASH_KEY2;
	FLASH->MODEKEYR = FLASH_KEY1;  FLASH->MODEKEYR = FLASH_KEY2;

	FLASH->CTLR = CR_PAGE_ER;                     /* fast page erase */
	FLASH->ADDR = SETTINGS_ADDR;
	FLASH->CTLR = CR_STRT_Set | CR_PAGE_ER;
	while (FLASH->STATR & FLASH_STATR_BSY);

	FLASH->CTLR = CR_PAGE_PG;                     /* fast page program */
	FLASH->CTLR = FLASH_CTLR_BUFRST | CR_PAGE_PG;
	FLASH->ADDR = SETTINGS_ADDR;
	while (FLASH->STATR & FLASH_STATR_BSY);
	for (int i = 0; i < PAGE_WORDS; i++) {
		dst[i] = src[i];
		FLASH->CTLR = CR_PAGE_PG | FLASH_CTLR_BUFLOAD;
		while (FLASH->STATR & FLASH_STATR_BSY);
	}
	FLASH->CTLR = CR_PAGE_PG | CR_STRT_Set;
	while (FLASH->STATR & FLASH_STATR_BSY);
	FLASH->CTLR = FLASH_CTLR_LOCK;
}

/* ---------------------------------------------------------------- outputs */
static void apply_input(int i)
{
	pt_set_channel(i, att[i]);       /* left of input i  */
	pt_set_channel(i + 3, att[i]);   /* right of input i */
}

static void leds(int blink_off)
{
	int on[3] = { 0, 0, 0 };
	if (!blink_off) {
		if (sel == SEL_ALL) on[0] = on[1] = on[2] = 1;
		else on[sel] = 1;
	}
	funDigitalWrite(PIN_LED1, on[0] ? FUN_HIGH : FUN_LOW);
	funDigitalWrite(PIN_LED2, on[1] ? FUN_HIGH : FUN_LOW);
	funDigitalWrite(PIN_LED3, on[2] ? FUN_HIGH : FUN_LOW);
}

/* ---------------------------------------------------------------- encoder */
static int8_t enc_step(void)
{
	/* Quadrature decoder: table indexed by (previous state << 2) | new state. */
	static const int8_t tbl[16] = { 0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0 };
	static uint8_t prev = 3;
	static int8_t acc = 0;
	uint8_t now = (uint8_t)((funDigitalRead(PIN_ENC_A) << 1) | funDigitalRead(PIN_ENC_B));
	acc += tbl[(prev << 2) | now];
	prev = now;
	if (now == 3) {                    /* detent position (both pulled high) */
		int8_t r = 0;
		if (acc >= 2) r = 1; else if (acc <= -2) r = -1;
		acc = 0;
		return r;
	}
	return 0;
}

int main(void)
{
	SystemInit();
	funGpioInitAll();

	funPinMode(PIN_SDA, GPIO_CFGLR_OUT_10Mhz_OD);
	funPinMode(PIN_SCL, GPIO_CFGLR_OUT_10Mhz_OD);
	sda_hi(); scl_hi();
	funPinMode(PIN_ENC_A, GPIO_CFGLR_IN_PUPD); funDigitalWrite(PIN_ENC_A, FUN_HIGH);   /* pull-up */
	funPinMode(PIN_ENC_B, GPIO_CFGLR_IN_PUPD); funDigitalWrite(PIN_ENC_B, FUN_HIGH);
	funPinMode(PIN_ENC_S, GPIO_CFGLR_IN_PUPD); funDigitalWrite(PIN_ENC_S, FUN_HIGH);
	funPinMode(PIN_LED1, GPIO_CFGLR_OUT_10Mhz_PP);
	funPinMode(PIN_LED2, GPIO_CFGLR_OUT_10Mhz_PP);
	funPinMode(PIN_LED3, GPIO_CFGLR_OUT_10Mhz_PP);

	/* encoder button held at power-up -> restart into the USB bootloader */
	Delay_Ms(50);
	if (!funDigitalRead(PIN_ENC_S)) {
		leds(0);                       /* sel is still "all": every LED on */
		Delay_Ms(500);
		funRebootToBootloader();
		while (1);
	}

	settings_load();
	leds(0);

	Delay_Ms(350);                     /* PT2258 needs >= 300 ms after power-up (Cref = 10u) */
	uint8_t clr = 0xC0;                /* clear register */
	pt_send(&clr, 1);
	pt_mute(1);
	for (int i = 0; i < 3; i++) apply_input(i);
	pt_mute(0);

	uint32_t ms = 0, last_change = 0, press_start = 0;
	uint8_t dirty = 0, btn_prev = 0, long_done = 0;

	while (1) {
		Delay_Us(1000);
		ms++;

		/* encoder: clockwise = louder (less attenuation) */
		int8_t d = enc_step();
		if (ENC_REVERSE) d = (int8_t)-d;
		if (d && !muted) {
			for (int i = 0; i < 3; i++) {
				if (sel != SEL_ALL && sel != i) continue;
				int v = att[i] - d;
				if (v < 0) v = 0;
				if (v > ATT_MAX) v = ATT_MAX;
				if (v != att[i]) { att[i] = (uint8_t)v; apply_input(i); }
			}
			dirty = 1; last_change = ms;
		}

		/* button with debounce via 1 ms sampling */
		uint8_t btn = !funDigitalRead(PIN_ENC_S);
		if (btn && !btn_prev) { press_start = ms; long_done = 0; }
		if (btn && !long_done && ms - press_start >= LONG_PRESS_MS) {
			muted = !muted; pt_mute(muted); long_done = 1;
		}
		if (!btn && btn_prev && !long_done && ms - press_start >= 20) {
			sel = (uint8_t)((sel + 1) % 4);
			dirty = 1; last_change = ms;
		}
		btn_prev = btn;

		leds(muted && ((ms / 250) & 1));

		if (dirty && ms - last_change >= SAVE_DELAY_MS) {
			settings_save();
			dirty = 0;
		}
	}
}
