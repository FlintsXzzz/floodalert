---
description: Perubahan MQTT / Home Assistant discovery FLOODALERT
---

MQTT opsional saat compile. Semua kode tetap di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`.

Kendala mutlak:
- Broker `FLOODALERT_BROKER`; jangan placeholder (`GANTI_BROKER`, `192.0.2.10` hanya broker CI TEST-NET-1, tidak nyata; broker nyata bukan placeholder). MQTT hanya dikompilasi bila `FLOODALERT_ENABLE_MQTT`; default mati; hanya aktif di `NET_STA`.
- Tepat 7 entitas discovery; format topik `homeassistant/<component>/<node>/<id>/config`.
- Binary sensor payload_on/off `"true"`/`"false"`.
- Jangan menerbitkan JSON terpotong; buffer 1536 B, timeout TCP 2 s, tolak terpotong.
- LWT diset sebelum CONNECT.
- Prefiks `floodalert`.
- Kredensial broker opsional `FLOODALERT_MQTT_USER` + `FLOODALERT_MQTT_PASS` (keduanya atau tidak sama sekali); **default tanpa kredensial plaintext** trusted LAN; kredensial terpisah, **tidak memakai ulang `FLOODALERT_TOKEN`**. TLS opsional `FLOODALERT_MQTT_TLS`: `setCACert`, **`FLOODALERT_MQTT_CA_CERT` wajib**, **tanpa `setInsecure`, tanpa bypass CA**, port `FLOODALERT_MQTT_PORT` default **1883** atau **8883** TLS. **Client id acak per boot non-MAC**; tidak ada keluaran secret. LWT `offline`/`online`.
- `FLOODALERT_OTA_PASS` **minimal 12 karakter**, **≥3 dari 4 kelas** (huruf kecil, huruf besar, angka, simbol), **tidak satu karakter berulang** (`faValidOtaPass`, 12–64), **tidak boleh sama `FLOODALERT_TOKEN`**; OTA mati bawaan, hanya aktif bila ditentukan & valid; OTA di `floodalert.local:8266`. Sandi memberi integritas bukan autentisitas; signed OTA opsional `FLOODALERT_OTA_SIGNED` + `-DUPDATE_SIGN` + `public_key.h` (publik; privat di luar repo), fail-closed. Tidak ada secret yang dibuat/di-cetak.
- Env `esp32dev-ota` dan `esp32dev-mqtt-ota` CI memakai sandi dummy publik `Ci-0ta-Passw0rd!` CI-only — tidak boleh di-flash ke perangkat nyata.
- `mqtt.h` tetap utuh di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`; tepat empat env PlatformIO.

Setelah perubahan (sequential, satu per satu, tidak paralel):
1. `pio run -d firmware/FLOODALERT -e esp32dev` (tanpa MQTT, tetap build tanpa kode MQTT)
2. `pio run -d firmware/FLOODALERT -e esp32dev-mqtt`
3. `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota`
4. `node --test tests/repo/*.test.js`
5. Flash <=90% di tiap env; `secrets.h` tidak dikomit.
