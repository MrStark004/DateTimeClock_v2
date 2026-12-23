#include <WiFi.h>
#include "wifi_config.h"
#include "lvgl_port.h"
#include "lcd_bl_pwm_bsp.h"

void setup()
{
  Serial.begin(115200);

  lvgl_port_init();
  lcd_bl_pwm_bsp_init(LCD_PWM_MODE_255);   // full brightness

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  configTzTime(TIME_ZONE, "pool.ntp.org", "time.google.com");
}

void loop()
{
  delay(1000);   // the screen updates itself from the LVGL task
}
