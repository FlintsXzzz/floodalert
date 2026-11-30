# Audit Mutu Kode (Maintainability) FLOODALERT — 30 November 2026

Lingkup: mutu implementasi — abstraksi, modularitas, pertumbuhan percabangan,
kebersihan batas tipe, dan ukuran berkas. Audit ini **tidak** mengulang daftar
korektness di `docs/audit-2026-11-29.md` dan
`docs/audit-2026-11-29-followup.md`; hanya temuan baru yang belum tercatat di
sana. Satu temuan korektness yang menyusul (M-05) diserahkan ke jalur review
korektness, bukan diadopsi sebagai keputusan audit ini.

Status: review-only. Tidak ada berkas firmware yang diubah oleh audit ini.

## 0. Ringkasan keputusan

**Belum lulus bar mutu maintainability.** Alasan: ada regresi struktural yang
sudah terkunci oleh tes, satu aturan yang punya tiga salinan, dan dua peluang
"code judo" yang jelas (menghapus 8 KB buffer statis dan menghapus operasi
potong-string) yang belum diambil.

| ID | Tingkat | Temuan | Berkas |
| --- | --- | --- | --- |
| M-01 | Blocker | Kebijakan keluaran LED/buzzer terbelah di dua lapisan | `FLOODALERT.ino:329`, `:655`; `logic.h:115` |
| M-02 | Blocker | Dua penulis riwayat menduplikasi traversal ring dan dua buffer 4 KB | `FLOODALERT.ino:471–508` |
| M-03 | Blocker | JSON MQTT dibentuk dengan memotong `}` lalu menimpa buffer | `FLOODALERT.ino:453–461` |
| M-04 | Tinggi | Aturan `faMqttConfigured` punya tiga salinan | `logic.h:257`, `mqtt.h:37`, `:82`, `FLOODALERT.ino:789` |
| M-05 | Serah-terima | Topik discovery MQTT tidak punya segmen komponen; dua entitas salah tipe | `logic.h:381`, `:296–297` |
| M-06 | Tinggi | Suite tes mengunci bentuk sumber, bukan perilaku | `tests/repo/*.test.js` |
| M-07 | Sedang | `token_required` adalah konstanta yang menyamar sebagai status | `FLOODALERT.ino:445` |
| M-08 | Sedang | `lcdFound` menduplikasi state yang sudah diwakili `lcdOk` | `FLOODALERT.ino:247` |
| M-09 | Sedang | 856 baris `.ino`, 128 di antaranya HTML yang dilarang dipindah tes | `FLOODALERT.ino:77–205` |
| M-10 | Sedang | Empat langkah build identik disalin di CI | `.github/workflows/ci.yml:122–152` |
| M-11 | Rendah | `cat AGENTS.md` tanpa fungsi di job `proposal-guard` | `.github/workflows/ci.yml:26` |
| M-12 | Sedang | README menyimpang dari firmware (metode, hitungan tes, semantik INA) | `README.md:49,60` |
| M-13 | Rendah | Diagram alur mengabadikan M-01 | `docs/visualisasi.md` |
| M-14 | Sedang | `.gitignore` masih menyebut proyek pendahulu; tes hygiene buta | `.gitignore:5,15,16` |
| M-15 | Sedang | Perbandingan waktu rollover-aman yang tidak konsisten | `FLOODALERT.ino:751,824` |
| M-16 | Rendah | Nilai balik `publish()`/builder diabaikan | `mqtt.h:59`, `:99` |

## 1. Bukti yang dijalankan

| Perintah | Hasil |
| --- | --- |
| `node --test tests/repo/*.test.js` | 42 lulus, 0 gagal (244 ms) |
| `pio test -d tests/native -e native` | 16 lulus, 0 gagal (2,03 s) |
| `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` | berhasil, flash 77 %, RAM 18 % |

Empat build PlatformIO dan seluruh Hardware Gate di `docs/QUALITY-BAR.md`
**tidak** dijalankan ulang di sini; status gate fisik tetap seperti tercatat di
`docs/audit-2026-11-29-followup.md` (belum tervalidasi).

## 2. Temuan struktural

### M-01 — Kebijakan keluaran terbelah di dua lapisan

`faBuzzerLevel()` (`FLOODALERT.ino:329`) menghitung `red = isAlarm`,
`green = !isAlarm`, `buzzer = isAlarm && mode != SILENT`. Tiga baris kemudian,
`sampleSensor()` (`:655–656`) menimpanya:

```cpp
faBuzzerLevel(wet, alarmOn, mode, redOn, greenOn, buzzerOn);
if (!faGreenAllowed(wet, alarmOn, sensorFault)) greenOn = false;
```

Akibatnya satu aturan hidup di dua tempat: hijau dihitung dua kali (sekali di
`.ino`, sekali di `logic.h:115`), dan separuh kebijakan yang justru paling
berisiko (merah + buzzer saat sensor rusak) tidak dapat diuji di host karena
berada di `.ino`. Parameter `isWet` juga mati — `(void)isWet;` di baris 330
adalah bukti bahwa tanda tangan fungsi tidak lagi sesuai isinya.

Perbaikan (code judo): satu fungsi murni di `logic.h`, satu tempat, satu tes.

```c
struct FaOutputs { bool red; bool green; bool buzzer; };
static inline FaOutputs faOutputPolicy(bool wet, bool alarm, int mode, bool sensorFault) {
  FaOutputs o;
  o.red = alarm;
  o.green = !wet && !alarm && !sensorFault;
  o.buzzer = alarm && mode != FA_MODE_SILENT;
  return o;
}
```

`faGreenAllowed` dan `faBuzzerLevel` hilang seluruhnya; `sampleSensor()` tinggal
`const FaOutputs out = faOutputPolicy(wet, alarmOn, mode, sensorFault);`.

Kontrak tes yang harus ikut berubah: `tests/repo/firmware.test.js` (blok yang
mewajibkan `faBuzzerLevel(` **dan** `faGreenAllowed(` muncul di `.ino`),
`tests/native/test/test_logic/test_logic.cpp` (grup `green_allowed` menjadi
`output_policy`, ditambah kasus merah/buzzer), dan diagram di
`docs/visualisasi.md` (M-13). Ini contoh persis mengapa M-06 berbahaya: tes
sekarang **melarang** perbaikan ini.

### M-02 — Dua penulis riwayat, satu traversal, dua buffer 4 KB

`handleHistory()` (`:471–488`) dan `handleExport()` (`:490–508`) memakai
kerangka identik: ekspresi indeks yang sama
`(histCount < HIST_LEN) ? i : (histHead + i) % HIST_LEN`, `char row[]` lokal,
akumulasi `faAppendf`, `break` saat gagal. Yang berbeda hanya serialisasinya.
Ditambah `handleStatus()` (`:465`), ketiganya memakai buffer statis terpisah
(1200 + 4096 + 4096 B) dan mengirim `200` walaupun isinya terpotong — JSON
riwayat yang terpotong tetap dikirim sebagai `application/json` yang tidak sah.

Perbaikan (code judo, bukan sekadar ekstraksi helper): alirkan baris, jangan
tampung.

```cpp
sendHeaders();
server.setContentLength(CONTENT_LENGTH_UNKNOWN);
server.send(200, "application/json", "");
server.sendContent("[");
for (int i = 0; i < histCount; ++i) { /* snprintf row; sendContent(row) */ }
server.sendContent("]");
```

Efeknya menghapus, bukan memindahkan: dua buffer 4 KB hilang, cabang
`if (next == 0) break` hilang, `if (pos != 0)` hilang, dan `faAppendf` kembali
hanya hidup di lapisan murni (`logic.h`) tempat ia memang dibutuhkan. Kedua
handler menyusut ke ~10 baris, dan ekspresi indeks ring cukup ditulis sekali
sebagai `histAt(i)`.

Tidak ada tes yang mengunci kedua handler selain `regression.test.js` yang
memeriksa string `NA` dan sentinel; itu tetap berlaku.

### M-03 — JSON MQTT dibentuk dengan operasi potong-string

`buildMqttStatusJson()` (`:453–461`) memanggil `buildStatusJson()`, lalu
menulis ulang buffer **di posisi `len - 1`** untuk mengganti `}` dengan empat
kunci tambahan. Fungsi mengembalikan `void`, sehingga:

- pemanggil tidak tahu payload terpotong — `mqtt.h:99–101` tetap
  mem-publish-nya;
- syarat `buf[len - 1] != '}'` adalah penjaga implisit terhadap bentuk keluaran
  fungsi lain, bukan kontrak;
- komentar "23 kunci yang sama plus empat alias" menyembunyikan bahwa payload
  MQTT punya 27 kunci.

Perbaikan: satu builder, satu `snprintf`, satu parameter.

```c
static bool buildStatusJson(char *buf, size_t size, bool mqttExtras);
```

`buildMqttStatusJson` dihapus; `mqttLoop()` mem-publish hanya bila hasilnya
`true`. Ini juga menghapus risiko `snprintf` bersarang yang menimpa dirinya
sendiri.

Kontrak tes: `firmware.test.js` menghitung kunci di antara penanda
`buildStatusJson(` dan `buildMqttStatusJson`; penanda itu harus diganti (mis.
daftar 23 kunci wajib ada + 4 alias wajib berada di cabang `mqttExtras`).
Tanpa perubahan itu, tes akan menghitung 27 dan gagal.

### M-04 — Satu aturan, tiga salinan

`faMqttConfigured()` (`logic.h:257`) berarti "broker terisi dan bukan
placeholder". Aturan itu dipanggil di `mqtt.h:37` dan `:82`, tetapi
`FLOODALERT.ino:789` menuliskannya ulang dengan `strlen` + `strcmp` terhadap
`FA_BROKER_PLACEHOLDER`. Tiga situs, dua bentuk. Cukup
`:789  mqttEnabled = faMqttConfigured(FLOODALERT_BROKER);`
dan `#include` yang sudah ada menanggung sisanya.

### M-05 — [Serah-terima korektness] Kontrak discovery Home Assistant salah bentuk

`logic.h:381` membentuk topik discovery sebagai `%s/%s/%s/config`
(`homeassistant/<node>/<id>/config`). Format resmi Home Assistant adalah:

```
<discovery_prefix>/<component>/[<node_id>/]<object_id>/config
```

dengan `<component>` wajib berupa platform MQTT (`sensor`, `binary_sensor`,
`device`, …). Segmen ketiga pada keluaran firmware adalah id entitas
(`power`), sehingga HA membaca `component = <node_id>` dan **mengabaikan
seluruh pesan**. Kesembilan entitas tidak akan pernah terdaftar.

Dua cacat tipe menyertainya (`logic.h:296–297`):

- `wet` bernilai boolean tetapi dideklarasikan `device_class: moisture` dengan
  `unit_of_measurement: "%"` — kelas itu numerik;
- `alarm` juga boolean dengan `device_class: moisture`.

Perbaikan yang benar: tambahkan `component` ke `FaMqttEntity`
(`binary_sensor` untuk `alarm`/`wet`/`led_*`/`buzzer`, `sensor` untuk sisanya),
topik menjadi `%s/%s/%s/%s/config`, dan `payload_on`/`payload_off`
(`"true"`/`"false"`) karena nilai bawaan `binary_sensor` adalah `ON`/`OFF`.

Kontrak tes yang mengunci kesalahan ini dan harus diubah bersamaan:
`tests/repo/mqtt.test.js` (assert `"%s/%s/%s/config"`) dan
`tests/native/test/test_logic/test_logic.cpp` (assert
`homeassistant/ab12cd/power/config`). Sampai keduanya diubah, tes akan
mempertahankan bug ini secara permanen.

Cacat ini milik jalur review korektness; dicatat di sini karena **bentuk tes**
yang mengabadikannya adalah masalah maintainability.

### M-06 — Suite tes mengunci bentuk sumber, bukan perilaku

Bukti hitungan kebetulan yang harus diperbarui setiap kali kode dirapikan:

| Assertion | Nilai terkunci | Berkas |
| --- | --- | --- |
| `!originAllowed()` | tepat 3 | `regression.test.js` |
| `!authorized() \|\| !actionAllowed()` | tepat 2 | `firmware.test.js` |
| `inaOk ? milliWatt : -1.0` | tepat 3 | `regression.test.js` |
| `faPadRow(` | tepat 4 | `regression.test.js` |
| `p > 90.0` di CI | tepat 4 | `mqtt.test.js` |
| literal `R"slx(` | tepat 2 | `firmware.test.js` |
| kontrak 23 kunci | 2 berkas | `firmware.test.js` + `regression.test.js` |
| keunikan alias MQTT | 2 berkas | idem |

Konsekuensi yang sudah terlihat: M-01, M-03, dan M-05 semuanya **diblokir oleh
tes**, bukan oleh desain. Tes lulus tidak membuktikan perilaku; ia membuktikan
teks sumber belum berubah.

Perbaikan: pertahankan pengunci bentuk hanya untuk hal yang memang hukum
waktu-kompilasi (peta pin, kunci NVS, `loop()` tanpa `delay()`, batas PROGMEM,
empat env PlatformIO). Untuk sisanya, uji perilaku — sudah ada jalur murni di
`logic.h` dan `tests/native`, jadi sebagian besar bisa dipindahkan ke sana.
Hapus duplikasi 23-kunci/alias, dan tulis ulang `regression.test.js` dalam
bahasa Indonesia (berkas ini satu-satunya yang berbahasa Belanda, melanggar
aturan dokumen di `AGENTS.md`).

### M-07 — `token_required` adalah konstanta

`FLOODALERT.ino:445` mengirim literal `"true"` untuk kunci `token_required`.
Token selalu dibuat saat boot, jadi nilai ini tidak pernah bisa berubah. Field
status yang tidak bisa berubah bukan status; ia dokumentasi yang salah tempat
dan—karena terkunci kontrak 23 kunci—tidak bisa dihapus tanpa mengubah tes,
README, dan skrip dasbor. Rekomendasi: hapus kunci (kontrak menjadi 22) atau
ubin dengan `onOff(tokenValue[0] != '\0')` agar jujur.

### M-08 — `lcdFound` menduplikasi state

`lcdFound` (`:247`) hanya ditulis saat probe (`:763`, `:768`) lalu dibaca sekali
(`:771`) untuk menetapkan `lcdOk = true`. Setelah setup ia mati, sementara
`lcdOk` adalah satu-satunya nilai yang dipakai di seluruh sisa program. Satu
variabel cukup; hapus `lcdFound` dan set `lcdOk` langsung.

### M-09 — Ukuran berkas dan batas dekomposisi yang dibekukan

`FLOODALERT.ino` 856 baris, 128 di antaranya dua blob HTML (`:77–205`).
Berkas belum melewati 1.000 baris, tetapi arah pertumbuhannya satu-satunya:
setiap route, handler, dan kebijakan baru masuk ke berkas yang sama, karena
`firmware.test.js` mewajibkan **tepat dua** literal `R"slx(` dan `INDEX_HTML`
harus literal pertama *di berkas itu*. Tes telah mengubah keputusan
dekomposisi menjadi kontrak.

Rekomendasi: jangan menyeberang 1.000 baris di berkas ini. Pindahkan kedua blob
ke `web_ui.h` (ukuran 8192/4096 B tetap dijaga), dan longgarkan tes menjadi
"tepat dua literal mentah di `firmware/FLOODALERT/`" tanpa aturan urutan.
Aturan urutan ada hanya untuk memberi CI penanda "literal pertama"; penanda
itu bisa diganti nama literal.

## 3. Duplikasi dan lapisan kanonis

### M-10 — Empat langkah build identik di CI

`.github/workflows/ci.yml:122–152` berisi empat blok tujuh baris yang hanya
berbeda pada nama env, termasuk empat salinan pipeline parsing persentase flash
dan empat salinan `awk` penjaga `p > 90.0`. Diganti satu langkah dengan
matriks:

```yaml
strategy:
  fail-fast: false
  matrix:
    env: [esp32dev, esp32dev-mqtt, esp32dev-ota, esp32dev-mqtt-ota]
```

Empat job berjalan paralel di runner terpisah, sehingga catatan "env wajib
sequential" di `AGENTS.md` (yang berlaku untuk mount WSL bersama) tidak
terlanggar. Penjaga `p > 90.0` tinggal satu tempat; `mqtt.test.js` harus
mengubah hitungan 4 menjadi 1.

### M-11 — Langkah tanpa fungsi

`ci.yml:26` menjalankan `cat AGENTS.md` di dalam `proposal-guard`. Tidak ada
assertion yang membacanya. Hapus.

## 4. Penyimpangan dokumentasi

- **M-12a** `README.md:60` mendokumentasikan `GET /api/override?mode=...`,
  padahal firmware menolak non-POST dengan 405 (audit F-03). Tidak ada tes yang
  menjaga daftar endpoint README.
- **M-12b** Tabel README menyebut "11 tes Unity" dan "24 tes Node"; baris 49
  menyebut "14/14 dan 24/24". Nilai sebenarnya 16 dan 42.
- **M-12c** README menyatakan daya INA yang tidak ada "terbaca nol", berbeda
  dengan sentinel `-1`/`NA` yang dijaga tes dan dijelaskan di QUALITY-BAR.
- **M-13** `docs/visualisasi.md` menggambar dua langkah `faBuzzerLevel` lalu
  `faGreenAllowed`; setelah M-01 diperbaiki, diagram harus menjadi satu simpul
  `faOutputPolicy`.
- **M-14** `.gitignore:5,15,16` masih menyebut nama proyek pendahulu (tiga
  baris) untuk direktori firmware yang sudah tidak ada. `hygiene.test.js`
  tidak dapat melihatnya karena pemindaian dibatasi pada daftar ekstensi,
  sehingga berkas tanpa ekstensi (`.gitignore`, `CODEOWNERS`, `LICENSE`)
  kebal aturan. Hapus ketiga baris dan perluas pemindaian ke berkas tanpa
  ekstensi dengan allowlist eksplisit.

## 5. Legibilitas

- **M-15** `FLOODALERT.ino:824` memakai `now >= netDeadlineMs` (hasil
  penjumlahan absolut), satu-satunya tempat di berkas yang tidak memakai pola
  `now - last >= x`. Setelah ~49 hari hidup, deadline meluap dan perbandingan
  menjadi salah. Pakai `now - bootMs >= STA_TIMEOUT_MS` seperti timer lain.
- **M-16** `mqtt.h:59` mengabaikan nilai balik `publish()` untuk sembilan pesan
  discovery, dan `mqtt.h:99` mem-publish payload yang mungkin terpotong.
  Kegagalan menjadi senyap; ini bertentangan dengan disiplin truncation yang
  sudah benar di `faAppendf`, `faBuildDiscoveryConfig`, dan `faMqttTopic`.

## 6. Hasil verifikasi

| Perintah | Hasil | Catatan |
| --- | --- | --- |
| `node --test tests/repo/*.test.js` | 42/42 lulus | termasuk tes yang mengunci M-01/M-03/M-05 |
| `pio test -d tests/native -e native` | 16/16 lulus | 2,03 s |
| `arduino-cli compile -fqbn esp32:esp32:esp32` | berhasil | flash 77 %, RAM 18 % |

Kesimpulan verifikasi: perangkat lunak konsisten dengan tesnya sendiri, bukan
berarti konsisten dengan perilaku yang diinginkan. Tiga blocker di atas lulus
tes justru karena tes mengunci bentuk yang salah.

## 7. Urutan remediasi

| # | Pekerjaan | Menghapus | Risiko |
| --- | --- | --- | --- |
| 1 | M-01 `faOutputPolicy` | 2 fungsi, 1 parameter mati, 1 penimpaan lintas lapisan | rendah, perilaku tetap |
| 2 | M-02 alirkan riwayat | 8 KB buffer statis, 2 cabang truncation | sedang (chunked response) |
| 3 | M-03 builder ber-flag | operasi potong `}`, publish payload terpotong | rendah |
| 4 | M-05 discovery | — (memperbaiki kontrak luar) | rendah di firmware, tinggi nilainya |
| 5 | M-06 + M-07 + M-08 | duplikasi tes, field konstanta, variabel mati | sedang (menyentuh tes) |
| 6 | M-10 + M-11 | 20 baris CI, 1 langkah mati | rendah |
| 7 | M-12 + M-13 + M-14 | penyimpangan dokumen | rendah |
| 8 | M-15 + M-16 + M-09 | risiko rollover, kegagalan senyap | rendah |

Langkah 1–3 tidak mengubah perilaku yang teramati dan dapat dikerjakan tanpa
perangkat keras. Langkah 4 mengubah kontrak MQTT dan harus disertai perubahan
tes serta catatan di `CHANGELOG.md`. Semua langkah tetap tunduk pada gate fisik
di `docs/QUALITY-BAR.md`: lulus kompilasi bukan bukti alat bekerja.

## 8. Status remediasi (2026-11-30, akhir)

**Status: seluruh langkah 1–8 selesai; enam perintah verifikasi lulus.**

| Perintah `docs/QUALITY-BAR.md` | Hasil |
| --- | --- |
| Guard proposal (blok `bash` di `proposal-guard`) | Lulus |
| `arduino-cli compile --fqbn esp32:esp32:esp32 firmware/FLOODALERT` | Lulus — flash 1.005.012 B (76 %), RAM 53.320 B (16 %) |
| `pio run -d firmware/FLOODALERT -e esp32dev` | Lulus — flash 993.040 B (75,8 %), RAM 53.304 B (16,3 %) |
| `pio run -d firmware/FLOODALERT -e esp32dev-mqtt` | Lulus — flash 997.852 B (76,1 %), RAM 55.168 B (16,8 %) |
| `pio run -d firmware/FLOODALERT -e esp32dev-ota` | Lulus — flash 1.013.743 B (77,3 %), RAM 55.808 B (17,0 %) |
| `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota` | Lulus — flash 1.018.467 B (77,7 %), RAM 57.664 B (17,6 %) |
| `pio test -d tests/native -e native` | 15/15 lulus (satu tes `faEnergyIncrementWh` dihapus bersama fungsinya) |
| `node --test tests/repo/*.test.js` | 52/52 lulus |

Keempat env PlatformIO dijalankan berurutan (mount WSL tidak aman untuk build
paralel). Semua env berada jauh di bawah batas flash 90 %. Satu peringatan
Arduino CLI tetap muncul: pustaka LCD mengklaim arsitektur `avr`; ini sudah
ada sebelumnya dan tidak mempengaruhi hasil build ESP32.

Ringkasan perubahan: M-01 disatukan menjadi `faOutputPolicy()` di `logic.h`;
M-02 memakai respons streaming dan helper `histAt()` sehingga buffer statis
8 KB hilang; M-03 memakai builder ber-flag yang melaporkan truncation; M-04
memakai ulang `faMqttConfigured()`; M-05 memperbaiki topik discovery HA menjadi
`homeassistant/<component>/<node>/<id>/config` dan menambah `payload_on`/`off`;
M-07 dan M-08 menghapus `token_required` serta `lcdFound`; M-09 memindahkan
HTML ke `web_ui.h`; M-10 merangkum CI ke matrix empat env; M-11 menghapus
`cat AGENTS.md`; M-12–M-14 menyelaraskan README, visualisasi, dan `.gitignore`;
M-15/M-16 memperbaiki rollover `millis()` dan publish MQTT yang gagal. Tes
regresi diterjemahkan ke bahasa Indonesia dan duplikasinya dikurangi.

**Status 2026-11-30 (setelah keputusan pemilik lingkup):** lane remediasi INA219
dilanjutkan sampai selesai. INA219, `p_mw`, `e_wh`, dan `inaOk` dihapus dari
runtime firmware, `platformio.ini`, `sketch.yaml`, `web_ui.h`, serta tes
regresi; `/api/status` kini 20 kunci dan discovery MQTT 7 entitas. Spesifikasi
(dokumen) dan implementasi kembali sepadan. Gate fisik `docs/QUALITY-BAR.md`
tetap berlaku: lulus kompilasi bukan bukti alat bekerja. Verifikasi akhir
dijalankan ulang setelah penghapusan: Arduino CLI dan keempat env PlatformIO
lulus (flash 75,8–77,7 %, RAM 16,3–17,6 %), tes native 15/15, tes repo 52/52,
dan guard proposal lulus. Gate fisik masih menunggu pembuktian dengan alat
nyata.
