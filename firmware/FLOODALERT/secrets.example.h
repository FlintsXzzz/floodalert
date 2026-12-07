// secrets.example.h - salin menjadi secrets.h lalu isi kredensial.
// secrets.h TIDAK boleh di-commit (berisi kata sandi WiFi dan token).
//
//   cp firmware/FLOODALERT/secrets.example.h firmware/FLOODALERT/secrets.h
//
// Tanpa secrets.h, firmware masuk mode AP fallback:
//   SSID     : FLOODALERT-XXXX (XXXX = 4 digit heksadesimal terakhir MAC)
//   Sandi    : 32 hex acak per perangkat (bukan turunan MAC), disimpan di NVS
//              dan dicetak HANYA ke Serial lokal saat provisioning
//   URL      : http://192.168.4.1 atau http://floodalert.local

#pragma once

// Kredensial WiFi 2,4 GHz. Template di bawah sengaja dikomentari.
// #define FLOODALERT_SSID "GANTI_SSID"
// #define FLOODALERT_PASS "GANTI_PASSWORD"

// Token dashboard (opsional). Tanpa ini, firmware MEMBUAT token acak 128-bit
// (32 hex, esp_fill_random setelah bootloader_random_enable) sekali, menyimpannya
// di NVS (plaintext; enkripsi hardware dicatat terpisah). Token TIDAK dicetak ke
// Serial dan TIDAK ditampilkan di LCD. Token lama 16-hex sudah tidak diterima.
// Enrolmen: serahkan token yang sudah disediakan sekali lewat POST ke /.
// Bila didefinisikan manual (faValidConfiguredToken): 32-64 karakter cookie-safe
// huruf/angka/_/-/. (tanpa Base64/spasi), TIDAK boleh sama dengan sandi OTA;
// ditolak bila kosong/lemah -> token acak 128-bit. Tidak pernah dicetak; token
// bukan pengganti TLS. Enrol POST / badan text/plain + Origin -> cookie floodalert_auth
// HttpOnly SameSite=Strict; tidak via query. Hanya cookie; bukan X-FLOODALERT-TOKEN.
// #define FLOODALERT_TOKEN "0123456789abcdef0123456789abcdef"

// Sandi AP fallback (opsional). Dipakai hanya bila faValidApPass lolos:
// 8..63 karakter ASCII printable, tidak satu karakter berulang; static_assert
// 8..63. Tanpa atau bila lemah, firmware membuat sandi acak per perangkat
// 128-bit (32 hex) di NVS kunci ap_pass; sandi tidak turunan MAC, tidak dibuat
// di repositori. Sandi AP dicetak ke Serial lokal untuk provisioning.
// Trusted LAN; tidak TLS.
// #define FLOODALERT_AP_PASS "ganti-sandi-ap-panjang"

// Sandi OTA (opt-in). Hanya aktif bila define ini ada, panjang 12-64,
// memuat >=3 dari 4 kelas (huruf kecil, huruf besar, angka, simbol), dan tidak
// satu karakter berulang. JANGAN memakai FLOODALERT_TOKEN sebagai sandi OTA.
// Sandi memberi integritas, BUKAN autentisitas. Untuk firmware signed aktifkan
// FLOODALERT_OTA_SIGNED dan sediakan public_key.h (kunci publik saja; kunci
// produksi TIDAK dibuat/disimpan di repositori ini) DAN build flag -DUPDATE_SIGN.
// Tanpa public_key.h, OTA bertanda tangan dimatikan (fail-closed).
// Kunci privat disimpan aman di luar repositori; binary ditandatangani; tanpa
// itu tidak ada firmware signing. Sandi OTA tidak dibuat di repositori, tidak
// ada keluaran secret. "Ci-0ta-Passw0rd!" HANYA sandi dummy CI publik
// (platformio.ini), jangan dipakai perangkat nyata.
// #define FLOODALERT_OTA_PASS "GANTI_SANDI_OTA_KUAT"
// #define FLOODALERT_OTA_SIGNED

// MQTT + Home Assistant discovery (opt-in). Tanpa define ini, kode MQTT tidak
// dikompilasi sama sekali. Kredensial broker (bukan token dashboard):
// #define FLOODALERT_ENABLE_MQTT
// #define FLOODALERT_BROKER "192.0.2.10"
// #define FLOODALERT_MQTT_USER "ganti-user-broker"
// #define FLOODALERT_MQTT_PASS "ganti-sandi-broker"
// TLS terverifikasi (wajib CA; tidak ada setInsecure()); port default 8883:
// #define FLOODALERT_MQTT_TLS
// #define FLOODALERT_MQTT_CA_CERT "-----BEGIN CERTIFICATE-----\\n...\\n-----END CERTIFICATE-----\\n"
// Port broker (opsional; default 1883, atau 8883 bila TLS):
// #define FLOODALERT_MQTT_PORT 1883
// Kredensial broker keduanya atau tidak; default tanpa kredensial plaintext
// trusted LAN; tidak memakai token dashboard; tujuh entitas HA; kode MQTT
// hanya terkompilasi bila FLOODALERT_ENABLE_MQTT; broker 192.0.2.10 TEST-NET-1
// hanya CI. TLS tanpa klaim pengganti autentikasi aplikasi.

// Default /api/history, /api/export dan /chart publik. Definisikan ini untuk
// mewajibkan token dashboard pada ketiga endpoint baca; / dan /api/status
// tidak berubah; hanya mutasi POST + Origin yang selalu bertoken:
// #define FLOODALERT_AUTH_PUBLIC_READS
// Tambahkan flag Secure pada cookie (hanya bila dilayani lewat TLS):
// #define FLOODALERT_COOKIE_SECURE

// Pola sensor terbalik (beberapa modul memberi LOW saat basah). Default false.
// #define FLOODALERT_SENSOR_INVERT true
