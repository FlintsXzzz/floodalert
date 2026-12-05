# Fase 0 — Peta migrasi 4-level FLOODALERT (rencana, menunggu persetujuan)

Status: Fase 0 selesai; Fase 1–3 **disetujui pemilik (5 Des 2026, buzzer = hardware
papan, ESP32 tidak men-drive GPIO25) dan sudah diimplementasikan** — lihat
[ADR-0002](../../adr/ADR-0002-mode-4level-di-balik-flag.md). Sisa yang menunggu
hanya pengukuran hardware (`docs/calibration.md` §7). Sumber: master prompt `opencode-prompt-floodalert.md` (5 Des),
pemetaan `FLOODALERT.ino`/`logic.h`/`logic4.h`/`web_ui.h`/`mqtt.h`, tes native+repo,
dan lampiran dashboard/3D Rev B.

## Temuan utama

1. `logic4.h` (157 baris, bebas Arduino) memang dorman: hanya di-include
   `tests/native/test/test_logic4/test_logic4.cpp`. `FLOODALERT.ino` tidak
   meng-include-nya; `FLOODALERT_MODE_4LEVEL` belum ada di mana pun.
2. API `logic4.h`: enum `FaLevel` (NORMAL/WASPADA/SIAGA/BAHAYA), `faInputActive`
   (invert per input), `faDebouncer`/`faDebUpdate`, `faHighestActiveLevel`,
   `faLevelHysteresis`, `faAlarmOutputs` (SIAGA 200/800 ms, BAHAYA 300/300 ms).
   **Belum ada** deteksi fault "elektroda kering di bawah yang basah" dan belum ada
   renderer layar LCD/bar `[##--]` — keduanya harus dibuat baru (murni, di `logic4.h`).
3. Konflik kontrak mengikat: `AGENTS.md:41` "Satu tingkat peringatan saja" dan
   [`ADR-0001`](../../adr/ADR-0001-satu-tingkat-peringatan-logic4.md) menyatakan
   migrasi 4-level **memerlukan persetujuan eksplisit pemilik yang baru** (alternatif B);
   rencana 2026-12-01 sudah ditandai historis/ditolak. Workstream paralel
   `2026-12-05-implicit-state-machines` juga mengunci "tidak ada kunci baru di
   /api/status" pada berkas yang sama (`logic.h`, `FLOODALERT.ino`) — urutan kerja
   kedua jalur ini harus disepakati dulu.
4. `/api/status` saat ini tepat 20 kunci (`buildStatusJson`, `FLOODALERT.ino:570-596`);
   kunci baru Fase 2 wajib memperbarui `tests/repo/firmware.test.js` (EXPECTED_KEYS),
   teks "20 kunci" di `AGENTS.md`/`docs/QUALITY-BAR.md`/`hygiene.test.js`, dan anggaran
   `STATUS_BUF=1200` + payload MQTT 1400.
5. Flag build tanpa env baru: `platformio.ini` wajib tepat 4 env (`mqtt.test.js:62-68`),
   jadi `FLOODALERT_MODE_4LEVEL` diteruskan per-build
   (`PLATFORMIO_BUILD_FLAGS` / arduino-cli `--build-property`), bukan env kelima.
   Mode 1-level tetap default.

## Rencana Fase 1 — firmware di balik flag (setelah persetujuan)

| Berkas | Perubahan |
|---|---|
| `firmware/FLOODALERT/logic4.h` | Tambah `faFaultGap(active[4])` (kering-di-bawah-basah) + helper bar LCD; tes dulu |
| `firmware/FLOODALERT/FLOODALERT.ino` | `#include "logic4.h"` di balik flag; `PIN_LEVEL1..4=32..35`; `pinMode(INPUT)` + `FaInputConfig{invert}` dengan komentar `// VERIFIKASI:`; sampling digitalRead → debounce 3×50 ms → level tertinggi → fault; layar level ≤20 kolom; buzzer pola `faAlarmOutputs` **hanya bila** buzzer terkonfirmasi milik ESP32 |
| `tests/native/test/test_logic4/` | Kasus fault-gap, integrasi 4 kanal, pemotongan teks LCD 20 kolom |

Yang tidak disentuh: LED level L1–L4 (tidak pernah di-drive ESP32), `web_ui.h`,
`mqtt.h`, `logic.h`, NVS 1-level, `loop()` tetap tanpa `delay()`.

## Rencana Fase 2 — `/api/status` untuk dashboard

Tambah kunci `device_id, online, water_level, sensors{level_1..4}, status,
timestamp, wifi{mode,ssid,rssi}, firmware, ip` pada `buildStatusJson` di balik mode
4-level (di 1-level bentuk lama tetap). Dashboard lampiran sudah mengharapkan bentuk
ini persis (`parseStatus.ts` menolak payload tanpa `sensors`); `FLOODALERT Monitor.html`
adalah build single-file dashboard yang sama, bukan demo terpisah. Endpoint
`/api/levels?since=` yang di-fetch dashboard bersifat opsional (halaman History
mentoleransi ketiadaannya) — di luar kontrak Fase 2 kecuali diputuskan lain.

## Risiko

- Tegangan kolektor >3,3 V ke GPIO32–35 = wajib pembagi tegangan; jangan diasumsikan aman.
- Tes repo bersifat teks mentah (tanpa preprocessor): kode di balik `#if` tetap
  terhitung regex, dan string 1-level (`faOutputPolicy(`, `faLcdChooseState(...)`,
  panggilan ADC GPIO34) harus tetap ada di sumber.
- Working tree sudah kotor dari sesi sebelumnya (22 modified + 11 untracked saat
  pemetaan); Fase 1 harus bekerja di atasnya dengan sadar, tanpa reset/commit.

## Cara menguji (Fase 1–3)

1. `pio test -d tests/native -e native` (fault, debounce, polaritas, LCD 20 kolom).
2. Build dua mode: default (tanpa flag) dan `-DFLOODALERT_MODE_4LEVEL` via
   `PLATFORMIO_BUILD_FLAGS` / arduino-cli `--build-property`; verifikasi
   `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` tetap hijau.
3. `node --test tests/repo/*.test.js` setelah memperbarui kunci kontrak.
4. Perintah lengkap tetap enam perintah `docs/QUALITY-BAR.md`; hardware gate hanya
   lulus dengan pengukuran nyata (bukan kompilasi).

## Keputusan yang menunggu pemilik

1. **Persetujuan Fase 1 + amendemen ADR-0001** (alternatif B): menyetujui migrasi
   4-level di balik flag sekaligus menggantikan kunci "satu tingkat" di `AGENTS.md`.
2. **Buzzer dan titik sadap** (dari 7 poin "BELUM diketahui" master prompt): pemilik
   buzzer (hardware vs GPIO25), titik sadap kolektor per transistor, tegangan
   kolektor kering/basah, polaritas per input, COM ke mana, pull eksternal GPIO34/35,
   dan tegangan SDA/SCL. Sampai diukur, semua konstanta memakai komentar
   `// VERIFIKASI:` dan ESP32 tidak men-drive buzzer.
3. Di luar Fase 1: apakah dashboard React dan pohon CadQuery Rev B (teks saja,
   tanpa biner ~75 MB) masuk repo — keputusan terpisah, tidak menghalangi Fase 1.
