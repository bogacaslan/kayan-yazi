# Kayan Yazı

ESP32-C3 mini ve 4'lü MAX7219 (32x8) ile telefondan kontrol edilen kayan yazı.

## Bilgisayarda simülasyon

Kart gerekmez, yalnızca bir C++ derleyicisi yeterli (Mac'te Xcode komut satırı araçları):

```bash
sh sim/run.sh
```

Sonra <http://localhost:18080/sim> adresini açın. Üstte sanal LED ekran, altta cihazın web arayüzü görünür.
Gerçek firmware kodu çalışır; yalnızca WiFi, flash ve pinler taklittir. Sanal ağlar "Sim Ev" ve
"Sim Ofis"tir, şifre olarak en az 8 karakter yazın. Port doluysa: `PORT=18090 sh sim/run.sh`.

## Bağlantı

| MAX7219 (giriş tarafı) | ESP32-C3 |
|---|---|
| VCC | 5V |
| GND | GND |
| DIN | GPIO 6 |
| CS | GPIO 5 |
| CLK | GPIO 4 |

- Kabloları modülün **DIN** yazan tarafına takın, DOUT tarafına değil.
- Pinler `kayan_yazi/config.h` içinden değişir.
- USB ile beslerken parlaklığı düşük tutun. Yüksek parlaklıkta 5V / 2A adaptörle ekranı ayrıca besleyin ve
  GND'leri birleştirin.
- MAX7219, 5V ile beslendiğinde resmi olarak en az 3,5V sinyal ister; ESP32 3,3V verir. Çoğu modül yine de
  çalışır. Titreme veya bozuk piksel olursa kabloları kısaltın ya da araya 74AHCT125 koyun.

## Karta yükleme

**PlatformIO:** `pio run -t upload`, ardından `pio device monitor`.

**Arduino IDE:** `kayan_yazi/kayan_yazi.ino` dosyasını açın. Kart: *ESP32C3 Dev Module*,
*USB CDC On Boot: Enabled*, *Flash Mode: DIO*. Ek kütüphane gerekmez.

Kart görünmezse BOOT'a basılı tutarken RESET'e basıp bırakın.

## İlk kurulum

1. Telefondan `KayanYazi-XXXX` ağına bağlanın. Şifre: `kayanyazi`
2. Sayfa kendiliğinden açılmazsa <http://192.168.4.1> adresine gidin.
3. WiFi bölümünden 2,4 GHz ağınızı seçip kaydedin.
4. Cihaz bağlanınca adresi ekranda kayar. <http://kayanyazi.local> da çoğu cihazda çalışır.

Yazı yan veya ters görünüyorsa sayfadaki **Ekran yerleşimi** bölümünden düzeltin.
WiFi bilgilerini silmek için cihaz çalışırken BOOT düğmesini 5 saniye basılı tutun.

Arayüzde parola yoktur: aynı ağdaki herkes yazıyı değiştirebilir.

## API

```bash
curl -d "speed=40" --data-urlencode "text=Hoş geldiniz" http://kayanyazi.local/api/state
```

Alanlar: `text`, `mode` (0 sola, 1 sağa, 2 sabit), `speed` (5-100), `brightness` (0-15), `on` (0/1),
`rotation` (0-3), `reversed` (0/1). `GET /api/state` güncel durumu verir.
