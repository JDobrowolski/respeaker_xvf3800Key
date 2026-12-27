/*
 * xvf3800.h - sterowanie ukladem XMOS XVF3800 (ReSpeaker 4-Mic) przez I2C.
 *
 *   ZAPIS:  [resid, cmd,      len, dane...]
 *   ODCZYT: [resid, cmd|0x80, len+1]  -> czytamy len+1 bajtow: status (0 = OK, 64 = powtorz), dane.
 *
 * Numery RESID/CMD: lista Seeed (wiki "respeaker_xvf_3800_i2c_list", python_control/xvf_host.py).
 * Glosnosc i wzmocnienie sa programowe (audio.c): XVF3800 nie ma prostych rejestrow 0..100 %.
 * Uklad obsluguje jedno zadanie ("xvf"), wiec odczyt kierunku nigdy nie wstrzymuje detektora ani sieci.
 */
#ifndef XVF3800_H
#define XVF3800_H

#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"

#define XVF_RESID_GPO        20
#define XVF_CMD_LED_EFFECT   12   /* u8: 0 zgaszone, 1 oddech, 2 tecza, 3 staly kolor, 4 kierunek, 5 pierscien */
#define XVF_CMD_LED_COLOR    16   /* u32 0xRRGGBB (oddech, staly kolor) */
#define XVF_CMD_DOA          18   /* u16 kat 0..359, u16 1 = slychac mowe */
#define XVF_RESID_APP        48
#define XVF_CMD_VERSION      0    /* u8[3] */

/* co pokazuja diody */
typedef enum { XVF_LED_IDLE = 0, XVF_LED_THINK, XVF_LED_SPEAK, XVF_LED_LISTEN } xvf_led_t;

esp_err_t xvf_init(void);                 /* magistrala I2C + wykrycie ukladu + zadanie */
bool      xvf_present(void);

esp_err_t xvf_write(uint8_t resid, uint8_t cmd, const uint8_t *data, uint8_t len);
esp_err_t xvf_read(uint8_t resid, uint8_t cmd, uint8_t *data, uint8_t len);

/* ostatni odczyt (co 100 ms), bez czekania: deg 0..359, energy 255 = slychac mowe, 0 = nie */
esp_err_t xvf_get_doa(int *deg, int *energy);
void      xvf_led(xvf_led_t what);        /* IDLE przywraca efekt sprzed startu */

#endif /* XVF3800_H */
