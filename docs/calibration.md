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
