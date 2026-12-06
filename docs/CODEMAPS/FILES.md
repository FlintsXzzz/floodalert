# Peta Berkas FLOODALERT

**Terakhir diperbarui:** 2026-12-06
**Peta terkait:** [INDEX.md](INDEX.md) · [ARCHITECTURE.md](ARCHITECTURE.md) ·
[MODULES.md](MODULES.md)

Basis: 124 berkas terlacak git (`git ls-files`) ditambah tiga berkas
working-tree yang ditandai ★. Artefak yang di-gitignore (`.pio/`,
`node_modules/`, `dist/`, `secrets.h`, `public_key.h`, `.slim/`,
`__pycache__/`, `*.stl`) tidak didaftarkan sebagai berkas repo.

## Struktur pohon

```text
.                                   proposal, AGENTS.md, codemap.md, README.md
├── .github/                        CI, CODEOWNERS, SECURITY, template
├── .opencode/command/              perintah kerja agen (6 berkas)
├── dashboard/                      aplikasi web React/Vite/TS terpisah
│   ├── docs/                       kontrak API, desain, audit
│   ├── src/domain|data|state/…     logika, sumber data, state, UI
│   └── tests/
├── docs/
│   ├── CODEMAPS/                   peta ini (INDEX/ARCHITECTURE/MODULES/FILES)
│   ├── adr/                        ADR-0001, ADR-0002
│   ├── research/                   riset prior art
│   └── superpowers/{plans,specs}/  rencana dan spesifikasi kerja
├── firmware/FLOODALERT/            sketch ESP32 + header murni + konfigurasi build
├── hardware/enclosure/
│   ├── cadquery/cad/               sumber CadQuery Rev B (.py)
│   └── cadquery/docs/              dokumen model Rev B
├── scripts/                        ★ skrip koordinasi GitHub (working tree)
└── tests/
    ├── native/test/test_logic{,4}/ unit host untuk logic.h / logic4.h
    └── repo/                       tes kontrak Node (.test.js)
```

## Berkas akar

| Berkas | Peran |
|---|---|
| `AGENTS.md` | Instruksi agen + batasan desain mengikat + perintah verifikasi |
| `proposal_FLOODALERT_Kelompok_2.md` | Dokumen proposal ujian praktik (heading/tabel dijaga tes) |
| `codemap.md` | Atlas akar repositori (codemap per folder) |
| `README.md` | README akar |
| `CHANGELOG.md` | Riwayat perubahan (dikecualikan hygiene + codemap hash) |
| `LICENSE` | Lisensi |
| `.gitignore` | Pengecualian build/artefak/rahasia |
| `Juknis.pdf`, `Pembagian.pdf` | Dokumen pendukung ujian (biner) |

## `.github/`

| Berkas | Peran |
|---|---|
| `workflows/ci.yml` | Job: `proposal-guard`, `arduino-build`, `platformio-matrix`, `secrets-matrix`, `native-tests`, `repo-tests` |
| `CODEOWNERS` | Kepemilikan repo |
| `SECURITY.md` | Kebijakan keamanan |
| `dependabot.yml` | Pembaruan dependensi terjadwal |
| `ISSUE_TEMPLATE/bug_report.yml`, `feature_request.yml`, `config.yml` | Template issue |
| `PULL_REQUEST_TEMPLATE.md` | Template PR |

## `.opencode/command/`

| Berkas | Peran |
|---|---|
| `build-floodalert.md` | Pintu masuk kerja resmi (ikuti `AGENTS.md` + `docs/QUALITY-BAR.md`) |
| `audit.md` | Audit baca-saja terhadap AGENTS/QUALITY-BAR |
| `calibrate.md` | Kalibrasi dengan data pengukuran nyata |
| `fix.md` | Perbaikan terarah atas cacat yang diketahui |
| `lcd.md` | Perubahan state machine LCD 20×4 |
| `mqtt.md` | Perubahan MQTT/Home Assistant |

## `firmware/FLOODALERT/`

| Berkas | Peran |
|---|---|
| `FLOODALERT.ino` | Glue hardware ESP32; `setup()`/`loop()` non-blok |
| `logic.h` | Logika murni tanpa Arduino (dipakai firmware + tes native) |
| `logic4.h` | Logika murni 4-level (hanya build `FLOODALERT_MODE_4LEVEL`) |
| `level_sampling.h` ★ | Glue 4-level: peta pin, filter per kanal, `sampleLevels()` |
| `mqtt.h` | MQTT + discovery, utuh di dalam guard `FLOODALERT_ENABLE_MQTT` |
| `web_ui.h` | `INDEX_HTML` + `CHART_HTML` sebagai literal `PROGMEM` |
| `platformio.ini` | Tepat 4 env build PlatformIO |
| `sketch.yaml` | Profil arduino-cli `floodalert` |
| `secrets.example.h` | Templat → `secrets.h` (di-gitignore) |
| `public_key.example.h` | Templat → `public_key.h` (di-gitignore; kunci publik saja) |
| `codemap.md` | Peta detail firmware (tabel mesin status) |

## `tests/`

| Berkas | Peran |
|---|---|
| `native/platformio.ini` | Env `native` (Unity, include path firmware) |
| `native/test/test_logic/test_logic.cpp` | Unit host `logic.h` |
| `native/test/test_logic4/test_logic4.cpp` | Unit host `logic4.h` |
| `repo/firmware.test.js` | Pin, NVS, kunci status, literal HTML, peta GPIO firmware↔dashboard |
| `repo/proposal.test.js` | BAB I–V, placeholder, RAB `Rp168.000`/`Rp203.000` |
| `repo/hygiene.test.js` | Token terlarang; gate di `AGENTS.md`/`QUALITY-BAR.md` |
| `repo/behavioral.test.js` | Perilaku sampling/jendela median |
| `repo/regression.test.js` | Regresi header/cookie/origin/host |
| `repo/mqtt.test.js` | MQTT opt-in, buffer, LWT |
| `repo/github-coordination.test.js` ★ | Tes skrip koordinasi di `scripts/` |

★ Berkas working-tree yang belum terlacak git saat peta ini dibuat
(bersama `firmware/FLOODALERT/level_sampling.h` dan
`scripts/github-coordination.js`).

## `dashboard/`

| Berkas | Peran |
|---|---|
| `package.json` | Skrip `dev`, `build`, `build:single`, `typecheck`, `test` (di luar enam perintah repo) |
| `index.html`, `vite.config.ts`, `tsconfig.json` | Pintu masuk dan konfigurasi Vite/TS |
| `README.md` | Peta struktur dashboard (pengganti `dashboard/codemap.md`) |
| `IMPORT-NOTES.md` | Catatan impor dashboard |
| `src/main.tsx`, `src/App.tsx`, `src/index.css` | Titik masuk, shell aplikasi, gaya global |
| `src/domain/types.ts` | Model bersama (`Level`, `LevelSnapshot`, `SensorChannel`, …) |
| `src/domain/levels.ts` | Aturan level + peta `CHANNEL_GPIO` (32/33/34/35) |
| `src/data/source.ts` | Antarmuka `FloodSource` + `LINK` |
| `src/data/mock/simulator.ts` | Sumber demo: skenario + `DemoSource` |
| `src/data/mock/seed.ts` | Histori demo 24 jam |
| `src/data/http/httpSource.ts` | Adapter polling ESP32 |
| `src/data/http/parseStatus.ts` | Validasi kontrak `/api/status` (`ContractError`) |
| `src/state/store.ts` | State, wiring sumber, watchdog status link |
| `src/state/alertEngine.ts` | Aturan alert murni dari perubahan status |
| `src/hooks/useNow.ts` | Jam bersama + router hash |
| `src/lib/format.ts` | Format waktu/sinyal |
| `src/components/ui.tsx` | Primitif UI (`Card`, `LevelChip`, `ConnectionPill`, …) |
| `src/components/LevelGauge.tsx`, `StepChart.tsx` | Gauge level, grafik tangga histori |
| `src/components/LcdMirror.tsx`, `DemoPanel.tsx` | Cermin LCD, pemilih skenario demo |
| `src/views/Overview.tsx`, `Sensors.tsx`, `Alerts.tsx`, `Device.tsx`, `History.tsx` | Layar `#overview`…`#history` |
| `tests/domain.test.ts` | Tes Vitest logika domain |
| `docs/API-CONTRACT.md` | Kontrak API yang diharapkan dashboard |
| `docs/DESIGN-SYSTEM.md`, `INFORMATION-ARCHITECTURE.md`, `REFERENCE-ANALYSIS.md`, `QUALITY-AUDIT.md` | Desain, arsitektur informasi, analisis referensi, audit kualitas |

## `hardware/enclosure/`

| Berkas | Peran |
|---|---|
| `floodalert_case.scad` | Enclosure OpenSCAD: modul `case()` + `lid()` (jalur utama) |
| `params.csv` | Lembar ukur 26 parameter; `nilai_terukur` diisi dari pengukuran nyata |
| `README.md` | Orientasi cetak, gate LCD/tegangan/daya sebelum merangkai |
| `codemap.md` | Peta detail enclosure |
| `cadquery/README.md`, `README-IMPORT.md` | Pengantar dan catatan impor CadQuery Rev B |
| `cadquery/cad/params.py` | Sumber dimensi tunggal (mm); tag `[PH]` = estimasi foto |
| `cadquery/cad/parts.py` | Definisi bagian-bagian kotak dan sensor |
| `cadquery/cad/geom.py` | Primitifa geometri |
| `cadquery/cad/build.py` | Perakitan + export STEP/STL/GLB (hasil tidak disimpan) |
| `cadquery/cad/drawings.py` | Pembuatan lembar gambar |
| `cadquery/cad/validate.py` | Validasi solid dan volume |
| `cadquery/docs/DESIGN.md`, `BOM.md`, `ASSEMBLY-AND-PRINT.md`, `REFERENCE-ANALYSIS.md`, `validation_results.md` | Dokumen model Rev B |

## `docs/`

| Berkas | Peran |
|---|---|
| `QUALITY-BAR.md` | Enam perintah verifikasi + hardware gate (definisi selesai) |
| `CODEMAPS/INDEX.md`, `ARCHITECTURE.md`, `MODULES.md`, `FILES.md` | Peta folder ini |
| `calibration.md` | Prosedur kalibrasi ambang dari pengukuran nyata (§7 = mode 4-level) |
| `lcd-ascii-ui.md` | Rincian UI ASCII LCD 20×4 |
| `visualisasi.md`, `monitor-preview.html` | Visualisasi alur dan pratinjau monitor |
| `adr/ADR-0001-satu-tingkat-peringatan-logic4.md` | Keputusan satu tingkat peringatan awal |
| `adr/ADR-0002-mode-4level-di-balik-flag.md` | Keputusan mode 4-level di balik flag build |
| `research/2026-11-29-prior-art-open-source.md` | Riset prior art open-source |
| `research/2026-11-29-proprietary-prior-art.md` | Riset produk properti |
| `research/2026-12-05-dynamic-context-pruning-optimization.md` | Riset optimasi konteks |
| `audit-2026-11-29.md`, `audit-2026-11-29-followup.md`, `audit-2026-11-30-maintainability.md`, `handoff-2026-12-05.md` | Audit dan serah terima kerja |
| `superpowers/README.md` | Indeks rencana/spesifikasi kerja |
| `superpowers/plans/*.md` (6 berkas) | Rencana implementasi bertanggal |
| `superpowers/specs/*.md` (5 berkas) | Spesifikasi desain bertanggal |
| `monitor-preview.html` | Pratinjau monitor statis |

## `scripts/` ★

| Berkas | Peran |
|---|---|
| `scripts/github-coordination.js` ★ | CLI koordinasi issue/PR GitHub; diuji `tests/repo/github-coordination.test.js` |

★ Belum terlacak git saat peta ini dibuat (working tree). Skrip sumber
pembuat codemap dari skill `codemap` berada relatif terhadap direktori dasar
skill tersebut, bukan di folder `scripts/` repo ini.

## Domain yang dikecualikan dari pelacakan

- `tests/**`, `docs/**`, semua `*.md`, gambar, dan artefak build dikecualikan
  dari pelacakan hash codemap per folder, tetapi sengaja disebut sebagai
  sumber kebenaran di peta-peta tersebut.
- `.slim/` adalah state lokal sesi/codemap yang di-gitignore; jangan commit
  isinya. `.github` tidak dilacak codemap.mjs (direktori tersembunyi) tetapi
  dirujuk manual.
