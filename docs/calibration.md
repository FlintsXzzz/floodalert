# Prosedur Kalibrasi FLOODALERT

Semua angka di bawah harus berasal dari pengukuran nyata. Firmware memakai nilai
contoh hanya sebagai titik awal; jangan menganggapnya hasil kalibrasi. Catat
setiap pembacaan di proposal Lampiran 1–3 sebelum menentukan ambang akhir.

## 1. Pemeriksaan LCD dan bus I²C

1. Foto bagian belakang LCD. Modul dengan adapter I²C memakai SDA/SCL; modul
   paralel 16 pin adalah **gate stop** — jangan membuat variasi firmware kedua.
2. Ukur tegangan SDA dan SCL terhadap GND. Pull-up 5 V harus diturunkan ke
   ≤3,6 V (adapter 3,3 V, lepas pull-up 5 V, atau penggeser level).
3. Pindai alamat I²C dari Serial Monitor. Catat alamat LCD (umumnya 0x27/0x3F).
   Alamat tidak boleh bentrok.

## 2. Kalibrasi ambang air dan histeresis

1. Siapkan wadah transparan dan sensor pada ketinggian batas yang ditandai.
2. Catat pembacaan ADC ESP32 (GPIO34) dalam kondisi kering dan setelah air
   menyentuh sensor, minimal lima kali naik-turun.
3. Tentukan `SENSOR_ON` dari pembacaan saat air terdeteksi. Tetapkan
   `SENSOR_OFF` lebih rendah dengan selisih 10–20% dari `SENSOR_ON` agar status
   tidak berkedip di sekitar batas.
4. Isi nilai hasil kalibrasi ke konfigurasi firmware dan verifikasi ulang lima
   kali naik-turun. Hanya ada satu tingkat peringatan: aman atau bahaya.
   (Mode 4-level memakai jalur digital terpisah — lihat §7.)
5. Jika sensor terbaca terbalik (logika modul berbeda), aktifkan
   `FLOODALERT_SENSOR_INVERT` saat kompilasi dan ulangi langkah 2–4.

Ambang `SENSOR_ON`/`SENSOR_OFF` adalah **nilai ADC mentah** hasil pengukuran,
bukan voltase. Field `sensor_v` di `/api/status`, LCD, dan MQTT hanya
informasional: firmware memetakan ADC ke rentang ≈150–3100 mV (`ADC_11db`
ESP32, menurut dokumentasi Espressif) melalui makro `FA_ADC_MIN_MV` dan
`FA_ADC_MAX_MV` yang bisa ditimpa saat kompilasi bila modul lain dipakai.
Jangan menentukan ambang dari `sensor_v`; tetap pakai pembacaan mentah.
Bacaan yang menempel pada rail ADC (≈0 atau ≈4095) ditandai `sensor_fault`
dan ditampilkan sebagai `SENSOR?`, bukan `AMAN`.

## 3. Pengukuran daya dan energi dengan multimeter

1. Ukur tegangan sumber dan arus rangkaian dengan multimeter pada kondisi normal
   dan kondisi bahaya. Voltmeter dipasang paralel, amperemeter seri.
2. Catat daya `P = V × I` dengan V dalam volt dan I dalam ampere, serta energi
   `E = Σ P·Δt/3600` (Wh) dengan Δt dalam detik.
3. Kabel USB pemrograman harus diputus saat mengukur agar hanya satu sumber 5 V
   yang aktif.
4. Bandingkan energi pada kondisi normal dengan kondisi alarm yang dinyalakan
   terus sebagai baseline penghematan relatif.

## 4. Indikator, buzzer, dan waktu respons

1. Ukur arus LED merah/hijau (resistor 220 Ω) dan pastikan hanya satu LED
   menyala pada satu waktu.
2. Verifikasi polaritas buzzer dari modul nyata: aktif HIGH atau aktif LOW.
3. Catat waktu dari sensor menyentuh air hingga LED merah/buzzer aktif dan LCD
   menampilkan `AIR TINGGI!`, serta waktu kembali ke `STATUS: AMAN`.
4. Ulangi minimal lima kali; laporkan rata-rata dan simpangan baku.

## 5. Checklist sebelum percobaan

| Gate | Cara cek | Hasil |
| ---- | -------- | ----- |
| LCD I²C | Foto bagian belakang + scan alamat | \[Isi\] |
| Tegangan SDA/SCL | Multimeter, ≤3,6 V | \[Isi\] |
| Sumber daya | Satu jalur 5 V; USB diputus saat ukur | \[Isi\] |
| Buzzer | Polaritas sesuai modul | \[Isi\] |
| Ambang | `SENSOR_ON`/`SENSOR_OFF`, gap 10–20% | \[Isi\] |
| Waktu respons | Lima kali naik-turun | \[Isi\] |

Kompilasi yang lolos bukan bukti fisik; semua checklist di atas wajib diisi
sebelum alat dipakai.

## 6. LCD 2004 dan alamat I²C

Sebelum merangkai, periksa bagian belakang LCD: pastikan modul bertanda 2004 dan backpack I²C (SDA/SCL). LCD paralel 16 pin adalah gate stop — hentikan dan minta desain ulang.

1. Hubungkan SDA → GPIO21 dan SCL → GPIO22.
2. Ukur tegangan SDA dan SCL terhadap GND saat bus aktif; keduanya wajib ≤3,6 V. Jika backpack menarik ke 5 V, gunakan penggeser level I²C bidirectional atau susunan 3,3 V terverifikasi. Jangan membuang pull-up berdasarkan dugaan.
3. Nyalakan ESP32 dan baca Serial Monitor: firmware mencetak `Scan I2C:` diikuti alamat yang terdeteksi. LCD umum di 0x27 atau 0x3F.
4. Catat alamat LCD hasil pemindaian ke tabel pengukuran. Status ini tetap PENDING sampai dicatat dari perangkat nyata.

Nilai `SENSOR_ON`/`SENSOR_OFF` tidak boleh diambil dari tegangan hasil konversi ADC; keduanya berasal dari pengukuran basah/kering pada prosedur di atas.

## 7. Verifikasi wiring mode 4-level dengan multimeter

Mode 4-level (`FLOODALERT_MODE_4LEVEL`) membaca empat elektroda digital.
Buzzer dan LED level digerakkan rangkaian transistor di papan indikator —
**ESP32 tidak meng-drive keduanya** — sehingga firmware hanya perlu titik
sadap baca yang aman. Semua langkah di bawah wajib dicatat di tabel; selama
kolom hasil masih kosong, statusnya PENDING dan konfigurasi firmware memakai
komentar `// VERIFIKASI:`.

Papan aktif: **ESP32 MiniKit MH-ET LIVE V2.0** (micro-USB). Pin berlabel
`VCC` = 5 V; `SVP`/`SVN` = GPIO36/39 (input-only); JTAG GPIO12-15;
`SD0`-`SD3`/`CLK`/`CMD` adalah pin flash (dilarang untuk sinyal); hindari pin
strapping GPIO0/2/5/12/15.

Profil pin firmware ada di `pin_profile.h`: default L1-L4 = GPIO32/33/34/35
(strobo di L3 = GPIO34), atau `-DFLOODALERT_PINS_MINIKIT` L1-L4 =
GPIO25/18/27/32 (strobo di L4 = GPIO32). Tabel di bawah menulis kedua profil;
selama wiring belum diukur, jangan menganggap salah satunya benar.

### 7.1 Kontinuitas kabel sensor ke pin ESP32

| Jalur | Kabel | Pin profil default | Pin profil MiniKit | Hasil |
| ----- | ----- | ------------------ | ------------------ | ----- |
| L1 (hijau, jalur terpanjang) | continuity kabel ke header | GPIO32 | GPIO25 | \[Isi\] |
| L2 (kuning) | continuity kabel ke header | GPIO33 | GPIO18 | \[Isi\] |
| L3 (oranye) | continuity kabel ke header | GPIO34 | GPIO27 | \[Isi\] |
| L4 (merah, jalur terpendek) | continuity kabel ke header | GPIO35 | GPIO32 | \[Isi\] |
| COM (cokelat, sepanjang papan) | catat tersambung ke mana | — | — | \[Isi\] |

VERIFIKASI: warna pada tabel ini belum terkonfirmasi dan bertentangan dengan
komentar di firmware (merah=GPIO33, kuning=GPIO35); jangan pilih salah satu
sampai diukur pada §7.

Ukur dengan daya mati. Pastikan tidak ada hubungan pendek antarjalur dan
tidak ada jalur yang tertukar sebelum catu dinyalakan.

### 7.2 Skema sadapan rangkaian transistor ke pin level

Jangan menyadap langsung dari elektroda/basis: sambungan basis–emitor
menjepit tegangan di sekitar 0,7 V, terlalu rendah untuk dibaca sebagai HIGH.
Titik sadap yang direncanakan adalah **kolektor tiap transistor** (sisi LED),
yang kemungkinan aktif-LOW saat basah — tetapi ini asumsi brief, bukan fakta
pengukuran. Firmware memakai `invert=true` untuk asumsi tersebut dengan
komentar `// VERIFIKASI:` sampai polaritas tiap input diukur pada 7.3.

### 7.3 Tegangan di titik sadap dan di pin GPIO

Untuk tiap kanal L1–L4, ukur terhadap GND:

1. Kondisi kering: tegangan kolektor dan tegangan yang sampai di pin GPIO.
2. Kondisi basah (elektroda dicelup): tegangan yang sama.
3. Tegangan catu rangkaian transistor (5 V atau 3,3 V) — catat dari pengukuran,
   bukan dari asumsi label papan.
4. Tegangan SDA/SCL saat bus aktif; keduanya wajib ≤3,6 V (lihat §6).

**Gate:** tegangan di semua pin level wajib ≤3,3 V pada kedua kondisi. Bila
tegangan kolektor melebihi 3,3 V, setiap jalur wajib lewat pembagi tegangan
(misalnya 10 kΩ/20 kΩ) sebelum masuk GPIO; jangan mengandalkan clamp pin.
Pada profil default, GPIO34/GPIO35 input-only tanpa pull internal; pada profil
MiniKit tidak ada pin level yang input-only, tetapi pull tetap belum tentu ada
di rangkaian nyata. Catat resistor pull eksternal yang terpasang. Hasil ukur
polaritas per kanal menentukan nilai `invert` per jalur di `pin_profile.h`;
perbarui komentar `// VERIFIKASI:` menjadi hasil pengukuran setelah dicatat.

### 7.4 Pulsa strobo, urutan level, dan sakelar catu papan

1. **LED strobo (VERIFIKASI):** kanal strobo (profil default: GPIO34 = L3;
   profil MiniKit: GPIO32 = L4) diduga LED strobo biru-merah yang berkedip
   sendiri, sehingga sinyalnya berpulsa — premis ini belum terukur, jangan
   anggap fakta. Pada firmware, kanal strobo dibaca lewat jendela pulsa
   (`FA_PULSE_WINDOW_MS` = 1000 ms): kanal dianggap aktif bila ada sampel
   aktif dalam 1 detik terakhir. Ukur lebar pulsa dan periodenya dengan
   multimeter/assistant mode di titik sadap, catat di tabel, dan sesuaikan
   jendela hanya berdasarkan angka ukur tersebut.
2. **Urutan level:** celup satu elektroda pada satu waktu (L1, lalu L2, dst.)
   dan catat LED mana yang menyala lebih dulu serta GPIO mana yang berubah.
   Pemetaan GPIO→L1..L4 di firmware terpusat pada tabel profil di
   `pin_profile.h`; `level_sampling.h` hanya membaca tabel itu lewat
   `faLevelPins()`/`faLevelStrobeIndex()`. Bila urutan hasil ukur berbeda,
   ubah tabel profil dan samakan `CHANNEL_GPIO_DEFAULT`/`CHANNEL_GPIO_MINIKIT`
   di dashboard — jangan mengubah keduanya secara terpisah. Titik sink remap:
   (1) tabel `faLevelPins()` + indeks strobo di `pin_profile.h`,
   (2) peta dashboard di `dashboard/src/domain/levels.ts`.
   Tes kontrak `tests/repo/firmware.test.js` mengunci kedua profil, urutan
   pin, indeks strobo, dan kesamaan peta dashboard.
3. **Sakelar catu papan OFF:** matikan sakelar yang memutus catu perfboard
   (LED + buzzer) dan amati keempat sadapan. Bila titik sadap mengambang
   terbaca aktif semua, firmware saat ini tidak menandainya sebagai fault —
   pola ini juga muncul bila air nyata mencapai L4,
   jadi bedakan keduanya dari hasil ukur tegangan pada 7.3 sebelum
   menyimpulkan. Bila sadapan terbaca basah palsu saat sakelar OFF,
   pertimbangkan pull-up 10 kΩ ke 3V3 ESP32 di sisi sebelum sakelar pada
   tiap jalur, lalu ukur ulang. Saran ini mengasumsikan polaritas aktif-LOW
   hasil ukur §7.2–7.3; bila polaritas terukur aktif-HIGH, pakai pull-down
   ke GND sebagai gantinya.

### 7.5 Gerbang diskriminator all-active (sense catu papan)

Bagian ini mencatat hasil ukur untuk diskriminator all-active: sense
catu papan ditambah pull sadapan terverifikasi. Diskriminator itu hanya
menambah flag `sensor_fault`; level air dan alarm tidak pernah
diturunkan karenanya. Status bagian ini PENDING selama masih ada sel
`[Isi]`. Baris status selesai hanya ditambahkan pada commit flip
`LEVEL_PULLS_VERIFIED`, dengan bentuk `Status: LENGKAP (<tanggal>)`
sebagai baris tersendiri di akhir bagian ini. Penjaga tes untuk status
itu ditambahkan bersama kode diskriminator; sampai penjaga itu ada,
jangan menambahkan baris status. Jangan menambahkan baris itu sebelum
tabel di bawah lengkap.

A. Topologi COM dan sakelar

| Item | Hasil ukur |
| --- | --- |
| Tujuan COM (net yang terhubung) | `[Isi]` |
| Ikatan COM ke GND ESP32 | `[Isi]` |
| Node yang diputus sakelar catu papan | `[Isi]` |
| Titik sense hilir sakelar (tersedia / tidak) | `[Isi]` |
| Pin spare terpilih dan bukti kontinuitasnya tak terhubung ke net lain | `[Isi]` |
| Revisi persis papan DevKit yang dipakai | `[Isi]` |

B. Keadaan listrik per kanal (dari §7.2–7.3)

| Kanal | Polaritas terukur | Pull existing (nilai + net, atau tidak ada) | Kering: kolektor / GPIO (V) | Basah: kolektor / GPIO (V) |
| --- | --- | --- | --- | --- |
| L1 (default GPIO32 / MiniKit GPIO25) | `[Isi]` | `[Isi]` | `[Isi]` | `[Isi]` |
| L2 (default GPIO33 / MiniKit GPIO18) | `[Isi]` | `[Isi]` | `[Isi]` | `[Isi]` |
| L3 (default GPIO34 / MiniKit GPIO27) | `[Isi]` | `[Isi]` | `[Isi]` | `[Isi]` |
| L4 (default GPIO35 / MiniKit GPIO32) | `[Isi]` | `[Isi]` | `[Isi]` | `[Isi]` |

- Tegangan catu transistor terukur: `[Isi]`
- Semua tegangan GPIO ≤3,3 V pada kering dan basah (lulus/gagal): `[Isi]`

C. Jaringan sense catu papan

- Resistor R_top / R_bot / R_pu / R_prot (nilai terpasang): `[Isi]`
- Tegangan pada pin sense saat papan ON (`V_on`): `[Isi]`
- Tegangan pada pin sense saat papan OFF (`V_off`): `[Isi]`
- Tegangan saat kabel sense putus di sisi ESP32: `[Isi]`
- Backfeed rail papan saat OFF dengan kabel sense terpasang: `[Isi]`
- Pantulan sakelar (durasi terukur): `[Isi]`

D. Baseline papan OFF dan keputusan gerbang

- Perilaku keempat sadapan saat sakelar OFF, sebelum pull: `[Isi]`
- Hasil tes bond COM sementara ke GND ESP32: `[Isi]`
- Perilaku keempat sadapan saat sakelar OFF, sesudah pull: `[Isi]`
- Matriks penerimaan (papan ON/OFF × kering sampai L4 × sense utuh/putus): `[Isi]`
- Keputusan gerbang (lanjut/stop; bandingkan §7.4 butir 3): `[Isi]`

Tata cara:

- Ukur kontinuitas dan resistansi hanya dengan daya mati (§7.1).
- Sebelum sadapan yang belum dikenal menyentuh GPIO, putus dulu
  sambungannya dan pakai catu yang dibatasi arus.
- Pakai satu sumber 5 V yang diatur. Ukur semua tegangan terhadap GND
  yang sama.
- Sesudah pull terpasang, ulangi ukur kering/basah dan gate ≤3,3 V
  (§7.3) sebelum pin disambung kembali permanen.
- Bila papan OFF dan baris fault tampil, artinya belum terverifikasi.
  Pulihkan catu papan untuk mengukur air.
