# FLOODALERT — Antarmuka LCD ASCII 20×4

Dokumen ini menjelaskan antarmuka LCD 2004 (20 kolom × 4 baris) pada firmware
FLOODALERT: urutan layar startup, bahasa desain ASCII, animasi non-blocking,
prioritas keselamatan, dan cara mengujinya. Semua nilai yang ditampilkan berasal
dari pembacaan nyata atau dari status inisialisasi yang sebenarnya terjadi.

## 1. Prinsip yang mengikat

- LCD adalah layar karakter HD44780, bukan layar grafis. Semua teks memakai
  karakter ASCII cetak (`0x20`–`0x7E`): tanpa emoji, Unicode, simbol kotak,
  atau escape ANSI.
- Setiap baris selalu tepat 20 karakter. `faPadRow()` menambah spasi di kanan,
  sehingga karakter lama tidak tertinggal saat teks menjadi lebih pendek.
- LCD tidak pernah mengambil keputusan alarm. Keputusan basah/kering dan
  keluaran GPIO tetap berada di `faWetDecision()` dan `faOutputPolicy()`.
- Prioritas tampilan: **alarm air > sensor rusak > monitor normal > layar info >
  splash/boot dekoratif**.
- Hanya satu level peringatan: `STATUS: AMAN`, `AIR TINGGI!`, atau `SENSOR?`.
  Tidak ada level `WARNING`/`DANGER` tambahan. Mode 4-level (ADR-0002) memakai
  label level pada layar monitor/alarm/fault yang sama tanpa mengubah state
  machine `FaLcdState` maupun prioritasnya.
- Tidak ada `delay()` di `loop()`. Seluruh animasi memakai `millis()` dan aman
  terhadap rollover.
- Alarm dapat mendahului animasi kapan saja; tidak perlu menunggu splash selesai.

## 2. Arsitektur

| Lapisan | Berkas | Isi |
| ------- | ------ | --- |
| Logika murni | `firmware/FLOODALERT/logic.h` | `FaLcdState`, `FaLcdArt`, `faLcdChooseState()`, `faLcdSpinnerChar()`, `faLcdProgressBar()`, `faLcdArtRow()`, `faLcdStateKey()`, `faPadRow()` |
| Renderer | `firmware/FLOODALERT/FLOODALERT.ino` | `refreshLcd()`, `lcdCommitRow()`, `faLcdElapsedMs()`, cache baris, `lcdState` |
| Tes host | `tests/native/test/test_logic/test_logic.cpp` | Geometri ASCII, urutan frame, prioritas state, bilah progres |
| Tes repo | `tests/repo/*.test.js` | Kontrak statis firmware, durasi, batas baris, CI |

`logic.h` sengaja bebas Arduino agar seluruh keputusan tampilan bisa diuji di
host. Renderer tetap di sketch karena bergantung pada objek LCD dan I²C.

### 2.1 Helper utama

- `faPadRow(src, dst, dstSize, width)` — menyalin `src`, memotong bila lebih
  panjang dari `width`, lalu mengisi sisa dengan spasi dan terminator `\0`.
- `faLcdSpinnerChar(ms)` — frame `|`, `/`, `-`, `\` berganti tiap
  `FA_LCD_SPINNER_MS` (150 ms, dalam rentang target 120–250 ms).
- `faLcdProgressBar(dst, dstSize, done)` — membentuk bilah 20 karakter
  `[####..............]`; `done` dibatasi 0–18 karakter `#`.
- `faLcdChooseState(alarm, fault, samplesSeen, setupDone, elapsedMs)` — memilih
  satu state dari timeline; parameter alarm/fault/samples berasal dari logika
  sensor yang sudah ada, bukan dari LCD.
- `faLcdArtRow(art, frame, row)` — mengembalikan satu baris 20 karakter dari
  pustaka seni ASCII (delapan varian).
- `faLcdStateKey(state)` — nama state untuk log Serial; LCD tetap memakai teks
  ASCII pendek.
- `lcdCommitRow(row, padded)` — membandingkan baris dengan cache; hanya
  mengembalikan `true` bila baris benar-benar berubah.

### 2.2 Cache baris

`lcdCache[LCD_ROWS][LCD_COLUMNS + 1]` menyimpan empat baris terakhir dan
`lcdCacheValid` menandakan cache sudah diisi. `refreshLcd()` memanggil
`setCursor(0, baris)` dan `lcd->print()` hanya untuk baris yang berubah. Tidak
ada `lcd.clear()`; perpindahan layar tidak menimbulkan kedip penuh.

## 3. State machine

```text
enum FaLcdState {
  FA_LCD_SPLASH, FA_LCD_LOGO, FA_LCD_BOOT, FA_LCD_DIAGNOSTIC,
  FA_LCD_SENSOR_INIT, FA_LCD_READY, FA_LCD_MONITOR,
  FA_LCD_ALARM, FA_LCD_SENSOR_FAULT
};
```

Urutan keputusan di `faLcdChooseState()`:

1. `alarm` → `FA_LCD_ALARM` (selalu paling awal).
2. `elapsed < FA_LCD_POWER_ON_MS` → `FA_LCD_SPLASH` (layar 1).
3. `elapsed < FA_LCD_SPLASH_MS` → `FA_LCD_LOGO` (layar 2).
4. `!setupDone` → `FA_LCD_BOOT`.
5. `elapsed < FA_LCD_SPLASH_MS + FA_LCD_BOOT_MS` → `FA_LCD_BOOT` (layar 3).
6. `!samplesSeen` → `FA_LCD_SENSOR_INIT`.
7. `fault` → `FA_LCD_SENSOR_FAULT`.
8. Jendela diagnostik → `FA_LCD_DIAGNOSTIC` (layar 4).
9. Jendela ready → `FA_LCD_READY` (layar 5).
10. Sebaliknya → `FA_LCD_MONITOR`.

Sensor rusak diperiksa **setelah** sampel ADC cukup, tetapi **sebelum** layar
diagnostik dan ready. Alarm selalu menang meski animasi baru dimulai.

### 3.1 Timeline

| State | Layar | Mulai (ms) | Durasi |
| ----- | ----- | ---------- | ------ |
| `FA_LCD_SPLASH` | Power on | 0 | 1000 |
| `FA_LCD_LOGO` | ASCII logo | 1000 | 1000 |
| `FA_LCD_BOOT` | Initialization | 2000 | 1000 |
| `FA_LCD_DIAGNOSTIC` | Hardware check | 3000 | 1100 |
| `FA_LCD_READY` | System ready | 4100 | 600 |
| `FA_LCD_MONITOR` | Monitoring | 4700 | terus |

`FA_LCD_SPLASH_MS = 2000` mencakup layar 1 dan layar 2 sehingga tetap berada
dalam target splash 1500–2000 ms. Jika sensor belum tervalidasi layar
`SENSOR INIT` / `SENSOR FAULT` menggantikan diagnostik dan ready.

### 3.2 Durasi dapat diubah

- `FA_LCD_POWER_ON_MS`, `FA_LCD_SPLASH_MS`, `FA_LCD_BOOT_MS`,
  `FA_LCD_DIAG_MS`, `FA_LCD_READY_MS`, dan `FA_LCD_SPINNER_MS` berupa konstanta
  kompilasi di `logic.h`.
- `-DFLOODALERT_BOOT_FAST` mempercepat waktu animasi delapan kali lipat
  (`faLcdElapsedMs()` mengalikan elapsed dengan 8) tanpa mengubah pemeriksaan
  sensor atau alarm.
- `-DFLOODALERT_BOOT_SKIP` langsung memakai elapsed maksimum, sehingga layar
  dekoratif dilewati dan firmware masuk monitoring; state alarm dan fault tetap
  diputuskan lebih dulu.

Kedua flag berguna untuk uji laboratorium dan demonstrasi. Tidak ada yang
mengubah pin, ambang, atau logika alarm.

## 4. Tata letak layar

Setiap blok di bawah sudah tepat 20 karakter per baris; spasi di kanan ditambah
oleh `faPadRow()`.

### 4.1 Power on (~1 detik)

```text
+--------------------+
|                    |
|     FLOODALERT     |
|    SYSTEM START    |
|                    |
+--------------------+
```

### 4.2 ASCII logo (~1 detik)

```text
+--------------------+
|  ____  _     ___   |
| |  __|| |   / _ \  |
| | |_  | |  | | | | |
| |_|   |_|  |_| |_| |
+--------------------+
```

Seni ini diambil dari `faLcdArtRow(FA_ART_WORDMARK, 0, baris)` dan sudah
dicek panjangnya oleh tes native.

### 4.3 Initialization (~1 detik)

```text
+--------------------+
|FLOODALERT v0.2.0   |
|[####..............]|
|INITIALIZING...     |
|PLEASE WAIT |       |
+--------------------+
```

`####` bukan angka palsu: empat segmen hanya menyala bila empat tonggak nyata
tercapai — Wi-Fi/AP aktif (`netState != NET_CONNECTING`), pemindaian I²C
dimulai (`bootPhase >= BOOT_I2C`), ada perangkat I²C terdeteksi
(`i2cDevices > 0`), dan `setup()` selesai (`bootPhase == BOOT_READY`). Bila
LCD tidak terdeteksi, segmen ke-3 tidak menyala.

### 4.4 Hardware check (~1,1 detik)

```text
+--------------------+
|HARDWARE CHECK      |
|ESP32       : OK    |
|LCD 2004    : OK    |
|SENSOR      : CHECK |
+--------------------+
```

`ESP32 : OK` hanya berarti kode sudah berjalan pada ESP32. Baris LCD memakai
`lcdOk ? "OK" : "NO"` dari hasil probing I²C nyata. `SENSOR : CHECK` tidak
pernah diganti `OK` secara otomatis; status sensor ditentukan oleh validasi ADC.

### 4.5 System ready (~0,6 detik)

```text
+--------------------+
|FLOODALERT ONLINE   |
|SYSTEM READY        |
|MONITORING WATER    |
|STATUS: STANDBY     |
+--------------------+
```

Layar ini hanya muncul bila inisialisasi dan validasi sensor berhasil. Bila
sensor tidak valid, layar `SENSOR FAULT` yang ditampilkan.

### 4.6 Monitoring normal

```text
+--------------------+
|FLOODALERT SYSTEM   |
|STATUS: AMAN        |
|ADC:1763  V:1.98    |
|MODE:auto           |
+--------------------+
```

ADC dan tegangan adalah pembacaan langsung; tidak ada nilai contoh di firmware.

### 4.7 Alarm air tinggi

```text
+--------------------+
|!!! WATER ALERT !!! |
|STATUS: AIR TINGGI! |
|ADC:1880  V:2.47    |
|ALARM: ON           |
+--------------------+
```

### 4.8 Sensor rusak

```text
+--------------------+
|!! SENSOR FAULT !!  |
|STATUS: SENSOR?     |
|ADC: INVALID        |
|CHECK SENSOR WIRE   |
+--------------------+
```

LED hijau tetap padam; buzzer hanya menyala bila ada keputusan alarm air nyata.

### 4.9 Inisialisasi sensor (saat sampel belum cukup)

```text
+--------------------+
|    SENSOR INIT     |
|  MEDIAN-5 FILTER   |
|SAMPLES:3/5         |
|     WAITING...     |
+--------------------+
```

Jumlah sampel berasal dari `adcWindow.count`, bukan perkiraan; nilai sensor
memakai median `adcWindow.samples`, dan `raw` hanya diperbarui bila
`faSampleWindowReady(&adcWindow)` true.

## 5. Bahasa desain ASCII

Ciri visual: retro-industrial terminal, huruf kapital, simetri, format padat,
status paling menonjol. Spinner dan bilah progres memakai `| / - \` dan
`# . [ ]` — semuanya ASCII standar HD44780.

Delapan varian seni tersedia lewat `faLcdArtRow()`:

| Varian | Kegunaan |
| ------ | -------- |
| `FA_ART_WORDMARK` | Logo FLOODALERT pada layar 2 |
| `FA_ART_WAVE` | Animasi ombak air (dua frame) |
| `FA_ART_RADAR` | Sapuan radar (dua frame) |
| `FA_ART_LOADING` | Pemuatan generik (dua frame) |
| `FA_ART_SENSOR` | Deteksi sensor (dua frame) |
| `FA_ART_WARNING` | Peringatan awal (dua frame) |
| `FA_ART_FAULT` | Kerusakan sistem |
| `FA_ART_EMERGENCY` | Kondisi darurat |

Semua varian sudah diuji: empat baris, masing-masing 20 byte, semua byte
berada di rentang `0x20`–`0x7E`. Varian yang tidak dipakai pada layar keselamatan
tidak mengubah pesan `STATUS: ...` yang sudah ditentukan.

## 6. Animasi dan waktu

| Elemen | Nilai | Keterangan |
| ------ | ----- | ---------- |
| Power on | 1000 ms | Layar 1 |
| Logo | 1000 ms | Layar 2 |
| Splash total | 2000 ms | Layar 1 + 2 |
| Initialization | 1000 ms | Layar 3 |
| Hardware check | 1100 ms | Layar 4 |
| Ready | 600 ms | Layar 5 |
| Spinner | 150 ms/frame | Target 120–250 ms |
| Refresh animasi | 150 ms | `LCD_ANIM_MS` |
| Refresh normal | 1000 ms | `LCD_REFRESH_MS` |

Waktu dihitung dari akhir `setup()` (`lcdBootMs`), sehingga animasi benar-benar
terlihat setelah inisialisasi WiFi/LCD yang memang memakan waktu. `millis() -
lcdBootMs` dan pembagian pada spinner aman terhadap rollover `unsigned long`.

## 7. Arti diagnostik

| Teks | Arti |
| ---- | ---- |
| `ESP32 : OK` | Firmware berjalan; bukan bukti pengukuran listrik |
| `LCD 2004 : OK` | LCD merespons probing I²C pada alamat yang terdeteksi |
| `LCD 2004 : NO` | LCD tidak merespons; alamat tidak dikarang |
| `I2C : n DEVICE(S)` | Jumlah perangkat hasil pemindaian nyata |
| `SENSOR : CHECK` | Validasi ADC sedang berjalan atau belum lolos |
| `SENSOR?` / `ADC: INVALID` | Pembacaan tidak valid; bukan kondisi aman |
| `N/A` (dashboard) | Pengukuran tidak tersedia; bukan nol |

Alamat I²C tidak pernah ditulis tetap di layar diagnostik: firmware memakai
alamat hasil probing (0x27 atau 0x3F bila memang terdeteksi).

## 8. Transisi dan prioritas

- Alarm air langsung menggantikan layar mana pun, termasuk logo; setelah alarm
  hilang, refresh berikutnya kembali ke state yang sesuai waktu.
- Sensor fault menggantikan diagnostik/ready/monitor, tetapi tidak dilaporkan
  sebagai `AIR TINGGI!`.
- `SENSOR INIT` diprioritaskan saat `!faSampleWindowReady(&adcWindow)`, walaupun
  nilai fault sudah diketahui, agar pengguna melihat alasan (sampel belum cukup).
- Tidak ada transisi yang memanggil `lcd.clear()` atau menulis seluruh layar.

## 9. Integrasi dengan loop

`loop()` tetap menjalankan `server.handleClient()`, `otaHandle()`,
`mqttLoop()`, pengambilan lima sub-sampel ADC, `sampleSensor()`, dan
`sampleHistory()` tanpa tertunda oleh animasi. `refreshLcd()` hanya dipanggil
tiap 150 ms saat animasi dan tiap 1000 ms saat monitoring. Tidak ada `delay()`
di dalam `loop()`.

## 10. Karakter khusus (CGRAM) — opsional

HD44780 menyediakan delapan slot CGRAM. Firmware tidak memakai salah satunya;
semua pesan punya padanan ASCII. Bila kemudian ditambahkan ikon, slot harus
dokumentasikan. Fallback ASCII tetap wajib: bila CGRAM gagal
ditulis atau LCD diganti, teks tetap terbaca tanpa ikon. Fallback ASCII
wajib tetap tersedia pada setiap layar.

## 11. Pengujian

### Tes runtime host (`pio test -d tests/native -e native`)

- Padding 20 karakter untuk string pendek, pas, panjang, kosong, dan buffer
  NULL.
- Urutan spinner `| / - \` serta frame dekat `ULONG_MAX`.
- Prioritas state: alarm > fault > monitor > info > splash/boot, lengkap dengan
  batas waktu 1000/2000/3000/4100/4700 ms.
- Geometri delapan varian seni ASCII dan bilah progres empat langkah nyata.

### Tes statis repo (`node --test tests/repo/*.test.js`)

- `LCD_COLUMNS = 20`, `LCD_ROWS = 4`, empat `setCursor(0, n)` dan empat
  `faPadRow()` di `refreshLcd()`.
- Konstanta `FA_LCD_SPLASH_MS` 1500–2000 ms dan `FA_LCD_SPINNER_MS` 120–250 ms.
- `loop()` tanpa `delay()`; tidak ada Unicode dalam literal `refreshLcd()`.
- `refreshLcd()` tidak memanggil `faOutputPolicy()`, `faWetDecision()`, atau
  `digitalWrite()`.
- Layar startup memuat kelima pesan yang diminta, bilah progres memakai empat
  tonggak nyata, dan CI tidak lagi memasang pustaka INA219.

Tes statis membuktikan kontrak sumber, bukan tampilan pada modul fisik.

## 12. Batasan

- Belum ada pengujian pada modul LCD 2004 fisik: gate hardware tetap PENDING.
- Jenis LCD (I²C atau paralel 16 pin) harus dicek dari foto bagian belakang
  sebelum merangkai. LCD paralel 16 pin adalah gate stop.
- Tegangan SDA/SCL harus ≤3,6 V sebelum masuk GPIO ESP32.
- Versi yang ditampilkan adalah versi nyata repositori (`v0.2.0`), bukan angka
  yang dipilih untuk estetika.
- Pratinjau di `docs/monitor-preview.html` bersifat ilustratif; nilainya bukan
  hasil pengukuran.
