# Visualisasi FLOODALERT — flowchart, pratinjau, dan kode grafik

Dokumen ini memberi tiga artefak visual yang bisa dibaca langsung di repo:
 flowchart alur keputusan sensor, pratinjau tampilan monitor, dan kode grafik
 yang bisa disalin ke halaman riwayat. Semua angka ambang di sini adalah
 **contoh**; nilai final berasal dari kalibrasi (`docs/calibration.md`).

- Pratinjau interaktif: `docs/monitor-preview.html` (buka di peramban, tanpa CDN
  dan tanpa permintaan jaringan).
- Sumber kode: `firmware/FLOODALERT/FLOODALERT.ino` (`loop()`, `sampleSensor()`,
  `refreshLcd()`, `INDEX_HTML`, `CHART_HTML`) dan `firmware/FLOODALERT/logic.h`.

## 1. Flowchart alur sensor

```mermaid
flowchart TD
 A["loop(): iterasi non-blok"] --> B{"now - lastSubMs >= 5 ms?"}
 B -- ya --> C["analogRead GPIO34, terapkan polaritas, simpan ke adcWindow[5]"]
 B -- tidak --> D
 C --> D{"now - lastSensorMs >= 500 ms?"}
 D -- ya --> E["raw = faMedian5(adcWindow)"]
 D -- tidak --> A
 E --> F["volts = faAdcToVoltsCalibrated(raw, 150 mV, 3100 mV)"]
 F --> G{"faSensorValid(raw)?"}
 G -- tidak --> H["sensorFault = true"]
 G -- ya --> I["sensorFault = false"]
 H --> J["faWetDecision(raw, ON, OFF, wet) tetap dihitung"]
 I --> J
 J --> K{"basah atau mode Uji?"}
 K -- ya --> L["alarmOn = true"]
 K -- tidak --> M{"alarmOn dan jeda habis?"}
 M -- ya --> N["alarmOn = false"]
 M -- tidak --> O["alarmOn dipertahankan"]
 L --> P["faOutputPolicy(wet, alarmOn, mode, sensorFault)"]
 N --> P
 O --> P
 P --> T["tulis GPIO26/27/25"]
 T --> U["LCD: AIR TINGGI! lebih utama, lalu SENSOR?, lalu STATUS: AMAN"]
 U --> V["status JSON 20 kunci termasuk sensor_fault (35 gabungan mode 4-level)"]
```

Catatan penting: gangguan sensor **tidak** mematikan keputusan bahaya. Bacaan
jenuh tinggi tetap menyalakan merah dan buzzer; yang ditekan hanya indikasi
`AMAN` hijau. Ini mencegah alarm senyap saat kabel putus sekaligus mencegah
gangguan menyamar sebagai kondisi aman.

Diagram di halaman ini adalah mode default 1-level. Pada mode 4-level
(`FLOODALERT_MODE_4LEVEL`, ADR-0002) sub-sampel ADC diganti pembacaan digital
pin level profil `pin_profile.h` (L1–L4; default GPIO32–35, MiniKit GPIO25/18/27/32) tiap 50 ms oleh `sampleLevels()`; LED level dan buzzer
digerakkan rangkaian transistor papan (ESP32 tidak men-drive GPIO25/26/27),
celah elektroda tampil sebagai fault, dan status menambah 15 kunci dashboard.

## 2. Waktu pengambilan sampel

```mermaid
sequenceDiagram
 participant L as loop()
 participant ADC as GPIO34
 participant S as sampleSensor()
 participant O as LED/buzzer/LCD
 L->>ADC: tiap 5 ms — satu sub-sampel
 ADC-->>L: adcWindow[5] terisi bertahap
 L->>S: tiap 500 ms (setelah 5 subsampel × 5 ms) — median-of-5 + validitas + histeresis
 S-->>O: GPIO26/27/25 diperbarui
 L->>O: tiap 1000 ms — refresh LCD dan sampel riwayat
 L->>L: tiap 60000 ms — persistState jika ada perubahan
```

Sub-sampel sengaja tersebar dalam waktu agar `faMedian5` benar-benar menekan
gangguan jaringan. Tidak ada `delay()` di dalam `loop()`.

## 3. Alur data grafik

```mermaid
flowchart LR
 A["sampleHistory(): tiap 1000 ms"] --> B["hist: 60 sampel melingkar"]
 B --> C["GET /api/history"]
 C --> D["drawChart(): canvas di monitor-preview.html"]
 D --> E["garis ambang + area + penanda merah/amber"]
```

## 4. Kode grafik

Fungsi di bawah tanpa dependensi; bisa disalin ke `CHART_HTML` atau dipakai
sendiri. `values` adalah array `sensor_raw`, `opt.on` ambang contoh, dan
`opt.fault` menandai keadaan `SENSOR?`.

```javascript
function drawChart(canvas, values, opt) {
 const ctx = canvas.getContext('2d');
 const dpr = window.devicePixelRatio || 1;
 const w = canvas.clientWidth, h = canvas.clientHeight;
 canvas.width = Math.round(w * dpr); canvas.height = Math.round(h * dpr);
 ctx.setTransform(dpr, 0, 0, dpr, 0, 0);
 ctx.clearRect(0, 0, w, h);
 const pad = 10, plotW = w - 2 * pad, plotH = h - 2 * pad;
 const max = Math.max(opt.on * 1.15, ...values, 1);
 const x = (i) => pad + (plotW * i) / Math.max(1, values.length - 1);
 const y = (v) => pad + plotH - (plotH * v) / max;
 ctx.strokeStyle = '#26313d'; ctx.lineWidth = 1;
 for (let i = 0; i <= 4; i++) {
  const gy = pad + (plotH * i) / 4;
  ctx.beginPath(); ctx.moveTo(pad, gy); ctx.lineTo(w - pad, gy); ctx.stroke();
 }
 ctx.strokeStyle = opt.fault ? '#ffc857' : '#ff6b6b';
 ctx.setLineDash([5, 4]);
 ctx.beginPath(); ctx.moveTo(pad, y(opt.on)); ctx.lineTo(w - pad, y(opt.on)); ctx.stroke();
 ctx.setLineDash([]);
 const warna = opt.fault ? '#ffc857' : (Math.max(...values) >= opt.on ? '#ff6b6b' : '#2d6cdf');
 ctx.beginPath(); ctx.moveTo(x(0), y(values[0]));
 for (let i = 1; i < values.length; i++) ctx.lineTo(x(i), y(values[i]));
 ctx.strokeStyle = warna; ctx.lineWidth = 2; ctx.stroke();
 ctx.lineTo(x(values.length - 1), pad + plotH); ctx.lineTo(x(0), pad + plotH); ctx.closePath();
 ctx.globalAlpha = 0.16; ctx.fillStyle = warna; ctx.fill(); ctx.globalAlpha = 1;
 ctx.fillStyle = warna;
 for (let i = 0; i < values.length; i++) {
  ctx.beginPath(); ctx.arc(x(i), y(values[i]), 2.5, 0, 6.2832); ctx.fill();
 }
 ctx.font = '11px system-ui'; ctx.fillStyle = '#93a1af';
 ctx.fillText('ADC', pad + 2, pad + 11);
 ctx.fillText('waktu', w - pad - 34, h - pad - 2);
}
```

Contoh pemakaian:

```javascript
drawChart(document.getElementById('grafik'),
          [1180, 1260, 1400, 1580, 1720], { on: 1600, fault: false });
```

## 5. Asumsi, batasan, dan verifikasi

- Mermaid dirender oleh peramban/GitHub; kode grafik memakai Canvas 2D standar
  (Chrome, Firefox, Safari modern). Tidak ada pustaka eksternal.
- Diagram mengikuti kode pada HEAD ini. Bila kontrak status berubah, perbarui
  flowchart dan kunci `sensor_fault` bersamaan dengan `tests/repo/firmware.test.js`.
- Pratinjau memakai data contoh; bukan pembacaan perangkat nyata dan bukan bukti
  hardware gate.
- Verifikasi dokumen: `node --test tests/repo/*.test.js` tetap lulus, dan tidak
  ada token terlarang dari `tests/repo/hygiene.test.js` di berkas ini.

## Tata letak LCD 2004 (20×4)

LCD menampilkan antarmuka ASCII bertahap, bukan empat baris statis. State
machine `FaLcdState` (`logic.h`) memilih layar dari `millis()`; alarm air selalu
mendahului layar lain. Rincian lengkap ada di `docs/lcd-ascii-ui.md`.

| Layar | Baris 0 | Baris 1 | Baris 2 | Baris 3 |
|---|---|---|---|---|
| Power on | `FLOODALERT` | `SYSTEM START` | — | — |
| Logo ASCII | lihat `docs/lcd-ascii-ui.md` | — | — | — |
| Initialization | `FLOODALERT v0.2.0` | `[####..............]` | `INITIALIZING...` | `PLEASE WAIT <spinner>` |
| Hardware check | `HARDWARE CHECK` | `ESP32       : OK` | `LCD 2004    : OK/NO` | `SENSOR      : CHECK` |
| System ready | `FLOODALERT ONLINE` | `SYSTEM READY` | `MONITORING WATER` | `STATUS: STANDBY` |
| Inisialisasi sensor | `SENSOR INIT` | `MEDIAN-5 FILTER` | `SAMPLES:n/5` | `WAITING...` |
| Monitor | `FLOODALERT SYSTEM` | `STATUS: AMAN` | `ADC:<raw>  V:<volt>` | `MODE:auto` |
| Alarm | `!!! WATER ALERT !!!` | `STATUS: AIR TINGGI!` | `ADC:<raw>  V:<volt>` | `ALARM: ON` |
| Sensor rusak | `!! SENSOR FAULT !!` | `STATUS: SENSOR?` | `ADC: INVALID` | `CHECK SENSOR WIRE` |

Status normal dan alarm tetap satu tingkat: hanya `STATUS: AMAN`,
`AIR TINGGI!`, atau `SENSOR?`. Setiap baris di-padding sampai tepat 20 karakter
dengan `faPadRow()` agar tidak ada karakter sisa saat teks lebih pendek.
