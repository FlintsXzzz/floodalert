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

// Token dashboard (opsional). Tanpa ini, firmware MEMBUAT token acak 64-bit
// (16 heks, dua esp_random()) sekali, menyimpannya di NVS, TIDAK mencetaknya ke Serial.
// Pada boot pertama (belum pernah enroll) token sementara ditampilkan di LCD
// `TOKEN (CATAT)` sampai Anda menyerahkan sekali lewat POST; setelah itu token
// tetap. Aturan token bila didefinisikan manual: 1-64 karakter huruf/angka/_/-/.
// (tanpa Base64). PENTING: ganti token di LCD hanya di LAN tepercaya.
// #define FLOODALERT_TOKEN "ganti-token-panjang-dan-unik"

// Sandi OTA (opt-in, Task 4). Hanya aktif bila define ini ada, panjang 12-64,
// memuat >=3 dari 4 kelas (huruf kecil, huruf besar, angka, simbol), dan tidak
// satu karakter berulang. JANGAN memakai FLOODALERT_TOKEN sebagai sandi OTA.
// Tidak ada firmware signing OTA; LAN tepercaya saja.
// #define FLOODALERT_OTA_PASS "Ci-0ta-Passw0rd!"

// MQTT + Home Assistant discovery (opt-in, Task 4). Tanpa define ini, kode MQTT
// tidak dikompilasi sama sekali. WiFiClient ESP32 tidak menyelesaikan ".local":
// pakai alamat IP broker di LAN/IoT VLAN tepercaya.
// #define FLOODALERT_ENABLE_MQTT
// #define FLOODALERT_BROKER "192.0.2.10"

// Pola sensor terbalik (beberapa modul memberi LOW saat basah). Default false.
// #define FLOODALERT_SENSOR_INVERT true
