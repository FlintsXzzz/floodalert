// public_key.example.h — template untuk verifikasi firmware OTA bertanda tangan.
//
// Salin menjadi public_key.h (git-ignored) dan isi DENGAN KUNCI PUBLIK saja.
// JANGAN pernah menyimpan kunci privat di repositori atau di perangkat.
// Kunci produksi tidak dibuat oleh repositori ini.
//
//   cp firmware/FLOODALERT/public_key.example.h firmware/FLOODALERT/public_key.h
//
// public_key.h harus mendefinisikan:
//
//   #pragma once
//   #include <stddef.h>
//   #include <stdint.h>
//   extern const uint8_t PUBLIC_KEY[];      // DER SubjectPublicKeyInfo (RSA)
//   extern const size_t PUBLIC_KEY_LEN;
//
// Aktifkan dengan FLOODALERT_OTA_SIGNED + FLOODALERT_OTA_PASS di secrets.h
// DAN build flag -DUPDATE_SIGN. Tanpa public_key.h, OTA bertanda tangan mati.
