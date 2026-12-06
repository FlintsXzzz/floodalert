# Catatan Penghapusan Kode

## 2026-12-06 — Sesi cleanup dashboard

### Metode deteksi

- Ekspor tak terpakai di `dashboard/` diperiksa dengan pencarian referensi
  per nama (padanan manual ts-prune: hitung pemakaian di luar berkas
  definisi, termasuk `dashboard/tests/`). `npx knip` dicoba tetapi gagal
  jalan di lingkungan ini (`ArrayBuffer allocation failed` pada parser),
  jadi hasilnya tidak dipakai.
- Pemakaian lokal/variabel tak terpakai dijaga `noUnusedLocals` +
  `noUnusedParameters` pada `dashboard/tsconfig.json` lewat
  `npm run typecheck` — lolos sebelum dan sesudah perubahan.
- Firmware (`firmware/FLOODALERT/*.h`, `.ino`) diaudit baca-saja: hitung
  referensi tiap fungsi/makro di sketch + `tests/native`. Tidak ada
  fungsi/makro mati yang aman dihapus (rincian di bawah).

### Ekspor tak terpakai dihapus (kata `export` dicabut, tipe tetap dipakai internal)

- `dashboard/src/data/http/parseStatus.ts` — `ParsedStatus`
  (hanya dipakai sebagai tipe balik `parseStatus` di berkas yang sama)
- `dashboard/src/domain/levels.ts` — `LevelDef`, `LevelReading`
  (hanya dipakai internal di berkas yang sama)
- `dashboard/src/domain/types.ts` — `AlertKind`
  (hanya dipakai field `kind` pada `AlertEvent` di berkas yang sama)
- `dashboard/src/state/store.ts` — `Mode`, `AppState`
  (hanya dipakai internal di berkas yang sama)

Alasan aman: pencarian nama di seluruh `dashboard/src`, `dashboard/tests`,
`dashboard/docs`, dan `tests/repo` menunjukkan nol referensi eksternal.
Tipe-tipe ini terhapus saat kompilasi (type-only), jadi nol dampak runtime.

### Yang diperiksa dan SENGAJA tidak dihapus

- Firmware: helper internal `logic.h`/`mqtt.h` sudah `static inline` dan
  terpakai di berkasnya; fungsi yang hanya muncul di `tests/native`
  adalah API logika murni yang memang dikonsumsi tes host (bukan mati).
  Fungsi `logic4.h` terpakai lewat `level_sampling.h` pada build
  `FLOODALERT_MODE_4LEVEL`.
- Dashboard: `HttpError`, `errorDetail`, `classifyError` hanya dipakai
  `dashboard/tests/http.test.ts` di luar berkasnya — disengaja sebagai
  permukaan yang diuji, bukan kode mati.
- Semua dependensi `dashboard/package.json` terpakai (termasuk plugin
  Vite/singlefile lewat `vite.config.ts`); tidak ada dependensi dicabut.
- Konsolidasi ditolak: pemetaan kanal dashboard <-> firmware adalah
  cermin lintas bahasa yang dijaga tes kontrak (bukan duplikat bebas
  gabung), dan pasangan helper format yang mirip punya kontrak unit
  berbeda yang diuji terpisah.

### Sisa untuk tinjauan manual (tidak diubah sesi ini)

- Token desain di `dashboard/src/index.css` (mis. pemetaan tema yang
  utilitas Tailwind-nya belum tentu terpakai): bagian dari design
  system, biarkan sampai keputusan desain.

### Dampak

- Berkas diubah: 4 berkas dashboard, 6 baris (hanya kata `export`).
- Berkas dihapus: 0. Dependensi dicabut: 0.
- Perilaku runtime: tidak berubah (type-only).

### Verifikasi

- `npm run typecheck` (di `dashboard/`): lolos.
- `npm test` (di `dashboard/`): 38/38 lolos.
- `npm run build` (di `dashboard/`): lolos.
- `node --test tests/repo/*.test.js`: 111/111 lolos di awal sesi.
  Di akhir sesi 104/111 — 7 kegagalan ada di kontrak builder status
  firmware dan berasal dari refactor bersamaan di working tree yang
  sama (`status_json.h`), bukan dari perubahan sesi ini; berkas-berkas
  lane itu tidak disentuh. Build firmware tidak dijalankan ulang sesi
  ini karena alasan yang sama.
