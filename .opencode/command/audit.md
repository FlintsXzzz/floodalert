---
description: Audit ketat kebenaran, keamanan, dan kualitas tanpa mengubah berkas
---

Lakukan audit ketat pohon saat ini terhadap `AGENTS.md` dan `docs/QUALITY-BAR.md`. **Hanya baca; tidak ada pengeditan.**

Kategori (berurutan):
1. Kebenaran (kebijakan sensor, histeresis, deteksi fault, prioritas LCD `alarm air > sensor rusak > monitor > info > splash/boot`, satu level peringatan, `ACTION_GATE_MS`, `/api/status` 20 kunci, `logic.h` murni, `loop()` tanpa `delay()`, kunci NVS, `FaLcdState`, `faLcdChooseState`, `faPadRow`, dua literal `R"slx(...)"`, `loop()` tanpa `delay()`, `#if defined(FLOODALERT_ENABLE_MQTT)`, `ACTION_GATE_MS`, peta pin, ambang tidak final)
2. Kemudahan pemeliharaan (duplikasi, murni vs impure, kode mati, ukuran berkas, penguncian bentuk oleh tes)
3. Keamanan (`/api/config` dan `/api/override` hanya POST, Origin persis scheme + authority `faOriginAllowed`, `Origin ditolak`, auth, secrets `secrets.h`, `FLOODALERT_OTA_PASS` minimal 8 bukan sama `FLOODALERT_TOKEN`, OTA CI tidak di-flash, MQTT broker bukan placeholder, CSRF, jangan bocor kunci)
4. Pergeseran dokumentasi (bahasa Indonesia, placeholder `[Isi]`, `[TEMPAT LOGO RESMI SEKOLAH]`, tidak menyebut proyek pendahulu, angka tanpa pengukuran, RAB `Rp168.000`/`Rp203.000`)
5. Status hardware gate (tidak boleh menandai lulus tanpa bukti pengukuran nyata)

Keluaran:
- Tabel temuan dengan severity **Blocker / High / Medium / Low**
- Referensi `berkas:baris` tepat
- Urutan remediasi yang disarankan
- Pernyataan eksplisit hardware gate mana yang masih PENDING
