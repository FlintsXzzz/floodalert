---
description: Perubahan aman pada state machine LCD 20×4 ASCII FLOODALERT
---

Pekerjaan LCD berisiko tinggi karena geometri persis dan aturan prioritas.

Kendala mutlak:
- Setiap baris tepat 20 karakter ASCII murni setelah `faPadRow`.
- Prioritas tetap: `alarm air > sensor rusak > monitor > info > splash/boot` (`info`, bukan `ready`).
- LCD tidak boleh menentukan status alarm; `faLcdChooseState` murni di `logic.h`, tidak mempengaruhi keputusan alarm.
- Cache mencegah penulisan I²C yang tidak perlu.
- `FaLcdState` + `faLcdChooseState` + `faPadRow` dipertahankan; urutan `delay()` tidak dipakai.
- Setiap baris `function` di dalam HTML/JS diindentasi satu spasi.

Sebelum mengubah layar:
1. Baca `docs/lcd-ascii-ui.md`.
2. Pastikan frame baru 20 kolom + ASCII murni; setiap baris tepat 20 karakter ASCII.
3. Tambah/perbarui tes native untuk frame baru.
4. Verifikasi alarm air tetap mengalahkan layar dekoratif.
5. Jalankan `pio test -d tests/native -e native` lalu `node --test tests/repo/*.test.js`.
