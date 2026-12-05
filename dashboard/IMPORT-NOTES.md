# Catatan impor dashboard

Sumber: `floodalert-dashboard.zip` (md5 `8237eccf53b1993c2da56f7df1dc26cc`),
diimpor 2026-12-05 sebagai teks sumber saja ke folder ini (akar zip
`floodalert-dashboard/` dibuka satu tingkat).

Tidak diimpor: `package-lock.json` (mengikuti aturan repo: tidak ada perubahan
lockfile tanpa izin eksplisit; buat ulang dengan `npm install`), `node_modules/`,
dan hasil build `dist/`/`dist-single/`.

## Hubungan dengan firmware di repo ini

- Kontrak yang diharapkan dashboard (`docs/API-CONTRACT.md`,
  `src/data/http/parseStatus.ts`) adalah bentuk Fase 2 master prompt:
  `device_id`, `online`, `water_level`, `sensors.level_1..4`, `status`,
  `timestamp`, `wifi`, `uptime_s`, `firmware`, `ip`. Firmware repo ini kini
  menyajikan kunci tersebut **pada mode 4-level** (`FLOODALERT_MODE_4LEVEL`);
  mode default 1-level tetap 20 kunci lama sehingga dashboard live terhadap
  mode default akan menolak payload (pesan kontraktual yang jelas, bukan
  fallback diam-diam ke data simulasi).
- Pernyataan README upstream bahwa "firmware belum menyajikan API ini" sudah
  tidak berlaku untuk mode 4-level.
- Dashboard ini aplikasi terpisah (Vite/React): tidak dibangun oleh CI repo
  dan bukan bagian dari `web_ui.h` firmware, yang tetap menjadi UI resmi di
  perangkat.

## Menjalankan

```bash
cd dashboard
npm install
npm test          # vitest: logika level, parser API, aturan alert
npm run typecheck
npm run build:single   # satu berkas HTML mandiri (mode yang sama dengan
                       # "FLOODALERT Monitor.html" pada lampiran awal)
```

Butuh Node 20+. Mode demo (simulator) adalah default; pilih
Device → Data source → Live device untuk menunjuk perangkat nyata.
