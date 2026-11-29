// secrets.example.h - salin menjadi secrets.h lalu isi kredensial.
// secrets.h TIDAK boleh di-commit (berisi kata sandi WiFi dan token).
//
//   cp firmware/FLOODALERT/secrets.example.h firmware/FLOODALERT/secrets.h
//
// Tanpa secrets.h, firmware masuk mode AP fallback:
//   SSID     : FLOODALERT-XXXX (XXXX = 4 digit heksadesimal terakhir MAC)
//   Sandi    : diturunkan dari MAC, dicetak di Serial saat boot
//   URL      : http://192.168.4.1 atau http://floodalert.local

#pragma once

// Kredensial WiFi 2,4 GHz. Template di bawah sengaja dikomentari.
// #define FLOODALERT_SSID "GANTI_SSID"
// #define FLOODALERT_PASS "GANTI_PASSWORD"

// Token dashboard (opsional). Tanpa ini, firmware memakai 12 digit hex MAC dan
// mencetak perintah enroll `curl -d t=<token> http://floodalert.local/` di
// Serial (POST, token di badan request). Token turunan MAC dapat dihitung orang
// di LAN: pakai hanya untuk demo tepercaya.
// Aturan token: 1-64 karakter, huruf/angka/_/-/. (tanpa Base64).
// #define FLOODALERT_TOKEN "ganti-token-panjang-dan-unik"

// Sandi OTA (opt-in, Task 4). Hanya aktif bila define ini ada dan >=8 karakter.
// JANGAN memakai FLOODALERT_TOKEN sebagai sandi OTA.
// #define FLOODALERT_OTA_PASS "ganti-sandi-ota-panjang"

// MQTT + Home Assistant discovery (opt-in, Task 4). Tanpa define ini, kode MQTT
// tidak dikompilasi sama sekali. WiFiClient ESP32 tidak menyelesaikan ".local":
// pakai alamat IP broker di LAN/IoT VLAN tepercaya.
// #define FLOODALERT_ENABLE_MQTT
// #define FLOODALERT_BROKER "192.0.2.10"

// Pola sensor terbalik (beberapa modul memberi LOW saat basah). Default false.
// #define FLOODALERT_SENSOR_INVERT true
