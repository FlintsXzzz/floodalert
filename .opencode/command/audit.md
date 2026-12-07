---
description: Audit ketat kebenaran, keamanan, dan kualitas tanpa mengubah berkas
---

Lakukan audit ketat pohon saat ini terhadap `AGENTS.md` dan `docs/QUALITY-BAR.md`. **Hanya baca; tidak ada pengeditan.**

Kategori (berurutan):
1. Kebenaran (kebijakan sensor, histeresis, deteksi fault, prioritas LCD `alarm air > sensor rusak > monitor > info > splash/boot`, satu level peringatan mode default (mode 4-level ADR-0002), `ACTION_GATE_MS`, `/api/status` 20 kunci (35 gabungan mode 4-level), `logic.h` murni, `loop()` tanpa `delay()`, kunci NVS, `FaLcdState`, `faLcdChooseState`, `faPadRow`, dua literal `R"slx(...)"`, `loop()` tanpa `delay()`, `#if defined(FLOODALERT_ENABLE_MQTT)`, `ACTION_GATE_MS`, peta pin, ambang tidak final)
2. Kemudahan pemeliharaan (duplikasi, murni vs impure, kode mati, ukuran berkas, penguncian bentuk oleh tes)
3. Keamanan (`/api/config` dan `/api/override` hanya POST + Origin wajib + token, Origin persis scheme + authority `faOriginAllowed`, `Origin ditolak`, GET tidak memutasi, `ACTION_GATE_MS = 300UL`, throttle auth per IP `faAuthBackoffMs` cap 60 s `429` terpisah, auth; `/api/status` + `/` publik, `/api/config` baca bertoken, `/api/history`/`/api/export`/`/chart` publik kecuali `FLOODALERT_AUTH_PUBLIC_READS`; token cookie `floodalert_auth` HttpOnly SameSite=Strict `FLOODALERT_COOKIE_SECURE` opsional, tidak query, tidak dicetak, random 128-bit 32 hex atau `FLOODALERT_TOKEN` valid, `X-FLOODALERT-TOKEN` tidak dipakai; secrets `secrets.h` gitignored; `FLOODALERT_OTA_PASS` minimal 12 ≥3 kelas tidak satu karakter berulang bukan sama `FLOODALERT_TOKEN`, OTA mati bawaan, signed OTA `FLOODALERT_OTA_SIGNED`+`UPDATE_SIGN`+`public_key.h` fail-closed, privat di luar repo; OTA CI dummy `Ci-0ta-Passw0rd!` tidak di-flash; MQTT broker bukan placeholder, kredensial `FLOODALERT_MQTT_USER/PASS` keduanya, default plaintext trusted LAN, TLS `FLOODALERT_MQTT_TLS`+`FLOODALERT_MQTT_CA_CERT` tanpa setInsecure, port 1883/8883, tujuh entitas, tidak memakai token dashboard; CSRF; jangan bocor kunci/secret; CSP `default-src 'none'; style-src 'unsafe-inline'; script-src 'unsafe-inline'; connect-src 'self'; frame-ancestors 'none'`, `X-Frame-Options: DENY`, nosniff, no-referrer, no-store, `Secure` bila `FLOODALERT_COOKIE_SECURE`; trusted LAN tidak TLS; `server.collectHeaders(collectHeaders, 4)` sebelum `server.begin()`; `collectHeaders({"Cookie",...})` stale)
4. Pergeseran dokumentasi (bahasa Indonesia, placeholder `[Isi]`, `[TEMPAT LOGO RESMI SEKOLAH]`, tidak menyebut proyek pendahulu, angka tanpa pengukuran, RAB `Rp168.000`/`Rp203.000`)
5. Status hardware gate (tidak boleh menandai lulus tanpa bukti pengukuran nyata)

Keluaran:
- Tabel temuan dengan severity **Blocker / High / Medium / Low**
- Referensi `berkas:baris` tepat
- Urutan remediasi yang disarankan
- Pernyataan eksplisit hardware gate mana yang masih PENDING
