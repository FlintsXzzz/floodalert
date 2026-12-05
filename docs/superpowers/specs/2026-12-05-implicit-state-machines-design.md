# Desain: konsolidasi mesin status implisit FLOODALERT

Status: disetujui 2026-12-05 (termasuk keputusan B-lite Task 7);
diimplementasikan di branch `feat/implicit-state-machines`, belum digabung
ke main. Lihat bagian "Status implementasi" di bawah.

## Intent

FLOODALERT sudah berjalan, tetapi keputusan yang berubah terhadap waktu masih
tersebar sebagai kombinasi boolean, timestamp, dan cabang `if` di
`FLOODALERT.ino`. LCD sudah memakai mesin status murni `FaLcdState`; mesin lain
belum punya nama, transisi, atau bukti uji yang setara.

Tujuan desain ini adalah membuat seluruh mesin status implisit dapat dibaca,
diuji, dan diubah oleh manusia maupun agen, tanpa mengubah perilaku alarm,
kontrak API, tampilan LCD, atau gate fisik. Prinsipnya: satu tujuan sederhana
(normal atau bahaya), satu tempat untuk keputusan murni, dan `.ino` hanya
menyambungkan waktu, perangkat keras, dan jaringan.

## Status implementasi (2026-12-05)

Inventaris di bawah diverifikasi terhadap `firmware/FLOODALERT/` dan `tests/`
pada 2026-12-05 dan masih akurat, dengan satu koreksi: OTA tidak memiliki
callback terdaftar; lifecycle-nya implisit lewat `ArduinoOTA.begin()` dan
`handle()` (baris 12 tabel inventaris diperbarui). Ekstraksi pada desain ini
**belum diimplementasikan**: belum ada `faNext*`, tipe state baru untuk alarm,
sensor, jaringan, persistensi, auth, OTA, atau MQTT, atau `fa...StateKey()`
baru — yang ada hanya `faLcdStateKey` (LCD) dan `faModeKeyFor` (mode) yang
memang sudah ada sebelumnya. Transisi masih berada di tempat semula: sensor
fault dan tahan alarm inline di `sampleSensor()` pada `FLOODALERT.ino`,
`NetState` dan `BootPhase` tetap enum di `.ino`, `persistState()` dan
`authFailures`/`authBlockedUntilMs` tetap di `.ino`. Seluruh task pada plan
pendamping masih belum dicentang dan belum dieksekusi di bawah desain ini;
perubahan working tree utama lain di luar branch ini berada di luar
cakupan desain ini, tidak mengubah non-goals di bawah, dan bukan bukti
fase desain selesai. Sinkronisasi tabel transisi ke `codemap.md` (Task 9–10
plan) juga belum dikerjakan.

Keputusan Task 7 OTA (2026-12-05): **B-lite** — callback `onStart`/`onEnd`/
`onError` flag-only, tanpa `onProgress`; keadaan `disabled`/`idle`/
`in_progress`/`error`. Detail pada Keputusan desain dan plan Task 7.
Keputusan ini belum diimplementasikan.

Pembaruan implementasi (2026-12-05, branch `feat/implicit-state-machines`):
paragraf status di atas adalah snapshot sebelum implementasi. Pada branch
ini ekstraksi Task 2–8 sudah terimplementasi dengan tes transisi per mesin
di `tests/native`, LCD/Boot terverifikasi dipertahankan (Task 9), dan kunci
state + sinkronisasi codemap dikerjakan pada Task 10. Sisa pekerjaan pada
branch ini adalah verifikasi penuh Task 11; hardware gate OTA (satu
putaran update nyata) tetap terpisah dan belum diklaim. Branch belum
digabung ke main.

## Goals

- Mendata seluruh mesin status implisit dan membedakan mana yang perlu
  diekstrak, mana yang sudah memadai, dan mana yang hanya gate/derivasi.
- Memberi nama state dan transisi yang deciding keselamatan atau tampilan.
- Memindahkan keputusan transisi murni ke `logic.h` agar dapat diuji di host.
- Menjaga `loop()` non-blok, keluaran aman saat timeout, dan prioritas LCD yang
  sudah berlaku.
- Menambah nama state yang dapat dibaca di Serial untuk DX/AX, tanpa menambah
  kunci `/api/status`.
- Menjaga pengalaman pengguna tetap sederhana: tidak ada level peringatan baru,
  layar baru, atau label bantu yang membuat antarmuka lebih ramai.

## Non-goals

- Tidak menambah level WARNING/DANGER, mode baru, atau layar LCD baru.
- Tidak mengubah ambang, nilai NVS, peta pin, string LCD 20 karakter, atau
  kontrak `/api/status` tepat 20 kunci.
- Tidak mengubah endpoint, metode POST-only, `faOriginAllowed`, token, cookie,
  OTA, atau discovery MQTT yang sudah ada.
- Tidak membuat mesin status universal berbasis tabel untuk semua hal.
- Tidak mengubah `logic4.h`, `docs/QUALITY-BAR.md`, proposal, RAB, placeholder,
  atau gate perangkat keras.
- Tidak mengklaim verifikasi fisik dari compile atau tes host.

## Anti-goals

- Satu “god state machine” yang menggabungkan sensor, jaringan, auth, dan UI.
- Abstraksi yang menambah alokasi dinamis, callable runtime, atau tabel fungsi.
- Refactor yang mengubah urutan efek samping, timeout, atau nilai default.
- Menghapus tes lama agar kode baru lolos.
- Menambah teks bantuan di LCD atau web untuk menjelaskan state yang seharusnya
  sudah jelas dari layout.

## Constraints

- `logic.h` tetap bebas Arduino dan dapat dikompilasi di `tests/native`.
- `loop()` tetap tanpa `delay()`; semua waktu memakai selisih `unsigned long`
  yang aman terhadap rollover.
- Enam perintah di `docs/QUALITY-BAR.md` tetap definisi selesai; env PlatformIO
  dijalankan berurutan.
- Kontrak tes repo dipertahankan: peta pin, kunci NVS, 20 kunci status,
  `ACTION_GATE_MS = 300UL`, literal HTML, guard MQTT, dan empat env PlatformIO.
- LCD tetap memakai `FaLcdState` dan `faLcdChooseState`; alarm tidak boleh
  bergantung pada LCD.
- Setiap baris LCD tetap tepat 20 karakter ASCII.
- UI/UX tetap milik `@designer`; desain ini hanya menetapkan batas dan niat.

## Inventaris mesin status

| # | Mesin | Bukti saat ini | Bentuk | Keputusan |
|---|-------|----------------|--------|-----------|
| 1 | Jendela sampel sensor | `FaSampleWindow` | mengisi -> siap | pertahankan helper; bukan FSM baru |
| 2 | Basah/kering histeresis | `faWetDecision`, `wasWet` | kering <-> basah | pertahankan fungsi murni; beri nama state |
| 3 | Tahan alarm | `alarmOn`, `lastWetMs`, `delayS` | idle -> aktif -> tahan -> idle | ekstrak transisi murni |
| 4 | Gangguan sensor | `faSensorValid` | valid <-> fault | ekstrak transisi murni |
| 5 | Mode operasi | `FA_MODE_AUTO/SILENT/TEST` | auto -> silent -> test | sudah eksplisit; pertahankan |
| 6 | Layar LCD | `FaLcdState`, `faLcdChooseState` | 9 layar | sudah eksplisit; jangan diubah |
| 7 | Boot | `BootPhase`, `setupDone` | wifi -> i2c -> ready | beri nama state dan key |
| 8 | Jaringan | `NetState` | connecting -> STA / AP | ekstrak transisi murni |
| 9 | Persistensi NVS | `persistState`, `SAVE_MS` | bersih -> kotor -> simpan | ekstrak transisi murni |
| 10 | Backoff auth | global `authFailures`/`authBlockedUntilMs` | terbuka -> tertahan -> terbuka | ekstrak transisi murni |
| 11 | Gate aksi | `lastActionMs`, `ACTION_GATE_MS` | izin / tunggu | pertahankan gate; bukan FSM |
| 12 | Sesi OTA | `begin()`/`handle()` tanpa callback terdaftar | idle -> listen -> update -> reboot | B-lite: `onStart`/`onEnd`/`onError` flag-only; beri state dan key |
| 13 | MQTT | `mqttEnabled`, backoff | off -> backoff -> connect -> connected | ekstrak transisi murni |
| 14 | Riwayat | ring `HistSample` | mengisi -> siap | pertahankan buffer; bukan FSM |

Catatan: `faOutputPolicy` adalah fungsi kombinasional, bukan mesin status.
`faOutputPolicy` tetap satu-satunya tempat kebijakan merah/hijau/buzzer.
Provisioning sandi AP adalah langkah satu kali, bukan mesin berulang.

## Approaches

1. **Transisi murni per mesin di `logic.h` (dipilih).**
   Hanya mesin dengan transisi tidak sepele yang mendapat tipe state dan fungsi
   `faNext...`. `.ino` tetap memiliki waktu, I/O, NVS, WiFi, dan OTA. Buffer,
   gate, mode, LCD, dan boot yang sudah memadai tidak dipaksa menjadi FSM baru.
   Kelebihan: diff kecil, dapat diuji di host, tidak menambah dependensi.
   Kekurangan: beberapa tipe state baru dan pemetaan key perlu dijaga.

2. **Satu mesin status tabel untuk semua.**
   Semua state, event, dan aksi masuk satu tabel. Kelebihan: satu tempat.
   Kekurangan: mencampur periodik, event, dan one-shot; sulit dibaca; menambah
   abstraksi runtime; berisiko mengubah urutan efek samping. Tidak dipilih.

3. **Dokumentasi dan key saja, tanpa ekstraksi.**
   Cukup menamai state di komentar dan log. Kelebihan: perubahan paling kecil.
   Kekurangan: transisi tetap tidak teruji dan mudah melenceng. Tidak dipilih.

## Keputusan desain

### Batas kepemilikan

- `logic.h`: tipe state, transisi murni, predikat, dan key untuk log.
- `FLOODALERT.ino`: waktu `millis()`, pembacaan ADC, NVS, WiFi, OTA, MQTT,
  pemanggilan transisi, dan penerapan keluaran.
- `web_ui.h`: hanya tampilan; tidak menyimpan state keputusan.
- `tests/native`: bukti transisi, timeout, rollover, dan safe state.
- `tests/repo`: kontrak yang tidak boleh berubah.

### Mesin yang diekstrak

- **Alarm:** state idle/aktif/tahan; input `wet`, `mode`, `delayS`, `now`;
  output `alarm`. Semantik saat ini dipertahankan: `FA_MODE_TEST` atau `wet`
  mengaktifkan alarm; alarm dilepas hanya setelah `delayS` ms sejak `wet`
  terakhir. Sensor fault tidak menghapus alarm yang sudah dipicu dan tidak
  menyalakan alarm baru; fault tetap terlihat di LCD/status dan hanya menekan
  indikasi AMAN. Waktu memakai unsigned subtraction rollover-safe; tidak ada
  safe-state baru yang mengubah keluaran.
- **Gangguan sensor:** state valid/fault; input `raw`; output `sensorFault`.
  Fault tidak boleh menyalakan alarm; merah hanya untuk alarm.
- **Jaringan:** state connecting/STA/AP; input `now`, `connected`, timeout;
  output mode radio dan status. AP fallback tetap aman dan tidak membocorkan
  sandi selain ke Serial.
- **Persistensi:** state bersih/kotor/menyimpan; input perubahan dan `SAVE_MS`;
  output kebutuhan tulis NVS. Tidak menulis NVS di jalur waktu kritis.
- **Auth backoff:** state terbuka/tertahan; input hasil auth dan `now`; output
  izin. Tidak mengubah token, cookie, atau pesan `Origin ditolak`.
- **OTA dan MQTT:** state eksplisit untuk sesi dan koneksi. OTA memakai
  B-lite (keputusan 2026-12-05): callback `onStart`/`onEnd`/`onError`
  flag-only — tanpa Serial/delay/jaringan di dalam callback, tanpa
  `onProgress` — menjadi input event sekali-pakai di samping `otaEnabled`
  dan konfigurasi; keadaan OTA hanya `disabled`/`idle`/`in_progress`/
  `error` (error terkunci sampai event start berikutnya; persen tidak
  dimodelkan). Tidak ada jalur signed OTA pada basis branch ini; bila ada
  di working tree lain, jalur itu tidak diubah. MQTT tetap
  polling seperti sekarang. Output percobaan koneksi. Tidak menambah
  entitas.

### Mesin yang tidak diekstrak

- `FaSampleWindow`, ring riwayat, `ACTION_GATE_MS`, dan `faOutputPolicy` tetap
  seperti sekarang karena sudah berupa helper murni atau gate satu baris.
- `FaLcdState`, `faLcdChooseState`, dan `BootPhase` dipertahankan; yang
  ditambahkan hanya key/nama state agar konsisten.
- LCD dan Boot terverifikasi dipertahankan (2026-12-05): urutan aktual
  `faLcdChooseState` adalah alarm absolut pertama, lalu jendela splash/logo/
  boot menurut waktu, `sensor_init` bila sampel belum terlihat, fault,
  diagnostik, ready, lalu monitor; `setupDone` berasal dari `BOOT_READY`
  dan `samplesSeen` dari `faSampleWindowReady`. Tabel transisi lengkap ada di
  codemap firmware. Tidak ada state LCD/boot baru.
- Mode tetap `FaMode`; tidak ada mode baru.

### Nama state dan observability

- Setiap mesin yang diekstrak mendapat `fa...StateKey()` untuk log Serial.
- Tidak ada kunci baru di `/api/status`; kontrak 20 kunci tetap.
- `codemap.md` dan dokumen ini menjadi peta kanonis; setelah implementasi,
  `codemap.md` diperbarui dengan tabel transisi yang sama.
- Log hanya menyebut transisi, bukan data sensitif; sandi AP tetap hanya di
  Serial saat provisioning.

### UX dan copy

- Satu tujuan: normal atau bahaya. Tidak ada level tambahan.
- LCD tetap memakai baris yang sudah ada; tidak ada tagline atau label bantu
  baru. Bila sebuah layar butuh teks tambahan untuk masuk akal, perbaiki layout
  atau state-nya, bukan menambah teks.
- Web UI: hapus hanya teks bantu/sekunder yang tidak dijaga kontrak dan tidak
  membawa state. Setiap layar harus terbaca dari label state dan kontrolnya.
  Perubahan visual dan copy dikerjakan `@designer`, bukan di desain ini.
- Tidak mengubah string yang dijaga tes, placeholder, atau angka RAB.

## Rencana implementasi

1. **Karakterisasi.** Tambahkan tes native yang mengunci perilaku alarm,
   sensor fault, auth backoff, dan persistensi saat ini. Tidak ada perubahan
   produksi.
2. **Ekstraksi safety.** Pindahkan transisi alarm dan sensor fault ke
   `logic.h`; `.ino` memanggil fungsi baru. Bandingkan keluaran sebelum/sesudah.
3. **Ekstraksi operasional.** Pindahkan jaringan, persistensi, auth, OTA, dan
   MQTT ke state bernama; tambahkan key log. Tidak mengubah endpoint.
4. **Dokumentasi dan UI.** Perbarui `codemap.md`; serahkan pass copy/layout web
   ke `@designer` dengan batas kontrak di atas.
5. **Verifikasi penuh.** Jalankan enam perintah quality bar dan proposal-guard.
   Gate perangkat keras tetap terpisah dan belum diklaim.

## Verifikasi

- `node --test tests/repo/*.test.js`
- `pio test -d tests/native -e native`
- `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT`
- `pio run -d firmware/FLOODALERT -e esp32dev`
- `pio run -d firmware/FLOODALERT -e esp32dev-mqtt`
- `pio run -d firmware/FLOODALERT -e esp32dev-ota`
- `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota`
- Blok `bash` job `proposal-guard` di `.github/workflows/ci.yml`
- Tidak ada klaim lulus hardware gate tanpa pengukuran nyata.

## Risiko dan rollback

- Risiko utama: transisi baru mengubah urutan efek samping. Mitigasi: tes
  karakterisasi lebih dulu, satu mesin per perubahan, dan perbandingan
  sebelum/sesudah.
- Risiko kedua: key state bocor ke API. Mitigasi: key hanya untuk Serial;
  tes repo mengunci 20 kunci status.
- Rollback: setiap ekstraksi adalah perubahan terpisah; kembalikan satu mesin
  tanpa menyentuh yang lain.

## Builder check

Desain ini berukuran menengah: satu modul murni, satu sketch glue, tes native,
dan pembaruan peta. Tidak ada dependensi baru, tidak ada perubahan kontrak, dan
tidak ada keputusan perangkat keras baru. Pekerjaan UI/copy tetap terpisah dan
dikerjakan `@designer`.
