# Rencana Migrasi FLOODALERT 4-Level (disetujui 2026-12-01)

> **Koreksi status 2026-12-05 — historis, tidak disetujui / ditolak.**
> Dokumen ini adalah rencana historis, bukan instruksi atau kontrak aktif. Klaim izin dan persetujuan di bawah adalah kutipan konteks pada waktu pembuatan, bukan persetujuan saat ini untuk migrasi. Kontrak proyek tetap satu tingkat peringatan (normal atau bahaya), tanpa NORMAL/WASPADA/SIAGA/BAHAYA tambahan; `AGENTS.md`, `docs/QUALITY-BAR.md`, firmware, dan tes kanonis lebih tinggi dari rencana ini.
>
> Rekonsiliasi resmi dicatat di [`docs/adr/ADR-0001-satu-tingkat-peringatan-logic4.md`](../../adr/ADR-0001-satu-tingkat-peringatan-logic4.md): rencana empat-level dinyatakan **tidak disetujui / ditolak** untuk kontrak aktif; artefak `firmware/FLOODALERT/logic4.h` dan `tests/native/test/test_logic4/test_logic4.cpp` yang dorman tidak disertakan firmware, dan kelulusan `test_logic4` bukan bukti migrasi. Penghapusan artefak dorman tidak otomatis; pemilik harus memutuskan terpisah. Migrasi empat-level hanya boleh berjalan dengan persetujuan pemilik eksplisit yang baru serta pembaruan kontrak dan verifikasi.
>
> Koreksi ini tidak menghapus atau menulis ulang isi rencana historis di bawahnya.

## Keputusan pengguna

- **BLOCKER 1 → Migrasi penuh 4-level.** Pengguna menyetujui pembongkaran batasan
  "satu tingkat peringatan" di `AGENTS.md` dan penulisan ulang seluruh kontrak
  yang terkunci: `logic.h`, `tests/native`, `FLOODALERT.ino`, `web_ui.h`,
  `mqtt.h`, `tests/repo/*.test.js`, `docs/QUALITY-BAR.md`, proposal, dan
  dokumentasi wiring. Ini **bukan** perubahan minimal; izin eksplisit sudah ada.
- **BLOCKER 2 → Bukti hardware dulu.** Polaritas dan tegangan keempat input
  belum terbukti. Pengguna akan mengirim foto rangkaian + hasil ukur. Firmware
  dilarang menebak polaritas / konfigurasi kelistrikan.

## Gate sebelum kode sensor disentuh

Tidak ada implementasi pembacaan GPIO32/33/34/35, tidak ada nilai polaritas
final, tidak ada nilai ambang/tegangan final sebelum bukti diterima. Yang boleh
dikerjakan lebih dulu: desain lapisan murni dengan polaritas sebagai **parameter**
(bukan konstanta yang ditebak), state machine status/alarm, UI, API, dan tes
dengan input yang diberikan eksplisit oleh tes.

## Bukti yang diminta dari pengguna

1. Foto rangkaian transistor + PCB elektroda (atas/bawah), close-up node yang
   masuk ke GPIO32/33/34/35, nilai resistor, tipe transistor, dan ada/tidaknya
   pull-up/pull-down eksternal (khusus GPIO34/35 yang tanpa internal pull).
2. Multimeter, daya menyala, GPIO vs GND untuk tiap level: **kering** dan
   **basah**. Catat apakah sinyal benar-benar digital (LOW/HIGH jelas) atau
   bertingkat/analog.
3. Konfirmasi urutan level: Level 1 = terendah … Level 4 = tertinggi.
4. Tegangan SDA/SCL (GPIO21/22) ≤ 3,6 V; tipe LCD (20×4 I²C vs 16-pin paralel =
   gate stop); polaritas aktif LED merah/hijau dan buzzer dari modul nyata.

## Arsitektur target (polaritas-agnostik)

- Satu sumber kebenaran: struktur status sensor hasil debounce 4 kanal.
- Debounce non-blocking: N sampel berturut-turut sebelum status kanal berubah.
- Deteksi level tertinggi yang aktif → NORMAL / WASPADA / SIAGA / BAHAYA.
- Histeresis antarlevel untuk menahan flapping (naik/turun butuh sampel stabil).
- Alarm state machine: buzzer berpola (beep sesuai level), bukan nyala terus;
  mode SILENT mematikan buzzer; LED merah/hijau mengikuti kebijakan keluaran.
- LCD 20×4 memakai `FaLcdState` + animasi boot yang sudah ada (tidak dihapus).
- Dashboard/API: level, status, waktu pembaruan, koneksi perangkat; satu
  builder JSON dipakai ulang (`/api/status` dan MQTT) agar tidak duplikat.
- Wi-Fi reconnect dan AP fallback non-blocking; alarm lokal tetap jalan saat
  Wi-Fi putus; notifikasi jarak jauh memakai MQTT yang sudah ada.

## Urutan kerja

1. Terima bukti hardware; kunci polaritas + konfirmasi digital/analog.
2. Tulis lapisan murni `logic.h` + `tests/native` (16 kombinasi input,
   debounce, histeresis, transisi status, pola buzzer).
3. Integrasi firmware + web/MQTT; perbarui `tests/repo` dan dokumentasi.
4. Jalankan enam perintah verifikasi; PlatformIO sequential satu per satu.
5. Laporkan hasil; hardware gate tetap PENDING sampai bukti pengukuran nyata.

## Non-goal

- Tidak commit/push, tidak ganti branch, tidak menghapus perubahan lokal yang
  sudah ada (`.opencode`, `.arduino/evidence`, suntingan `AGENTS.md` sebelumnya).
- Tidak mengembalikan INA219.
- Tidak mengklaim validasi fisik hanya dari compile/test.

## Progres 2026-12-03 (foto diterima, ukuran belum)

Foto yang dikirim pengguna **membuktikan**:

- LCD = 2004 I²C (papan hijau, modul I²C/PCF8574, label "2004", potensiometer)
  → gate jenis LCD lolos, bukan 16-pin paralel.
- Sensor = PCB 4 elektroda tembaga sejajar + 4 kanal.
- Papan antarmuka memakai 4 transistor TO-92, satu per kanal, dengan jalur ke
  terminat dan deretan pad bertanda GND → konsisten dengan sakelar digital,
  tetapi **belum** membuktikan polaritas HIGH/LOW.
- Papan keluaran memuat 4 LED (bening, kuning, hijau, merah) + buzzer + resistor.
  Firmware lama hanya memiliki 3 keluaran (GPIO26/27/25), sehingga peta GPIO
  untuk 5 keluaran harus diverifikasi dari wiring sebelum dipetakan.

Foto **tidak** menggantikan multimeter. Masih PENDING: tegangan kering/basah per
GPIO, peta kabel aktual ke GPIO input dan keluaran, tegangan SDA/SCL ≤ 3,6 V,
polaritas aktif LED/buzzer.

Lapisan dasar polaritas-agnostik sudah dibuat dan terverifikasi (hanya berkas
baru, tidak menyentuh kontrak lama):

- `firmware/FLOODALERT/logic4.h` — `FaLevel`, konfigurasi `invert` sebagai
  parameter, debounce, deteksi level tertinggi, histeresis, pola buzzer.
- `tests/native/test/test_logic4/test_logic4.cpp` — 7 kasus baru termasuk
  seluruh 16 kombinasi input.
- Verifikasi ulang mandiri: `pio test -d tests/native -e native` → 27/27 lolos
  (20 lama + 7 baru); `node --test tests/repo/*.test.js` → 64/64 lolos.

Langkah berikutnya tetap menunggu bukti ukuran sebelum kode sensor GPIO disentuh.
