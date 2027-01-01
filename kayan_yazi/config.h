#pragma once

// MAX7219 bağlantısı. GPIO 2, 8 ve 9 açılış (strapping) pinidir, kullanmayın.
#define PIN_CLK 4
#define PIN_CS 5
#define PIN_DIN 6

// Karttaki BOOT düğmesi: 5 saniye basılı tutulursa WiFi bilgileri silinir.
#define PIN_BUTTON 9

// Cihazın kurulum ağı. Şifre en az 8 karakter olmalı.
#define AP_PASSWORD "kayanyazi"

// http://kayanyazi.local
#define HOST_NAME "kayanyazi"

// C3 SuperMini kartların bir kısmı anten tasarımı yüzünden tam güçte ağa
// bağlanamıyor. Kartınız sorunsuzsa menzil için WIFI_POWER_19_5dBm yapın.
#define WIFI_TX_POWER WIFI_POWER_8_5dBm
