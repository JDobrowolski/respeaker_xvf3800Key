/*
 * xvf3800.c - sterowanie XVF3800 przez I2C (nowy sterownik i2c_master z ESP-IDF 5.x).
 * Patrz xvf3800.h.
 */
#include <string.h>
#include "xvf3800.h"
#include "driver/i2c_master.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "xvf3800";

static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_dev;
static bool s_present;

#define XVF_TIMEOUT_MS 100

static void xvf_task(void *arg);

esp_err_t xvf_init(void)
{
    i2c_master_bus_config_t bcfg = {
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .i2c_port = -1,                                  /* dowolny wolny kontroler */
        .scl_io_num = CONFIG_RSX_I2C_SCL_GPIO,
        .sda_io_num = CONFIG_RSX_I2C_SDA_GPIO,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t e = i2c_new_master_bus(&bcfg, &s_bus);
    if (e != ESP_OK) { ESP_LOGE(TAG, "i2c_new_master_bus: %s", esp_err_to_name(e)); return e; }

    i2c_device_config_t dcfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = CONFIG_RSX_XVF_ADDR,
        .scl_speed_hz = CONFIG_RSX_I2C_FREQ_HZ,
    };
    e = i2c_master_bus_add_device(s_bus, &dcfg, &s_dev);
    if (e != ESP_OK) { ESP_LOGE(TAG, "add_device: %s", esp_err_to_name(e)); return e; }

    esp_log_level_set("i2c.master", ESP_LOG_NONE);        /* wlasne komunikaty wystarcza */
    s_present = (i2c_master_probe(s_bus, CONFIG_RSX_XVF_ADDR, XVF_TIMEOUT_MS) == ESP_OK);
    ESP_LOGI(TAG, "XVF3800 pod adresem 0x%02X: %s", CONFIG_RSX_XVF_ADDR,
             s_present ? "wykryty" : "BRAK ODPOWIEDZI");
    if (!s_present && gpio_get_level(CONFIG_RSX_I2C_SCL_GPIO) == 0)
        ESP_LOGW(TAG, "linia SCL (GPIO%d) stale w stanie niskim - blokuje ja plytka, nie ESP32; dzwiek dziala, diody i kierunek nie", CONFIG_RSX_I2C_SCL_GPIO);
    xTaskCreate(xvf_task, "xvf", 3072, NULL, 3, NULL);
    return ESP_OK;
}

bool xvf_present(void) { return s_present; }

esp_err_t xvf_write(uint8_t resid, uint8_t cmd, const uint8_t *data, uint8_t len)
{
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    uint8_t buf[3 + 64];
    if (len > sizeof buf - 3) return ESP_ERR_INVALID_ARG;
    buf[0] = resid;
    buf[1] = cmd;
    buf[2] = len;
    if (len && data) memcpy(buf + 3, data, len);
    return i2c_master_transmit(s_dev, buf, 3 + len, XVF_TIMEOUT_MS);
}

esp_err_t xvf_read(uint8_t resid, uint8_t cmd, uint8_t *data, uint8_t len)
{
    if (!s_dev) return ESP_ERR_INVALID_STATE;
    uint8_t hdr[3] = { resid, (uint8_t)(cmd | 0x80), (uint8_t)(len + 1) };
    uint8_t rx[1 + 64];
    if (len > sizeof rx - 1) return ESP_ERR_INVALID_ARG;
    for (int k = 0; k < 10; k++) {
        esp_err_t e = i2c_master_transmit_receive(s_dev, hdr, sizeof hdr, rx, 1 + len, XVF_TIMEOUT_MS);
        if (e != ESP_OK) return e;
        if (rx[0] == 0) {
            if (len && data) memcpy(data, rx + 1, len);
            return ESP_OK;
        }
        if (rx[0] != 64) break;                          /* 64 = jeszcze niegotowe */
        vTaskDelay(pdMS_TO_TICKS(5));
    }
    ESP_LOGD(TAG, "odczyt resid %u cmd %u: status %u", resid, cmd, rx[0]);
    return ESP_ERR_INVALID_RESPONSE;
}

/* ---------------------------------------------------------------- zadanie: kierunek i diody */
static const uint32_t COLOR[] = { 0, 0xFF7000, 0x005010, 0x0030A0 };   /* -, mysli, mowi, slucha */
static volatile int s_doa = -1, s_speech, s_led;

void xvf_led(xvf_led_t what) { s_led = what; }

esp_err_t xvf_get_doa(int *deg, int *energy)
{
    int d = s_doa;
    if (d < 0) return ESP_ERR_INVALID_STATE;
    if (deg) *deg = d;
    if (energy) *energy = s_speech ? 255 : 0;
    return ESP_OK;
}

static void led_apply(uint8_t effect, uint32_t color)
{
    uint8_t c[4] = { color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF, 0 };
    xvf_write(XVF_RESID_GPO, XVF_CMD_LED_COLOR, c, 4);
    xvf_write(XVF_RESID_GPO, XVF_CMD_LED_EFFECT, &effect, 1);
}

static void xvf_task(void *arg)
{
    (void)arg;
    uint8_t v[3] = { 0 }, eff = 4, c[4] = { 0 };
    int led = XVF_LED_IDLE;
    while (!s_present) {                                  /* bez diod i kierunku reszta dziala */
        vTaskDelay(pdMS_TO_TICKS(5000));
        s_present = i2c_master_probe(s_bus, CONFIG_RSX_XVF_ADDR, XVF_TIMEOUT_MS) == ESP_OK;
        if (s_present) ESP_LOGI(TAG, "XVF3800 odpowiedzial");
    }
    if (xvf_read(XVF_RESID_APP, XVF_CMD_VERSION, v, 3) == ESP_OK) ESP_LOGI(TAG, "firmware XVF3800 %u.%u.%u", v[0], v[1], v[2]);
    else ESP_LOGW(TAG, "nie moge odczytac wersji XVF3800");
    xvf_read(XVF_RESID_GPO, XVF_CMD_LED_EFFECT, &eff, 1);
    xvf_read(XVF_RESID_GPO, XVF_CMD_LED_COLOR, c, 4);
    uint32_t color = c[0] | (c[1] << 8) | ((uint32_t)c[2] << 16);
    for (int i = 1; i < 4; i++) if (color == COLOR[i] && (eff == 1 || eff == 3)) eff = 4;   /* zostalo po restarcie ESP32 */
    ESP_LOGI(TAG, "diody: efekt %u, kolor %06X", eff, (unsigned)color);
    for (int fails = 0;;) {
        uint8_t d[4];
        if (led != s_led) {
            led = s_led;
            led_apply(led == XVF_LED_IDLE ? eff : led == XVF_LED_THINK ? 1 : 3, led == XVF_LED_IDLE ? color : COLOR[led]);
        }
#if CONFIG_RSX_XVF_DOA
        if (xvf_read(XVF_RESID_GPO, XVF_CMD_DOA, d, 4) == ESP_OK) {
            s_doa = (d[0] | (d[1] << 8)) % 360;
            s_speech = (d[2] | (d[3] << 8)) != 0;
            fails = 0;
        } else if (++fails == 10) { s_doa = -1; ESP_LOGW(TAG, "brak odczytu kierunku"); }
#else
        (void)d; (void)fails;
#endif
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
