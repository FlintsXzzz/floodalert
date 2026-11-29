# Riset produk properti (closed-source) untuk FLOODALERT — 2026-11-29

Tujuan: mempelajari produk komersial dan sistem operasional untuk mengambil
**mekanisme** yang bisa diterapkan di FLOODALERT, tanpa menyalin kode tertutup
dan tanpa mengubah batasan desain di `AGENTS.md`. Ini kelanjutan dari
`docs/research/2026-11-29-prior-art-open-source.md` (proyek open-source).

Catatan sumber: permintaan awal memakai layanan riset mendalam berbayar, tetapi
saldo dompet tidak cukup sehingga tidak ada laporan yang dihasilkan dari jalur
itu. Riset ini memakai dokumentasi produk, manual, dan makalah yang diambil
langsung dari sumbernya. Klaim yang hanya berasal dari potongan hasil pencarian
atau blog vendor diberi penanda tersendiri.

## Verifikasi ulang dengan Exa dan Firecrawl (2026-11-29)

Bagian ini menambah bukti yang dikumpulkan lewat Exa (pencarian dan fetch) serta
Firecrawl (pencarian dan scrape) setelah jalur berbayar tidak dapat dipakai.
Semua tautan di bawah berasal dari hasil kedua layanan itu; manual yang di-fetch
diperiksa sebagai dokumen asli, bukan ringkasan pihak ketiga.

| Sumber | Jenis bukti | Fakta yang relevan untuk FLOODALERT |
| --- | --- | --- |
| Solinst Levelogger 6 User Guide, 5 Nov 2026 — https://www.solinst.com/products/dataloggers-and-telemetry/3001-levelogger-series/operating-instructions/user-guide/3001-user-guide.pdf | Manual resmi, di-fetch | Sensor konduktivitas 4 elektrode platinum; rentang penuh 0–100.000 µS/cm, terkalibrasi 50–80.000 µS/cm; akurasi ±1% pada 5.000–80.000 µS/cm; resolusi ±0,1 µS/cm; dinormalkan ke 25 °C; titik kalibrasi pengguna 1413/5000/12880/80000 µS. Kalibrasi tiap awal proyek atau minimal dua kali setahun; dua titik yang mengapit kisaran lapangan; larutan dan alat 10–30 °C, stabil 10–20 s; bilas dengan air deionisasi lalu larutan; ketuk/aduk untuk menghilangkan gelembung; tunggu 2–3 menit; koefisien suhu baku 2,00. |
| In-Situ Aqua TROLL 100/200 Operator's Manual, doc 0061342 — https://in-situ.com/pub/media/support/documents/AquaTROLL100-200-Manual.pdf | Manual resmi, di-fetch | Kalibrasi konduktivitas 100–60.000 µS/cm. Tiga syarat mutlak: larutan tidak tercemar/terencerkan, probe dan larutan bersuhu sama, sel ukur penuh tanpa gelembung. Untuk seri 200, lepas penutup hidung karena gelembung berasal dari sana. |
| AquaAlert LW Series — https://ledinc.com/zone-water-leak-detection-lw-series/ | Halaman produk produsen | Zona dipantau penuh dengan resistor ujung 15 kΩ ½ W; hijau = normal; air = alarm (merah, sonalert, relay bantu); kabel putus atau kabel dalam sensor putus = gangguan (kuning); alarm tetap terkunci sampai kondisi diperbaiki; tombol akui hanya mematikan suara, penanda merah tetap menyala. |
| FluidWatch — https://ram-tek.com/wp-content/uploads/2021/04/fwim.pdf | Manual sistem | Memantau kapasitansi kabel koaksial; dua relay SPDT normalnya berenergi dan **putus** saat alarm maupun kabel putus (fail-safe); hijau normal, kuning kabel putus, merah kabel basah; merah saat kering berarti hubung singkat, diperiksa dengan ohmmeter. Ada tombol uji dan tombol senyap yang bisa dinonaktifkan. |
| Eco-6+ six-zone panel — https://ftwatertreatment.co.uk/wp-content/uploads/eco6-manual-amended-may26.pdf | Manual sistem | Relay terpisah untuk tiap zona, relay gabungan untuk kebocoran, relay gabungan untuk putus/gangguan, dan relay suara — contoh pemisahan status gangguan dari status bahaya. |
| Vertiv Geist Flood Sensor — https://www.vertiv.com/en-us/products-catalog/monitoring-control-and-management/monitoring/vertiv-flood-sensor/ | Halaman produk + brosur — https://www.vertiv.com/49f332/globalassets/shared/vertiv-geist-environmenta-lsensors-fs15_datasheet_en-na_sl-70420-web.pdf | Sensor banjir **berbasis konduktivitas 0–5 VDC**, berbagai panjang, kompatibel dengan rPDU dan monitor lingkungan. Membuktikan prinsip fisika FLOODALERT dipakai secara komersial; antarmuka 0–5 V tidak cocok untuk GPIO ESP32 tanpa penggeser. |
| Eaton Powerware Water Leak Sensor Guide, S 164201682 Rev 1 — https://files.server-rack-online.com/eaton/Eaton-Water-Sensor-Manual.pdf | Manual resmi, di-scrape | Kenaikan konduktivitas saat air meresap ke kabel detektor memicu alarm; pengaturan web memakai tipe alarm `Normal Open` + `Water Leak`; halaman ERM menampilkan alarm dan mencatat kejadian; UI mengekspos set point bawah/atas, **histeresis**, dan offset kalibrasi per kanal. |
| ATO Water Leakage Sensor V1.00 — https://www.ato.com/Content/doc/water-leakage-sensor-user-manual.pdf | Manual resmi, di-scrape | Menguatkan dan membandingkan perubahan impedansi saat elektrode terendam; keluaran relay kering atau tinggi/rendah; isolasi penuh daya dan keluaran untuk anti-interferensi; opsi DC 5 V atau 7–36 V; IP68; titik deteksi tiap ~10 cm. |

### Penyesuaian terhadap rekomendasi sebelumnya

1. **Kalibrasi makin spesifik.** Tambahkan ke `docs/calibration.md`: kalibrasi di
   awal tiap sesi atau minimal dua kali setahun, dua larutan yang mengapit
   kisaran yang diharapkan, suhu larutan dan probe disamakan dalam 10–30 °C,
   tunggu 2–3 menit hingga stabil, dan bilas dengan air deionisasi. Ini
   memperkuat poin 1 di bawah tanpa menambah alat.
2. **Status gangguan harus berbeda dari status bahaya.** AquaAlert, FluidWatch,
   dan Eco-6+ semua memisahkan "kabel putus/gangguan" dari "tergenang air".
   Terjemahan untuk kita tetap `SENSOR?` yang fail-loud, bukan level peringatan
   ketiga: LCD menunjukkan ketidakpastian, buzzer tetap dikunci pada kondisi
   bahaya, dan status tersebut harus hilang dengan sendirinya setelah pembacaan
   valid kembali. Ini mengunci keputusan yang sebelumnya masih ditunda.
3. **Konduktivitas bukan pilihan yang salah.** Vertiv menjual sensor konduktivitas
   komersial, jadi tidak perlu mengganti metode penginderaan praktikum demi
   meniru produk lain.
4. **Histeresis dan offset sudah ada di produk komersial.** Eaton mengekspos
   keduanya di antarmuka; FLOODALERT sudah menyimpan `sensor_on`/`sensor_off` di
   NVS. Tidak perlu menambah field baru — cukup pastikan `docs/calibration.md`
   menjelaskan arti keduanya.
5. **Isolasi penuh tetap di luar cakupan.** ATO dan Atlas Scientific membuktikan
   itu lazim di produk, tetapi mengubah BOM dan skema; cukup dicatat sebagai
   keterbatasan seperti di bagian "Yang sengaja tidak diadopsi".

## Peta produk dan sistem

| Produk / sistem | Sumber | Fakta yang relevan |
| --- | --- | --- |
| Solinst Levelogger 5 LTC | https://www.solinst.com/onthelevel-news/water-level-monitoring/water-level-datalogging/5-tips-to-ensure-accurate-ltc-levelogger-edge-calibration/ | Kalibrasi minimal dua kali setahun; larutan standar 1413, 5000, 12880, 80000 µS/cm; dua titik terdekat dengan nilai lapangan; kontak platinum dibersihkan tanpa logam; gelembung udara menggagalkan kalibrasi. |
| Fibaro Flood Sensor FGFS-101 | https://doc.eedomus.com/files/FGFS-101-EN-T-v2.0.pdf | Z-Wave Plus, AES-128; kontak `ALARM NC` dan `TAMP NC` potential-free; baterai atau 12/24 V DC dengan baterai sebagai cadangan; sensor miring untuk mendeteksi pencurian/pergerakan; alarm suara + penanda cahaya + radio; tahan tenggelam dan tetap mengirim; penanda hijau = tergabung jaringan, merah = belum. |
| HOBO U20L Water Level Logger | https://hobodataloggers.com/sites/default/files/2024-01/17153-H%20U20L%20Manual_0.pdf | Pencatat tekanan absolut dan suhu; sensor keramik tanpa tabung ventilasi; akurasi ketinggian air khas ±0,1% FS / 1,0 cm; resolusi <0,02 kPa / 0,21 cm; respons <1 s pada suhu stabil. Kalibrasi pabrik per sensor pada beberapa tekanan dan suhu (detail drif dari salinan lain belum diverifikasi penuh). |
| Atlas Scientific EZO EC + keluarga isolasi | https://atlas-scientific.com/datasheets-manuals/ | Menyediakan modul konduktivitas serta keluarga isolasi listrik (`i1`–`i4`, isolator, carrier board terisolasi) untuk memisahkan rangkaian ukur dari pengontrol. Dua angka dari potongan pencarian — kompensasi suhu baku 25 °C dan register `99,06 × 100 = 9906` — **belum terverifikasi** dari PDF-nya. |
| ThingSpeak REST API | https://in.mathworks.com/help/thingspeak/rest-api.html | GET/POST/PUT/DELETE; header host wajib `api.thingspeak.com`; tulis massal JSON/CSV; ada endpoint `Read Last Entry Age`. Batas free 15 s per pembaruan dan 3 juta pesan/tahun berasal dari sumber komunitas MathWorks, bukan halaman API utama. |
| Google — prakiraan banjir operasional | https://arxiv.org/abs/2111.02780 | Empat subsistem: validasi data, prakiraan tinggi muka air, pemodelan genangan, dan distribusi peringatan. Beroperasi sejak 2018; pada musim hujan 2021 di India/Bangladesh menjangkau 287.000 km², >350 juta orang, >100 juta peringatan. |
| Panduan vendor probe konduktivitas | https://industrialmonitordirect.com/blogs/knowledgebase/how-do-conductive-water-level-probes-avoid-false-trips | SUMBER SEKUNDER (blog vendor). Pull-up 40 MΩ pada 24 VAC hanya menghasilkan 0,6 µA; eksitasi AC mengurangi satu arah elektrolisis tetapi tidak menghilangkan korosi, polarisasi, endapan, efek galvanik, maupun kebocoran pada fitting basah; probe dari baut/busi memiliki geometri dan kerapatan yang tidak terkendali; pull-up pengontrol tidak bisa membedakan elektrode kering dari kabel putus tanpa pengawasan jalur; κ = K × G, G = κ/K, R = 1/G. |

## Mekanisme yang layak diadopsi

1. **Disiplin kalibrasi dari Solinst → `docs/calibration.md`.**
   Tambahkan daftar periksa: kalibrasi ulang sebelum tiap sesi praktikum dan
   setelah penyimpanan lama; pakai dua larutan terdekat dengan kisaran yang
   diharapkan; bilas dengan air deionisasi di antara larutan; singkirkan gelembung
   dengan mengetuk/mengaduk; tunggu 30 detik sampai beberapa menit sampai
   pembacaan stabil dan suhu seragam; kerjakan sekitar 25 °C dan tetap dalam
   10–30 °C; bersihkan kontak dengan sikat lembut atau kain, jangan logam.
   Ini memperbaiki kualitas angka ambang tanpa menambah komponen.

2. **Supervisi dan fail-loud dari Fibaro → logika + status.**
   Produk itu menambah kontak pengawasan terpisah (`TAMP NC`) dan penanda
   jaringan hijau/merah, serta mengirim alarm lebih dulu sebelum menunggu
   jadwal bangun. Terjemahan untuk kita: predikat validitas sebelum
   `faWetDecision`, tampilkan `SENSOR?` di layar bila pembacaan di luar rentang,
   dan bedakan status "terhubung" dari "AMAN". Status gagal ukur **bukan** level
   peringatan baru, jadi tidak melanggar aturan satu tingkat. Buzzer tetap hanya
   untuk bahaya sampai kelompok memutuskan lain.

3. **Validasi data sebelum keputusan dari makalah Google → `logic.h`.**
   Jelasnya ada tahap validasi data sebelum peringatan. Kita cukup memakai
   konsepnya: tolak sampel tak wajar lebih dulu, lalu baru ambil keputusan
   basah/kering. Model prakiraan dan pembelajaran mesin tidak dipakai.

4. **Batasan pengukuran dari panduan vendor → dokumentasi keterbatasan.**
   Rumus κ = K × G menjelaskan mengapa geometri probe dan keberadaan logam di
   dekatnya mengubah bacaan. Jangan mengklaim eksitasi AC menyembuhkan semua
   masalah, dan jangan menaruh probe di dekat logam. Kabel putus vs elektrode
   kering tidak bisa dibedakan oleh pembagi tegangan sederhana; ini menjadi
   alasan tertulis untuk poin fail-loud di atas, bukan alasan menambah tegangan.

5. **Disiplin antarmuka cloud dari ThingSpeak → bila ada integrasi masa depan.**
   Jika kelak ditambahkan unggah data, pakai laju maksimal satu pembaruan per
   15 detik untuk akun free, periksa umur entri terakhir, dan jangan mengarang
   nama host. Saat ini `/api/export` tetap lokal; tidak ada integrasi baru.

## Yang sengaja tidak diadopsi

- **Tegangan basah 12/24 V atau 24 VAC** dari produk komersial: melanggar batas
  GPIO ≈3,6 V dan aturan satu sumber 5 V.
- **Tiga tingkat peringatan** dan peringatan berbasis model: bertentangan dengan
  batasan satu tingkat dan terlalu besar untuk alat peraga satu perangkat.
- **Modul ukur berbayar dan pencatat tekanan** (Solinst, HOBO, Atlas Scientific):
  mengubah topik fisika dari konduktivitas ke tekanan serta menaikkan BOM.
- **Isolasi listrik penuh**: berguna untuk instalasi lapangan, bukan untuk
  demo singkat; cukup dicatat sebagai keterbatasan.
- **Kode firmware produk tertutup**: tidak tersedia dan tidak boleh disalin;
  yang diambil hanya pola perilakunya.

## Verifikasi

Tulisan ini tidak mengubah firmware, tes, atau konfigurasi. Jalankan
`node --test tests/repo/*.test.js` setelah penambahan dokumen ini; hasil yang
diharapkan tetap 24 tes lulus, 0 gagal. Bukti fisik tetap melalui hardware gate
di `docs/QUALITY-BAR.md`.

## Sumber

1. Solinst — https://www.solinst.com/onthelevel-news/water-level-monitoring/water-level-datalogging/5-tips-to-ensure-accurate-ltc-levelogger-edge-calibration/
2. Fibaro FGFS-101 manual v2.0 — https://doc.eedomus.com/files/FGFS-101-EN-T-v2.0.pdf
3. HOBO U20L manual 17153-H — https://hobodataloggers.com/sites/default/files/2024-01/17153-H%20U20L%20Manual_0.pdf
4. Atlas Scientific datasheets — https://atlas-scientific.com/datasheets-manuals/
5. ThingSpeak REST API — https://in.mathworks.com/help/thingspeak/rest-api.html
6. Google, *Flood forecasting with machine learning models in an operational framework* — https://arxiv.org/abs/2111.02780
7. Industrial Monitor Direct (sekunder) — https://industrialmonitordirect.com/blogs/knowledgebase/how-do-conductive-water-level-probes-avoid-false-trips
8. Solinst Levelogger 6 User Guide — https://www.solinst.com/products/dataloggers-and-telemetry/3001-levelogger-series/operating-instructions/user-guide/3001-user-guide.pdf
9. In-Situ Aqua TROLL 100/200 Operator's Manual — https://in-situ.com/pub/media/support/documents/AquaTROLL100-200-Manual.pdf
10. AquaAlert LW Series — https://ledinc.com/zone-water-leak-detection-lw-series/
11. FluidWatch — https://ram-tek.com/wp-content/uploads/2021/04/fwim.pdf
12. Eco-6+ six-zone panel — https://ftwatertreatment.co.uk/wp-content/uploads/eco6-manual-amended-may26.pdf
13. Vertiv Geist Flood Sensor — https://www.vertiv.com/en-us/products-catalog/monitoring-control-and-management/monitoring/vertiv-flood-sensor/
14. Eaton Powerware Water Leak Sensor Guide — https://files.server-rack-online.com/eaton/Eaton-Water-Sensor-Manual.pdf
15. ATO Water Leakage Sensor V1.00 — https://www.ato.com/Content/doc/water-leakage-sensor-user-manual.pdf
