---
name: verify-floodalert
description: "Verify the FLOODALERT water-level dashboard web UI by driving it like a user (demo mode locally, live mode only against a 4-level firmware build), and report the ESP32 firmware web/API surface as hardware-gated. Use when verifying dashboard routes, level/alert display, demo scenarios, or any claim that the dashboard works."
---

# Verify FLOODALERT

Skill ini menggerakkan permukaan utama yang bisa dijalankan lokal — dashboard
React/Vite di `dashboard/` — dan mencatat permukaan kedua (web/API tertanam di
firmware ESP32) sebagai tidak terjangkau tanpa perangkat keras. Pembaca
berikutnya adalah agen yang belum pernah melihat repo ini; semua perintah
di bawah adalah perintah nyata dari repo ini, bukan contoh.

## Interview repo (dasar skill ini)

- **Surface utama:** SPA dashboard, hash routes `#overview`, `#sensors`,
  `#alerts`, `#device`, `#history` (`dashboard/src/App.tsx`). Default demo
  (simulator bawaan, `localStorage floodalert:mode`).
- **Surface kedua:** `INDEX_HTML`/`CHART_HTML` + `/api/status`, `/api/config`,
  `/api/override`, `/api/history`, `/api/export`, `/chart` di
  `firmware/FLOODALERT/` — hanya hidup di ESP32 yang sudah di-flash.
- **Run:** `npm run dev` di `dashboard/` → Vite `http://127.0.0.1:5173`.
- **Isolate:** satu instance dev per run di port tetap 5173; jangan pernah
  menggerakkan instance yang tidak dimulai run ini. Dua run tidak boleh
  berbagi port yang sama — bila 5173 terpakai proses lain, berhenti dan
  laporkan, jangan rebut portnya.

## Launch

```bash
test -d dashboard/node_modules || npm --prefix dashboard install --no-package-lock
RUN_ID="$(date +%Y%m%d%H%M%S)"
mkdir -p "/tmp/floodalert-verify/$RUN_ID"
setsid npm --prefix dashboard run dev -- --port 5173 --strictPort --host 127.0.0.1 \
  > "/tmp/floodalert-verify/$RUN_ID/vite.log" 2>&1 &
echo $! > "/tmp/floodalert-verify/$RUN_ID/vite.pid"
for i in $(seq 1 30); do
  curl -fsS -m 2 http://127.0.0.1:5173/ >/dev/null 2>&1 && break
  sleep 1
done
```

Siap berarti **usable**, bukan sekadar proses menjawab: log Vite memuat
`Local:` dan `ready`, lalu `curl -fsS http://127.0.0.1:5173/` mengembalikan
200 dengan `<div id="root">`. Dashboard tidak punya data server; keadaan
awal deterministik = profil browser baru (mode demo, skenario Normal).
Teardown ada di **Cleanup**.

## Doctor

Jalankan sebelum drive pertama dan setiap kali ada yang terasa janggal:

```bash
bash .cursor/skills/verify-floodalert/scripts/doctor.sh \
  "http://127.0.0.1:5173" "/tmp/floodalert-verify/$RUN_ID/vite.pid"
```

Doctor memeriksa (read-only): proses dari PID file masih hidup dan port 5173
menjawab HTTP 200 berisi `id="root"`. (Klaim "log memuat Local:" dicek manual
di `vite.log` saat launch.) Keluar non-zero = instance tidak layak
digerakkan; relaunch dari Launch, jangan berharap pada instance yang sakit.
Vite butuh beberapa detik sampai `ready` — poll curl di Launch, jangan
sleep tetap.

## Drive

Harness: `agent-browser` (cek `agent-browser --help`). Dipilih karena
terbukti jalan di mesin ini dengan Chromium bawaannya; `playwright-cli`
butuh channel Chrome yang tidak terpasang di sini. Tidak ada `data-testid`
di dashboard; gunakan ref dari snapshot ARIA (`@eNN`).

```bash
agent-browser open http://127.0.0.1:5173/#overview
agent-browser snapshot
agent-browser eval "document.title"
agent-browser screenshot "/tmp/floodalert-verify/$RUN_ID/overview.png"
agent-browser close
```

Aturan drive: snapshot dulu, klik/fill memakai ref `eNN` dari snapshot
terbaru, snapshot lagi setelah setiap perubahan tampilan. Menu/panel demo:
tombol `Open demo scenarios` (mobile) atau pemicu dialog demo di header
membuka `<dialog>` berjudul "Demo scenarios" dengan radio
Normal / Level 1 / Level 2 / Level 3 / Level 4 / Disconnected / Sensor fault.
Pilih skenario statis (Normal, Level 4) untuk bukti deterministik — simulator
bergerak sendiri pada mode lain.

Permukaan firmware (tertanam) **tidak bisa digerakkan lokal**: tidak ada
harness HTTP host; `tests/native` hanya mengompilasi `logic.h`. Laporkan
sebagai verified-unreachable dengan prasyarat konkret "ESP32 ter-flash +
terhubung LAN/AP" dan rute yang dicoba (lihat
`features/firmware-embedded-web.md`). Jangan tandaikan sebagai terverifikasi.

## Evidence

Simpan bukti di `/tmp/floodalert-verify/$RUN_ID/` — bukti selamat dari
cleanup, dan keberadaannya dicek di lokasi bernama itu setelah teardown:

- snapshot ARIA (teks) yang menunjukkan identitas aplikasi + keadaan hasil,
- screenshot yang menunjukkan aksi **dan** keadaan sesudahnya, bukan hanya
  layar akhir,
- untuk klaim mutasi: bacaan kedua read-only dari tampilan pengguna lain
  (mis. pindah route lalu kembali),
- untuk perintah repo: stdout/stderr + exit code (lihat Gotchas di map).

Standar bukti: gerakkan jalur pengguna nyata (klik radio skenario, tombol,
link route), bukan setter internal atau endpoint test-only. Mock hanya
diizinkan bila batas produksi sudah mengisolasi sistem eksternal — mode demo
dashboard memang simulator resmi, jadi klaim live tidak boleh dibuktikan
dengan mode demo.

## Cleanup

```bash
agent-browser close
kill -- -"$(cat "/tmp/floodalert-verify/$RUN_ID/vite.pid")"
sleep 2
curl -fsS -m 2 http://127.0.0.1:5173/ >/dev/null 2>&1 && echo "MASIH HIDUP" || echo "port 5173 bebas"
test -d "/tmp/floodalert-verify/$RUN_ID"
```

Bunuh grup proses (`kill -- -PGID`) karena Launch memakai `setsid`: PID di
file adalah pemimpin grup npm, dan Vite adalah anaknya — membunuh npm saja
meninggalkan Vite hidup (terbukti saat skill ini dibuktikan). Jangan pernah
membunuh berdasarkan nama proses (`pkill vite` dilarang): bunuh hanya grup
yang dimulai run ini. Cleanup
menghapus instance dan state sementara (profil browser, server dev), tidak
pernah bukti di `/tmp/floodalert-verify/$RUN_ID/`.

## Helpers

- `scripts/doctor.sh` — cek kelayakan instance. Eksekusi:
  `bash .cursor/skills/verify-floodalert/scripts/doctor.sh <url> <pidfile>`
  (atau `./scripts/doctor.sh …` dari direktori skill ini). Exit 0 = layak
  digerakkan; non-zero = tidak layak.

## Feature map

Baca `features/README.md` sebelum drive apa pun. Bila perilaku aplikasi
berbeda dari map, itu drift dokumen (perbaiki map) atau regresi produk
(laporkan) — jangan papering di skill ini.
