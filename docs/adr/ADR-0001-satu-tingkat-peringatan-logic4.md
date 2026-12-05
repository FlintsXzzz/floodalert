# ADR-0001 — Satu tingkat peringatan; `logic4.h` dorman

> **Diperbarui sebagian oleh [ADR-0002](ADR-0002-mode-4level-di-balik-flag.md) (2026-12-05):**
> pemilik menyetujui migrasi 4-level di balik flag `FLOODALERT_MODE_4LEVEL` dengan mode
> 1-level tetap default. Keputusan di bawah tetap berlaku untuk mode default; teks
> historisnya tidak ditulis ulang.

## Konteks

Proposal FLOODALERT dan `AGENTS.md` mengunci **satu** tingkat peringatan saja: normal atau bahaya. `docs/lcd-ascii-ui.md` melarang menambah level peringatan. `/api/status` sudah pada kontrak 20 kunci dan satu field `alarm`.

Namun repositori juga mengandung `firmware/FLOODALERT/logic4.h` + `tests/native/test/test_logic4/test_logic4.cpp`: implementasi empat tingkat (`NORMAL/WASPADA/SIAGA/BAHAYA`) yang **di-track** dan dijalankan oleh `pio test`, tetapi **tidak di-include** oleh `FLOODALERT.ino`. Rencana `docs/superpowers/plans/2026-12-01-floodalert-4level-migration.md` menyatakan persetujuan pemilik, namun kontrak proyek belum berubah. Tes `test_logic4` lulus, memberi kesan fitur aktif padahal tidak.

Temuan ini ditandai **F-07**. Master prompt remediasi secara eksplisit **tidak** mengizinkan perubahan desain tanpa persetujuan.

## Keputusan

**Pertahankan model satu tingkat.** `logic4.h` dan `test_logic4` **tidak diaktifkan** di firmware, **tidak dihapus otomatis**, dan **tidak** digunakan untuk mengubah dashboard/LCD. Firmware mempertahankan `faWetDecision` + `faOutputPolicy` satu-tingkat. Pemilik proyek wajib memilih satu di antara dua alternatif di bawah; tidak ada perubahan default otomatis.

## Dua alternatif

### A. Pertahankan satu tingkat (disarankan, status quo)

- Biarkan `logic4.h` sebagai **kode dorman** yang jelas ditandai non-produksi (README komentar) **atau** hapus di langkah terpisah setelah persetujuan pemilik.
- Tandai `docs/superpowers/plans/2026-12-01-floodalert-4level-migration.md` sebagai **tidak disetujui / ditolak** untuk kontrak aktif.
- Pastikan tes `test_logic4` tidak menyesatkan: beri nama `test_logic4_dorman` atau pindahkan ke direktori non-produksi; catat di `docs/QUALITY-BAR.md` bahwa 7 tes tambahan tidak dikompilasi ke firmware.
- Proposal, `AGENTS.md`, `docs/lcd-ascii-ui.md`, kontrak `/api/status`, dashboard tetap satu tingkat.

### B. Migrasi penuh ke empat tingkat (memerlukan persetujuan eksplisit pemilik)

- `#include "logic4.h"` di firmware; ganti `faWetDecision` dengan `fa4*`; satu-satunya output alarm diganti model level + histeresis/debounce `fa4DebounceInput` + `fa4ApplyLevelHysteresis`.
- LCD: tambah layar level; tetap melarang membuat LCD memengaruhi keputusan alarm; durasi/prioritas `faLcdChooseState` diperbarui.
- API: kontrak breaking — tambah `level` dll; naikkan versi; migrasi dashboard `web_ui.h`, `mqtt.h` 7 entitas + discovery, tes repo `firmware.test.js`/`mqtt.test.js`, `docs/QUALITY-BAR.md`, `AGENTS.md`, proposal.
- Hardware gate tambahan: bukti kalibrasi per level dan pengujian fisik.

## Konsekuensi

- **A:** risiko terbatas; kekeliruan pembacaan (kode dorman dihitung tes) harus diatasi dokumentasi; tidak ada perubahan runtime.
- **B:** fitur lebih kaya namun mematahkan kontrak yang dikunci tes + proposal; biaya dan risiko tinggi; **di luar cakupan remediasi**.

## Catatan

F-18 (kebijakan buzzer sensor fault) dan F-12 (persistensi mode `test`) adalah keputusan desain terpisah dan **tidak** dibuka oleh ADR ini.
