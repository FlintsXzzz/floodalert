---
description: Perubahan MQTT / Home Assistant discovery FLOODALERT
---

MQTT opsional saat compile. Semua kode tetap di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`.

Kendala mutlak:
- Broker `FLOODALERT_BROKER`; jangan placeholder (`GANTI_BROKER`, `192.0.2.10` hanya broker CI TEST-NET-1, tidak nyata; broker nyata bukan placeholder).
- Tepat 7 entitas discovery; format topik `homeassistant/<component>/<node>/<id>/config`.
- Binary sensor payload_on/off `"true"`/`"false"`.
- Jangan menerbitkan JSON terpotong; buffer 1536 B, timeout TCP 2 s, tolak terpotong.
- LWT diset sebelum CONNECT.
- Prefiks `floodalert`.
- `FLOODALERT_OTA_PASS` minimal 8 karakter, tidak boleh sama `FLOODALERT_TOKEN`; OTA di `floodalert.local:8266`.
- Env `esp32dev-ota` dan `esp32dev-mqtt-ota` CI memakai sandi contoh publik — tidak boleh di-flash ke perangkat nyata.
- `mqtt.h` tetap utuh di dalam `#if defined(FLOODALERT_ENABLE_MQTT)`; tepat empat env PlatformIO.

Setelah perubahan (sequential, satu per satu, tidak paralel):
1. `pio run -d firmware/FLOODALERT -e esp32dev` (tanpa MQTT, tetap build tanpa kode MQTT)
2. `pio run -d firmware/FLOODALERT -e esp32dev-mqtt`
3. `pio run -d firmware/FLOODALERT -e esp32dev-mqtt-ota`
4. `node --test tests/repo/*.test.js`
5. Flash <=90% di tiap env; `secrets.h` tidak dikomit.
