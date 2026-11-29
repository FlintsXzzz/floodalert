**PROPOSAL UJIAN PRAKTIK FISIKA**

**RANCANG BANGUN FLOODALERT**

**Sistem Alarm Peringatan Ketinggian Air Berbasis Sensor Konduktivitas, ESP32, dan LCD untuk Pengamanan Miniatur Saluran Air**

_\[TEMPAT LOGO RESMI SEKOLAH\]_

**Disusun oleh: KELOMPOK 2**

| **No.** | **Nama Anggota**       | **NIS / Nomor Absen** |
| ------- | ---------------------- | --------------------- |
| 1       | Ara Miskya Tabita      | \[Isi\]               |
| 2       | Kayana Amira Kinanti   | \[Isi\]               |
| 3       | Arfi Dimas Wikrama     | \[Isi\]               |
| 4       | Ikhsan Dzaky Rakan     | \[Isi\]               |
| 5       | Faiz Satya Dhanurendra | \[Isi\]               |
| 6       | Ghazy Alkamil Ahmad    | \[Isi\]               |

**SMAN CAHAYA MADANI BANTEN BOARDING SCHOOL  
KELAS XII - TAHUN AJARAN 2026/2027  
PANDEGLANG, BANTEN  
**

**KATA PENGANTAR**

Puji syukur kami panjatkan ke hadirat Tuhan Yang Maha Esa karena atas rahmat-Nya proposal Ujian Praktik Fisika berjudul "Rancang Bangun FLOODALERT: Sistem Alarm Peringatan Ketinggian Air Berbasis Sensor Konduktivitas, ESP32, dan LCD untuk Pengamanan Miniatur Saluran Air" dapat disusun.

Proposal ini disusun sebagai pedoman perencanaan pembuatan alat sederhana berbasis kelistrikan sesuai Petunjuk Teknis Ujian Praktik Fisika Kelas XII SMAN Cahaya Madani Banten Boarding School Tahun Ajaran 2026/2027. Alat yang dirancang memanfaatkan perubahan konduktivitas listrik air ketika permukaan air menyentuh sensor, yang kemudian dibaca oleh ESP32 sebagai sinyal analog. Ketika nilai pembacaan melewati batas yang ditentukan, sistem mengaktifkan LED merah dan buzzer serta menampilkan pesan peringatan pada LCD; apabila air masih di bawah batas, LED hijau menyala dan LCD menampilkan status aman.

Melalui proyek ini, kami berupaya menerapkan konsep listrik arus searah, khususnya Hukum Ohm, pengukuran tegangan, arus, hambatan, dan daya listrik, serta pengolahan data pengujian secara sederhana. Pengujian direncanakan menggunakan sumber DC tegangan rendah dan multimeter. Seluruh nilai hasil pengukuran akan dicatat apa adanya setelah prototipe selesai dibuat.

Kami menyadari bahwa proposal ini masih dapat disempurnakan, terutama setelah ambang sensor ditentukan secara eksperimen dan skema rangkaian dikonsultasikan dengan guru Fisika. Oleh karena itu, kritik dan saran sangat kami harapkan. Kami mengucapkan terima kasih kepada Bapak Ajie selaku pemberi petunjuk teknis, guru Fisika, laboran, serta semua pihak yang membantu pelaksanaan proyek.

**Pandeglang, November 2026  
Kelompok 2**

**DAFTAR ISI**

KATA PENGANTAR 2

DAFTAR ISI 3

BAB I PENDAHULUAN 4

1.1 Latar Belakang 4

1.2 Identifikasi Masalah 4–5

1.3 Batasan Penelitian 5

1.4 Rumusan Masalah 5

1.5 Tujuan Penelitian 5–6

1.6 Manfaat Penelitian 6

1.7 Hipotesis 6

BAB II KAJIAN PUSTAKA DAN LANDASAN TEORI 7

2.1 Listrik Arus Searah dan Hukum Ohm 7

2.2 Sensor Ketinggian Air Berbasis Konduktivitas 7–8

2.3 Konversi Analog ke Digital pada ESP32 8

2.4 LED dan Resistor Pembatas Arus 8

2.5 Buzzer Aktif dan Rangkaian Penggeraknya 8–9

2.6 ESP32 DevKit dan Tata Letak Pin 9

2.7 Spesifikasi Komponen Utama 9–10

2.8 Prinsip Kerja dan Logika Kontrol FLOODALERT 10

BAB III METODE PERANCANGAN DAN PEMBUATAN 11

3.1 Jenis, Waktu, dan Tempat Penelitian 11

3.2 Alat dan Bahan 11–12

3.3 Rancangan Sistem dan Diagram Blok 12

3.4 Tabel Koneksi Pin dan Ketentuan Rangkaian 13

3.5 Variabel Penelitian 13–14

3.6 Langkah Perakitan 14

3.7 Prosedur Pengujian 14–15

3.8 Teknik Pengukuran dan Analisis Data 16

3.9 Rencana Pembagian Tugas Enam Anggota 16–17

3.10 Jadwal Pelaksanaan 17

3.11 Rencana Anggaran Biaya 17–18

3.12 Keselamatan dan Kesehatan Kerja (K3) 18

3.13 Kesesuaian dengan Juknis 19

BAB IV HASIL PENGUJIAN (TEMPLATE) 20

4.1 Hasil Pengujian Fungsional 20

4.2 Data Kuantitatif 20–21

BAB V KESIMPULAN SEMENTARA 21

RENCANA LUARAN 21

DAFTAR PUSTAKA 21–22

LAMPIRAN: FORMAT DATA PENGUJIAN 22

**BAB I  
PENDAHULUAN**

## **1.1 Latar Belakang**

Kenaikan permukaan air merupakan salah satu penyebab banjir yang sering kali terdeteksi terlambat, terutama ketika pengawasan hanya mengandalkan penglihatan manusia. Di lingkungan sekolah dan asrama, saluran air, talang, atau wadah penampung dapat meluap sebelum orang menyadarinya. Peringatan dini sederhana dapat memberikan waktu tambahan untuk mengambil tindakan, misalnya menutup pintu, memindahkan barang, atau membersihkan saluran.

Konsep peringatan dini dapat dipelajari melalui alat peraga yang memanfaatkan besaran listrik. Air memiliki daya hantar listrik yang berbeda dengan udara. Ketika dua titik elektrode tersentuh air, hambatan di antara keduanya turun dan sinyal listrik yang terbaca berubah. Perubahan inilah yang dapat digunakan sebagai pemicu alarm.

FLOODALERT dirancang sebagai miniatur sistem peringatan ketinggian air dengan satu titik sensor. Alat ini tidak dimaksudkan untuk menggantikan sistem peringatan banjir resmi, melainkan sebagai media praktikum untuk menerapkan Hukum Ohm, konsep konduktivitas, pembacaan sinyal analog oleh mikrokontroler, serta pengukuran tegangan, arus, dan daya pada rangkaian DC tegangan rendah.

## **1.2 Identifikasi Masalah**

Berdasarkan latar belakang tersebut, beberapa masalah yang dapat diidentifikasi adalah sebagai berikut.

1. Pengawasan ketinggian air di lingkungan sekitar masih dilakukan secara manual sehingga bergantung pada kehadiran dan perhatian orang.
2. Belum tersedia alat peraga sederhana di laboratorium fisika yang dapat menunjukkan hubungan langsung antara ketinggian air, perubahan sinyal listrik, dan aktifnya alarm.
3. Nilai ambang sensor tidak dapat diasumsikan tanpa pengukuran karena karakteristik tiap sensor dan kondisi air berbeda-beda.
4. Rangkaian praktikum harus menggunakan tegangan rendah dan terpisah dari air agar aman digunakan siswa.
5. Laporan praktikum memerlukan data terukur, bukan sekadar demo menyala atau matinya indikator.

## **1.3 Batasan Penelitian**

Agar proyek dapat diselesaikan dalam waktu yang tersedia, kami menetapkan batasan sebagai berikut.

1. Alat berupa miniatur wadah transparan dengan satu sensor ketinggian air, bukan instalasi lapangan.
2. Sistem hanya memiliki satu batas peringatan, yaitu kondisi normal dan kondisi bahaya; tidak menggunakan tiga tingkat peringatan.
3. Sumber daya menggunakan DC tegangan rendah maksimal 5 V dari USB/power bank atau baterai, tidak menggunakan listrik PLN 220 V.
4. Mikrokontroler yang digunakan adalah ESP32 DevKit dengan pembacaan ADC pada GPIO34.
5. Alat hanya mendeteksi air yang telah mencapai batas sensor; alat tidak memprediksi banjir sebelum air naik dan tidak merupakan alat ukur standar yang sudah terkalibrasi.
6. Pengujian dilakukan minimal lima kali pengulangan dengan air bersih pada rentang ketinggian yang ditentukan.
7. Fitur tambahan seperti pengiriman data ke Telegram, cloud dashboard, atau tiga level indikator tidak termasuk dalam lingkup proposal ini.

## **1.4 Rumusan Masalah**

Berdasarkan batasan tersebut, rumusan masalah dalam penelitian ini adalah:

1. Bagaimana merancang alat peraga peringatan ketinggian air sederhana berbasis sensor konduktivitas dan ESP32?
2. Bagaimana menentukan nilai ambang pembacaan sensor yang sesuai melalui pengukuran langsung?
3. Bagaimana hubungan antara ketinggian air terhadap tegangan, arus, dan daya pada rangkaian?
4. Bagaimana waktu respons sistem ketika air mencapai dan meninggalkan batas sensor?
5. Bagaimana konsistensi hasil pengujian pada lima kali percobaan naik-turun permukaan air?

## **1.5 Tujuan Penelitian**

Tujuan dari penelitian ini adalah:

1. Merancang dan merakit prototipe FLOODALERT sebagai alat peraga peringatan ketinggian air.
2. Menentukan nilai ambang sensor berdasarkan hasil kalibrasi, bukan nilai perkiraan.
3. Mengukur tegangan sumber, tegangan pada komponen, arus rangkaian, dan daya listrik pada setiap kondisi.
4. Mengukur waktu respons alarm ketika air mencapai batas sensor dan ketika air turun kembali.
5. Menganalisis konsistensi pembacaan menggunakan nilai rata-rata dan simpangan baku.
6. Menampilkan status ketinggian air pada LCD sebagai pelengkap indikator LED dan buzzer.

## **1.6 Manfaat Penelitian**

Manfaat yang diharapkan dari proyek ini adalah:

1. Bagi siswa, membantu memahami penerapan Hukum Ohm, konduktivitas listrik, dan konversi sinyal analog dalam kasus nyata.
2. Bagi sekolah, menambah koleksi alat peraga fisika yang aman digunakan pada praktikum kelistrikan.
3. Bagi kelompok, melatih penyusunan proposal, perakitan rangkaian, pengambilan data, dan penulisan laporan ilmiah sederhana.
4. Bagi pembaca laporan, memberikan contoh prosedur penentuan ambang sensor dan analisis data pengujian yang dapat dikembangkan lebih lanjut.

## **1.7 Hipotesis**

Hipotesis yang diajukan adalah sebagai berikut.

1. Apabila permukaan air belum mencapai sensor, nilai pembacaan ADC berada di bawah ambang sehingga LED hijau menyala, buzzer mati, dan LCD menampilkan `STATUS: AMAN`.
2. Apabila air menyentuh sensor, hambatan antara elektrode turun sehingga nilai ADC melewati ambang, LED merah menyala, buzzer berbunyi, dan LCD menampilkan `AIR TINGGI!`.
3. Apabila air turun kembali di bawah batas dengan selisih tertentu (histeresis), sistem kembali ke kondisi normal tanpa berkedip atau berbunyi terus-menerus.
4. Waktu respons sistem dari perubahan kondisi air hingga berubahnya indikator dapat diukur dan diharapkan kurang dari satu detik pada rentang pengujian yang digunakan.

**BAB II  
KAJIAN PUSTAKA DAN LANDASAN TEORI**

## **2.1 Listrik Arus Searah dan Hukum Ohm**

Rangkaian FLOODALERT menggunakan arus searah (DC), yaitu arus listrik yang mengalir satu arah dengan tegangan sumber yang relatif tetap. Hukum Ohm menyatakan bahwa arus yang mengalir melalui penghantar sebanding dengan tegangan di ujungnya dan berbanding terbalik dengan hambatannya:

\[
V = I \times R
\]

dengan \(V\) adalah tegangan (volt), \(I\) adalah arus (ampere), dan \(R\) adalah hambatan (ohm). Hukum ini digunakan untuk menghitung besar arus yang melewati LED melalui resistor pembatas. Misalnya, dengan sumber 3,3 V, tegangan maju LED merah sekitar 2 V, dan resistor 220 Ω, arus LED sekitar (3,3 − 2) / 220 ≈ 5,9 mA, masih dalam batas aman untuk LED 5 mm.

## **2.2 Sensor Ketinggian Air Berbasis Konduktivitas**

Sensor ketinggian air yang digunakan berupa modul dengan dua jalur konduktif (probe). Ketika probe tidak bersentuhan air, hambatan antara kedua jalur sangat besar sehingga tegangan keluaran berada pada kondisi awal. Ketika air menyentuh probe, air menjadi penghubung antarjalur dan hambatan turun. Perubahan ini dikeluarkan modul sebagai sinyal analog maupun digital.

Konduktivitas air dipengaruhi oleh kandungan ion terlarut. Air bersih memiliki konduktivitas lebih rendah daripada air yang mengandung garam atau kotoran. Oleh karena itu, nilai ambang harus ditentukan pada kondisi air yang benar-benar digunakan saat pengujian. Probe juga dapat mengalami korosi atau kerak apabila dibiarkan terus bersentuhan air, sehingga perlu dibersihkan dan dikeringkan setelah percobaan.

## **2.3 Konversi Analog ke Digital pada ESP32**

ESP32 DevKit memiliki ADC 12 bit yang mengubah tegangan analog menjadi nilai digital 0–4095. Pembacaan GPIO34 termasuk dalam ADC1, sehingga dapat digunakan bersama Wi-Fi tanpa konflik dengan ADC2. Tegangan maksimum pada pin ADC adalah 3,3 V; tegangan di atasnya dapat merusak pin. Nilai yang terbaca ditulis sebagai:

\[
\text{nilai ADC} = \frac{V_{in}}{3{,}3\ \text{V}} \times 4095
\]

Karena karakteristik tiap modul berbeda, hubungan antara nilai ADC dan ketinggian air ditentukan secara eksperimen dan disajikan dalam Lampiran 1.

## **2.4 LED dan Resistor Pembatas Arus**

LED (light emitting diode) berfungsi sebagai indikator visual. LED hijau menandakan kondisi normal, sedangkan LED merah menandakan kondisi bahaya. Kaki panjang LED adalah anoda dan kaki pendek adalah katoda. LED harus diberi resistor pembatas agar arus tidak melebihi batas. Dengan Hukum Ohm, besar resistor dihitung dari selisih tegangan sumber dan tegangan maju LED dibagi arus yang diinginkan.

## **2.5 Buzzer Aktif dan Rangkaian Penggeraknya**

Buzzer aktif menghasilkan bunyi ketika diberi tegangan DC sesuai spesifikasinya. Modul buzzer 3,3 V dengan tiga kaki dapat dikendalikan langsung dari GPIO. Apabila buzzer yang digunakan memerlukan arus lebih besar daripada kemampuan keluaran pin ESP32, maka perlu ditambahkan transistor NPN sebagai penggerak (low-side switch): emitter ke GND, kolektor ke kaki negatif buzzer, dan basis dihubungkan ke GPIO melalui resistor. Arus basis dibatasi dengan resistor sekitar 1 kΩ hingga 2,2 kΩ, serta resistor pull-down antara basis dan GND agar transistor tidak aktif sendiri. Arus yang diambil langsung dari pin GPIO sebaiknya tidak lebih dari sekitar 12 mA. Jika transistor penggerak dipakai untuk buzzer berkumparan, dioda flyback dipasang melintang kumparan dengan katoda pada sisi positif untuk melindungi transistor dari lonjakan tegangan saat arus diputus. Polaritas buzzer aktif-HIGH atau aktif-LOW harus dicek dari modul yang benar-benar digunakan sebelum program diunggah.

## **2.6 ESP32 DevKit dan Tata Letak Pin**

ESP32 DevKit dipilih karena memiliki ADC, beberapa pin digital, dan sudah banyak digunakan pada proyek praktikum. Pin yang dipakai dalam proyek ini adalah GPIO34 untuk pembacaan sensor, GPIO26 untuk LED merah, GPIO27 untuk LED hijau, GPIO25 untuk kendali buzzer, serta GPIO21 (SDA) dan GPIO22 (SCL) untuk LCD I²C. Seluruh komponen harus memiliki GND yang sama. Pin GPIO34 hanya menerima tegangan maksimal 3,3 V dan tidak dapat digunakan sebagai keluaran digital. Apakah LCD memakai adapter I²C atau jalur paralel 16 pin harus diperiksa dari foto bagian belakang LCD sebelum merangkai; pemetaan GPIO21/22 di atas berlaku untuk LCD I²C.

## **2.7 Spesifikasi Komponen Utama**

| Komponen | Spesifikasi singkat | Peran dalam sistem |
| -------- | ------------------- | ------------------ |
| ESP32 DevKit V1 | 30 pin, ADC 12 bit, 3,3 V logika | Memproses sinyal dan mengendalikan indikator |
| Sensor ketinggian air | Modul konduktivitas, keluaran analog/digital | Mendeteksi air yang menyentuh batas |
| LED merah dan hijau | 5 mm, arus kerja sekitar 5–10 mA | Indikator kondisi bahaya dan normal |
| Resistor 220 Ω | 1/4 W | Membatasi arus LED |
| Buzzer aktif | 3,3 V (modul 3 kaki) atau 5 V dengan driver | Alarm berbunyi saat kondisi bahaya |
| LCD karakter | 2004 (20×4) dengan adapter I²C (alamat umum 0x27 atau 0x3F) | Menampilkan identitas sistem, `STATUS: AMAN` / `AIR TINGGI!` / `SENSOR?`, nilai ADC dan tegangan, serta status INA219 pada empat baris |
| Breadboard dan kabel jumper | Standar | Menyusun rangkaian sementara |
| Sumber daya | USB 5 V atau baterai, regulator 3,3 V on-board | Menyalakan ESP32 dan sensor |
| Multimeter digital | Mode V, Ω, dan A | Mengukur besaran listrik dan memeriksa hasil INA219 |
| INA219 CJMCU-219 | Shunt 0,1 Ω, rentang 32 V/2 A, alamat I²C 0x40 | Mengukur tegangan dan arus pada jalur 5 V secara terus-menerus |

## **2.8 Prinsip Kerja dan Logika Kontrol FLOODALERT**

Secara umum, sistem bekerja sebagai berikut.

```
[ Air naik ] → [ Sensor konduktivitas ] → [ GPIO34 / ADC ESP32 ]
                                              │
                              bandingkan dengan ambang + histeresis
                                              │
                    ┌─────────────────────────┴──────────────────────┐
                    │                                                │
             di bawah ambang                                  di atas ambang
             LED hijau ON, merah OFF                  LED merah ON, hijau OFF
                    buzzer OFF                               buzzer ON
             LCD: STATUS: AMAN                        LCD: AIR TINGGI!
```

Agar indikator tidak berkedip ketika nilai sensor berada tepat di sekitar batas, digunakan dua nilai ambang: ambang naik (`SENSOR_ON`) dan ambang turun (`SENSOR_OFF`) dengan selisih sekitar 10–20% dari rentang pembacaan. Status alarm hanya berubah ketika pembacaan melewati ambang naik, dan kembali normal ketika pembacaan turun di bawah ambang turun. Kedua nilai ditentukan dari data kalibrasi, bukan dari perkiraan.

**BAB III  
METODE PERANCANGAN DAN PEMBUATAN**

## **3.1 Jenis, Waktu, dan Tempat Penelitian**

Penelitian ini termasuk jenis penelitian rancang bangun (research and development) dengan pendekatan eksperimen laboratorium. Pengumpulan referensi dan penyiapan komponen telah dimulai sejak 19 November 2026; jadwal finalisasi proposal, perakitan, dan pengujian direncanakan dari 27 November hingga 7 Desember 2026. Tempat pelaksanaan adalah Laboratorium Fisika SMAN Cahaya Madani Banten Boarding School, Pandeglang, Banten.

## **3.2 Alat dan Bahan**

Berikut adalah daftar alat dan bahan yang digunakan beserta estimasi harga. Harga dapat berubah sesuai toko dan ongkos kirim.

| No. | Alat dan bahan | Jumlah | Estimasi harga |
| --- | -------------- | ------ | -------------- |
| 1 | ESP32 DevKit V1 30 pin | 1 | Rp75.000 |
| 2 | Sensor ketinggian air (water level) | 1 | Rp15.000 |
| 3 | LED merah 5 mm | 1 | Rp1.000 |
| 4 | LED hijau 5 mm | 1 | Rp1.000 |
| 5 | Resistor 220 Ω | 2 | Rp1.000 |
| 6 | Buzzer aktif 3,3 V | 1 | Rp5.000 |
| 7 | Breadboard | 1 | Rp10.000 |
| 8 | Kabel jumper | 1 set | Rp10.000 |
| 9 | Kabel USB dan sumber daya 5 V | 1 | Rp15.000 |
| 10 | LCD karakter 2004 (20×4) dengan adapter I²C | 1 | Rp35.000 |
| 11 | INA219 CJMCU-219 | 1 | Rp25.000 |
| | **Subtotal komponen elektronik** | | **Rp193.000** |
| 12 | Wadah plastik transparan | 1 | Rp15.000 |
| 13 | Kotak pelindung rangkaian | 1 | Rp10.000 |
| 14 | Papan dasar dan perekat | 1 set | Rp10.000 |
| | **Subtotal bahan pendukung** | | **Rp35.000** |
| | **Total estimasi** | | **Rp228.000** |

Catatan: dana awal kelompok sebesar Rp90.000 (Rp15.000 × 6 anggota) digunakan untuk pembelian komponen elektronik yang menjadi prioritas. Estimasi tanpa LCD berkisar Rp88.000–149.000 tergantung toko dan ketersediaan barang; setelah LCD ditambahkan, subtotal komponen elektronik menjadi Rp193.000. Modul pendukung seperti konverter step-up HW-106, modul baterai 18650, dan sakelar tambahan tidak termasuk dalam anggaran ini karena belum dipastikan penggunaannya dan akan diputuskan setelah inspeksi komponen. Kekurangan ditanggung bersama setelah harga akhir dan ongkos kirim diketahui. Multimeter, tang, obeng, dan alat kerja lainnya diasumsikan tersedia di laboratorium sekolah. Beberapa komponen elektronik telah dipesan bersama sebelum proposal ini disusun.

## **3.3 Rancangan Sistem dan Diagram Blok**

Rancangan sistem terdiri atas tiga bagian utama: bagian masukan (sensor dan air), bagian pemroses (ESP32), dan bagian keluaran (LED, buzzer, dan LCD). Seluruh rangkaian menggunakan satu sumber DC tegangan rendah.

```
                ┌───────────────────────┐
                │  Wadah transparan     │
                │  + air + sensor       │
                └───────────┬───────────┘
                            │ sinyal analog
                    GPIO34 (ADC1)
                ┌───────────▼───────────┐
                │        ESP32          │
                │ ambang + histeresis   │
                └──┬────────┬────────┬──────┬──┘
          GPIO26   │ GPIO27 │ GPIO25 │ GPIO21/22
             │     │        │        │      │
         LED merah │  LED hijau   buzzer   LCD 2004 (20×4) I²C + INA219 0x40
             └─────┴────────┴────────┴──────┘
                    status ditampilkan juga di LCD
```

Indikator bersifat eksklusif: hanya satu warna LED yang menyala pada satu waktu. Buzzer hanya aktif bersama LED merah. LCD menampilkan `STATUS: AMAN` pada kondisi normal dan `AIR TINGGI!` pada kondisi bahaya. Posisi sensor ditandai pada dinding wadah menggunakan penggaris dan spidol sesuai tinggi batas yang dipilih.

INA219 dipasang secara high-side pada jalur 5 V sebelum cabang ke ESP32, sensor, LED, dan buzzer. Modul ini berbagi bus I²C dengan LCD (GPIO21/22) sehingga alamatnya tidak boleh bentrok dengan alamat LCD. INA219 mencatat tegangan, arus, daya, dan energi; bila modul tidak terdeteksi, sistem tetap berjalan dengan daya terbaca nol dan pesan di Serial, sedangkan pembacaan multimeter dicatat manual di Lampiran 3 seperti prosedur Subbab 3.7-F.

## **3.4 Tabel Koneksi Pin dan Ketentuan Rangkaian**

| Komponen | Kaki komponen | Tujuan sambungan |
| -------- | ------------- | ---------------- |
| Sensor air | VCC | 3V3 ESP32 |
| Sensor air | GND | GND ESP32 |
| Sensor air | S (analog) | GPIO34 ESP32 |
| LED merah | Anoda via resistor 220 Ω | GPIO26 ESP32 |
| LED merah | Katoda | GND |
| LED hijau | Anoda via resistor 220 Ω | GPIO27 ESP32 |
| LED hijau | Katoda | GND |
| Buzzer modul | VCC | 3V3 ESP32 |
| Buzzer modul | GND | GND ESP32 |
| Buzzer modul | IN | GPIO25 ESP32 |
| Buzzer 5 V (opsional) | Basis transistor via 1 kΩ | GPIO25 ESP32 |
| LCD I²C | VCC | 5 V atau 3,3 V sesuai modul (lihat ketentuan 6) |
| LCD I²C | GND | GND ESP32 |
| LCD I²C | SDA | GPIO21 ESP32 |
| LCD I²C | SCL | GPIO22 ESP32 |
| INA219 | VIN+ | Jalur 5 V sisi sumber (sebelum shunt) |
| INA219 | VIN− | Jalur 5 V menuju ESP32, sensor, LED, dan buzzer |
| INA219 | GND | GND ESP32 (satu titik bersama) |
| INA219 | SDA | GPIO21 ESP32 (berbagi dengan LCD) |
| INA219 | SCL | GPIO22 ESP32 (berbagi dengan LCD) |

Ketentuan penting:

1. Seluruh GND harus disatukan.
2. Tegangan yang masuk ke GPIO34 tidak boleh melebihi 3,3 V.
3. LED tidak boleh disambungkan langsung ke GPIO tanpa resistor pembatas.
4. Sebelum memberi daya, semua sambungan diperiksa dengan multimeter pada mode kontinuitas.
5. Rangkaian elektronik diletakkan di kotak terpisah dari wadah air.
6. Jenis LCD harus diperiksa lebih dulu dari foto bagian belakang: adapter I²C memakai SDA/SCL seperti pada tabel, sedangkan LCD paralel 16 pin memakai tujuh pin data/control dan tidak dapat langsung disamakan. Jika adapter I²C memiliki resistor pull-up ke 5 V, tegangan pada SDA/SCL dapat melebihi batas aman GPIO ESP32 (sekitar 3,6 V); gunakan adapter 3,3 V, lepas pull-up 5 V, atau tambahkan penggeser level sebelum menyambung.
7. Gunakan hanya satu sumber 5 V yang teregulasi. Keluaran dua modul konverter tidak boleh disambung paralel, tegangan 5 V tidak boleh masuk ke pin 3V3, dan sumber USB, 5 V, serta 3V3 merupakan pilihan yang saling eksklusif.
8. INA219 dipasang high-side dengan shunt 0,1 Ω dan kalibrasi 32 V/2 A. Kabel USB pemrograman diputus saat pengukuran daya agar hanya satu jalur 5 V yang aktif. Alamat I²C 0x40 tidak boleh bentrok dengan LCD; bila modul absen, daya terbaca nol dan pembacaan multimeter dicatat manual.

## **3.5 Variabel Penelitian**

| Jenis variabel | Variabel | Indikator |
| -------------- | -------- | --------- |
| Variabel independen | Ketinggian air / kondisi sensor | Di bawah batas, tepat di batas, di atas batas |
| Variabel dependen | Nilai pembacaan ADC | Angka 0–4095 dari `analogRead()` |
| Variabel dependen | Tegangan | V sumber, V sensor, V LED (V) |
| Variabel dependen | Arus | Arus rangkaian pada tiap kondisi (mA) |
| Variabel dependen | Daya | \(P = V \times I\) (mW) |
| Variabel dependen | Waktu respons | Selisih waktu antara perubahan air dan perubahan indikator (s) |
| Variabel kontrol | Sumber daya, posisi sensor, jenis air | Dijaga tetap selama pengujian |

## **3.6 Langkah Perakitan**

1. Menandai wadah transparan pada ketinggian batas sensor menggunakan penggaris dan spidol.
2. Memasang sensor pada dinding wadah pada posisi yang telah ditandai, dengan bagian probe menghadap ke dalam wadah.
3. Meletakkan ESP32 dan komponen elektronik pada breadboard di dalam kotak terpisah.
4. Menghubungkan VCC, GND, dan sinyal sensor ke 3V3, GND, dan GPIO34 sesuai Tabel 3.4.
5. Memasang LED merah dan hijau dengan resistor 220 Ω masing-masing ke GPIO26 dan GPIO27.
6. Memasang buzzer ke GPIO25; apabila arus buzzer melebihi batas pin, menggunakan transistor penggerak seperti dijelaskan pada Subbab 2.5.
7. Memastikan jenis LCD dari foto bagian belakang, lalu menghubungkan LCD ke GPIO21 (SDA) dan GPIO22 (SCL) apabila memakai adapter I²C; memeriksa tegangan pull-up agar tidak melebihi 3,6 V.
8. Memasang INA219 high-side pada jalur 5 V (VIN+ ke sisi sumber, VIN− ke sisi beban) dan menyambungkan SDA/SCL-nya ke GPIO21/GPIO22 yang sudah dipakai LCD, dengan GND disatukan.
9. Memeriksa seluruh sambungan dengan multimeter mode kontinuitas sebelum menyambungkan sumber daya.
10. Memindai alamat I²C dari Serial Monitor untuk mencatat alamat LCD (umumnya 0x27 atau 0x3F) dan alamat INA219 (0x40), lalu mengunggah program ke ESP32 dan mencatat pembacaan sensor dalam kondisi kering.
11. Mengisi wadah dengan air secara perlahan hingga menyentuh sensor dan mencatat perubahan pembacaan beserta tampilan LCD.

## **3.7 Prosedur Pengujian**

### **A. Kalibrasi sensor**

Mencatat pembacaan ADC dalam lima keadaan: kering, air di bawah sensor, air menyentuh bagian bawah sensor, air setinggi sensor, dan air di atas sensor. Setiap keadaan dibaca lima kali dengan jeda 500 ms. Hasil dicatat pada Lampiran 1.

### **B. Penentuan ambang dan histeresis**

Dari data kalibrasi, ditentukan nilai ambang naik (`SENSOR_ON`) di antara pembacaan kering dan pembacaan tersentuh air, serta ambang turun (`SENSOR_OFF`) lebih rendah sekitar 10–20% dari ambang naik. Kedua nilai dimasukkan ke dalam program. Pengujian ulang dilakukan untuk memastikan tidak terjadi kedipan pada batas.

### **C. Uji fungsi indikator dan buzzer**

Mengamati LED hijau menyala dan LCD menampilkan `STATUS: AMAN` saat air di bawah sensor, LED merah menyala, buzzer berbunyi, dan LCD menampilkan `AIR TINGGI!` saat air mencapai sensor, serta kembali ke kondisi normal saat air diturunkan di bawah ambang turun.

### **D. Uji waktu respons**

Lima kali percobaan menaikkan air dari bawah batas hingga menyentuh sensor dan lima kali menurunkannya kembali. Waktu diukur dari saat air menyentuh sensor hingga indikator berubah menggunakan stopwatch atau catatan waktu pada Serial Monitor.

### **E. Uji konsistensi**

Mengulang percobaan naik-turun minimal lima kali dan mencatat apakah sistem kembali ke kondisi yang sama setiap kali. Data dianalisis menggunakan rata-rata dan simpangan baku.

### **F. Uji besaran listrik**

Mengukur tegangan sumber, tegangan pada LED, dan arus rangkaian pada kondisi normal dan bahaya. INA219 mencatat tegangan dan arus pada jalur 5 V setiap detik serta menghitung \(P = V \times I\) dengan \(V\) dalam volt dan \(I\) dalam ampere, serta energi \(E = \sum P\,\Delta t / 3600\) dalam Wh dengan \(\Delta t\) dalam detik; multimeter dipakai sebagai pembanding dan dibaca manual bila modul tidak terdeteksi. Kabel USB pemrograman diputus selama pengukuran supaya hanya satu sumber 5 V yang aktif. Energi sistem dibandingkan dengan kondisi alarm yang dinyalakan terus untuk memperkirakan penghematan relatif; hasil dicatat pada Lampiran 3 beserta rata-rata dan simpangan baku.

### **G. Uji fisik dan kerapian**

Memeriksa bahwa wadah tidak bocor, kabel tidak terjumbai, kotak elektronik terpisah dari air, dan label indikator terbaca jelas.

## **3.8 Teknik Pengukuran dan Analisis Data**

Data pembacaan sensor dan waktu respons dianalisis secara deskriptif. Nilai rata-rata (\(\bar{x}\)) dan simpangan baku (s) dihitung dengan:

\[
\bar{x} = \frac{\sum_{i=1}^{n} x_i}{n}, \qquad
s = \sqrt{\frac{\sum_{i=1}^{n}(x_i-\bar{x})^2}{n-1}}
\]

Untuk jumlah pengulangan \(n = 5\), selang kepercayaan 95% dari rata-rata dituliskan sebagai \(\bar{x} \pm 2{,}776\,s/\sqrt{5}\). Nilai 2,776 merupakan nilai t Student untuk derajat kebebasan 4. Selisih antara pembacaan kering dan pembacaan basah disajikan sebagai bukti bahwa sensor merespons keberadaan air. Hubungan antara ketinggian air, nilai ADC, arus, dan daya disajikan dalam bentuk tabel dan dibahas secara naratif. Seluruh hasil pengukuran dicatat apa adanya; apabila terdapat data yang menyimpang, penyimpangan tersebut tetap dilaporkan dan dijelaskan.

## **3.9 Rencana Pembagian Tugas Enam Anggota**

| No. | Nama | Tugas utama |
| --- | ---- | ----------- |
| 1 | Ara Miskya Tabita | Koordinator proyek, jadwal, dan konsultasi guru |
| 2 | Kayana Amira Kinanti | Perancangan skema dan penentuan nilai resistor |
| 3 | Arfi Dimas Wikrama | Perakitan rangkaian, pemrograman ESP32, dan penampilan teks LCD |
| 4 | Ikhsan Dzaky Rakan | Pembuatan miniatur wadah, panel indikator, dan kotak |
| 5 | Faiz Satya Dhanurendra | Kalibrasi sensor, pengambilan data, dan pengukuran listrik |
| 6 | Ghazy Alkamil Ahmad | Pengolahan data, penyusunan laporan, dan dokumentasi |

## **3.10 Jadwal Pelaksanaan**

| Tanggal | Pekerjaan |
| ------- | --------- |
| 27 November 2026 | Finalisasi desain dan konsultasi skema dengan guru |
| 28 November 2026 | Pengecekan komponen yang sudah dipesan, identifikasi jenis LCD, dan melengkapi kekurangan |
| 29 November 2026 | Perakitan rangkaian elektronik termasuk LCD dan uji alamat I²C |
| 30 November 2026 | Pembuatan miniatur wadah dan panel indikator |
| 1–2 Desember 2026 | Kalibrasi sensor, penentuan ambang, dan pengujian fungsi |
| 3 Desember 2026 | Pengujian waktu respons dan pengambilan data listrik |
| 4 Desember 2026 | Perbaikan alat dan pengulangan pengujian |
| 5–6 Desember 2026 | Penyusunan laporan dan pengolahan data |
| 7 Desember 2026 | Finalisasi, latihan presentasi, dan pengumpulan |

## **3.11 Rencana Anggaran Biaya**

| No. | Kebutuhan | Jumlah |
| --- | --------- | ------ |
| 1 | Komponen elektronik termasuk LCD | Rp193.000 |
| 2 | Bahan pendukung miniatur | Rp35.000 |
| | **Total estimasi (harga terkini)** | **Rp228.000** |
| | Kisaran total tanpa LCD (estimasi sebelumnya) | Rp123.000–184.000 |
| | **Dana awal kelompok (6 × Rp15.000)** | **Rp90.000** |
| | **Estimasi kekurangan pada harga terkini** | **Rp138.000** |

Anggaran di atas belum termasuk ongkos kirim dan kemungkinan perubahan harga. Kami menyiapkan dana cadangan sekitar Rp30.000 untuk mengantisipasi kebutuhan tambahan seperti kabel tambahan atau penggantian komponen yang rusak.

## **3.12 Keselamatan dan Kesehatan Kerja (K3)**

1. Seluruh rangkaian menggunakan DC tegangan rendah; alat tidak boleh disambungkan ke listrik PLN 220 V atau sumber di atas 12 V.
2. Bagian elektronik ditempatkan di kotak terpisah dan tidak boleh terkena air secara langsung.
3. Tangan harus kering ketika mengoperasikan rangkaian atau mengukur dengan multimeter.
4. Sambungan diperiksa dahulu sebelum sumber daya dipasang untuk menghindari hubung singkat.
5. Penyolderan, jika diperlukan, dilakukan di bawah pengawasan guru dengan ventilasi yang baik.
6. Multimeter digunakan pada rentang pengukuran yang sesuai;terminal ampermeter tidak boleh dipasang paralel dengan sumber tegangan.
7. Setelah percobaan, sensor dibilas dan dikeringkan untuk mengurangi kerak dan korosi.
8. Baterai atau power bank dilepas setelah penggunaan dan disimpan pada tempat kering.
9. Gunakan hanya satu sumber 5 V yang teregulasi. Keluaran dua modul konverter tidak boleh disambung paralel, dan tegangan 5 V tidak boleh masuk ke pin 3V3 ESP32.
10. Sumber USB, jalur 5 V, dan pin 3V3 merupakan pilihan yang saling eksklusif; hanya satu yang aktif pada satu waktu.
11. Jika modul baterai Li-ion 18650 dipakai, pastikan baterai memiliki rangkaian proteksi dan tidak digunakan bersamaan dengan sumber USB. Modul tambahan ini bersifat opsional dan di luar lingkup anggaran proposal.
12. Sebelum menyambungkan LCD, pastikan tegangan sinyal SDA/SCL tidak melebihi 3,6 V agar pin ESP32 tidak rusak.
13. Saat mengukur, voltmeter dipasang paralel, amperemeter seri, dan ohmmeter hanya dipakai setelah sumber daya dilepas.
14. Saat mengukur memakai INA219, kabel USB pemrograman diputus dan hanya satu sumber 5 V yang aktif; jangan menyentuh shunt atau kabel sensor ketika sistem berada di bawah tegangan.

## **3.13 Kesesuaian dengan Juknis**

| Ketentuan Juknis | Penerapan pada FLOODALERT |
| ---------------- | ------------------------- |
| Produk alat sederhana | Alarm pendeteksi ketinggian air berbasis ESP32 |
| Konsep Fisika kelas XII | Listrik arus searah, Hukum Ohm, dan sensor konduktivitas |
| Sumber tegangan maksimal 12 V | USB 5 V atau baterai; tidak menggunakan listrik PLN |
| Produk berfungsi | Sensor, LED, buzzer, dan LCD bekerja otomatis saat air mencapai batas |
| Pengujian kuantitatif | Pengukuran tegangan, arus, hambatan, daya, dan waktu respons |
| Laporan ilmiah | Memuat teori, rancangan, biaya, pengujian, dan kesimpulan |

Alat yang dibuat adalah pendeteksi satu batas ketinggian air, bukan alat ukur ketinggian air secara kontinu dan bukan sistem peringatan banjir bertingkat. Fokus utama adalah satu prototipe yang benar-benar berfungsi dan dapat diuji.

**BAB IV  
HASIL PENGUJIAN (TEMPLATE KOSONG)**

Tabel pada bab ini sengaja disiapkan kosong. Pengisian dilakukan setelah prototipe dirakit dan data diambil langsung dari multimeter serta Serial Monitor. Hasil yang tidak sesuai dengan perkiraan tetap dicatat dan dijelaskan, tidak dihapus.

## **4.1 Hasil Pengujian Fungsional**

| No. | Kondisi pengujian | LED hijau | LED merah | Buzzer | Tampilan LCD | Sesuai / tidak |
| --- | ----------------- | --------- | --------- | ------ | ------------ | -------------- |
| 1 | Air belum menyentuh sensor | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 2 | Air menyentuh sensor | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 3 | Air surut kembali di bawah ambang | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |

Keadaan yang diharapkan: pada kondisi 1 dan 3 LED hijau menyala, LED merah mati, buzzer mati, LCD menampilkan `STATUS: AMAN`; pada kondisi 2 LED hijau mati, LED merah menyala, buzzer berbunyi, LCD menampilkan `AIR TINGGI!`.

## **4.2 Data Kuantitatif (Tegangan, Arus, Hambatan, Daya)**

| No. | Kondisi | Tegangan sensor S–GND (V) | Tegangan LED (V) | Arus LED (mA) | Hambatan resistor 220 Ω (Ω) | Arus rangkaian (mA) | Daya (mW) |
| --- | ------- | ------------------------- | ---------------- | ------------- | --------------------------- | ------------------- | --------- |
| 1 | Normal (LED hijau) | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 2 | Bahaya (LED merah + buzzer) | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 3 | Buzzer aktif saja | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |

Teknik pengukuran: voltmeter dipasang paralel pada titik ukur, amperemeter dipasang seri, dan ohmmeter hanya digunakan ketika sumber daya dilepas. Daya dihitung dengan \(P = V \times I\). Data mentah pengulangan kalibrasi dan waktu respons terdapat pada Lampiran 1 dan Lampiran 2.

**BAB V  
KESIMPULAN SEMENTARA**

Berdasarkan rancangan dan kajian pustaka, FLOODALERT mengadopsi konsep fisika yang sesuai dengan materi kelas XII. Sensor konduktivitas mengubah konduktivitas air menjadi sinyal listrik yang dibaca ESP32 melalui ADC. Hukum Ohm digunakan untuk menentukan resistor pembatas arus LED, dan transistor penggerak bila diperlukan menjaga arus buzzer tetap berada di luar pin GPIO ESP32.

Secara konseptual, LED hijau dan teks `STATUS: AMAN` aktif saat air di bawah batas; LED merah, buzzer, dan teks `AIR TINGGI!` aktif saat air mencapai batas; sistem kembali ke kondisi awal setelah air surut di bawah ambang turun. Rancangan ini memenuhi ketentuan Juknis dari segi jumlah anggota, konsep kelistrikan dan sensor, sumber DC tegangan rendah, serta rencana pengujian kuantitatif.

Kesimpulan akhir masih menunggu data eksperimen. Nilai ambang naik dan ambang turun harus ditentukan dari hasil kalibrasi, bukan dari nilai contoh; tambahan fungsi seperti pencatatan data atau lebih dari satu tingkat peringatan tidak menjadi bagian dari prototipe ini.

**RENCANA LUARAN**

Luaran yang diharapkan dari kegiatan ini adalah:

1. Prototipe FLOODALERT lengkap dengan wadah miniatur, panel indikator LED, buzzer, dan LCD yang berfungsi.
2. Laporan praktikum berisi proposal, data kalibrasi, data pengujian, analisis, dan kesimpulan.
3. Dokumentasi berupa foto rangkaian, foto pengujian, dan catatan pembacaan Serial Monitor.
4. Program ESP32 yang dapat dikembangkan lebih lanjut untuk penambahan tingkat peringatan atau pencatatan data.

**CATATAN PEMBARUAN PERANGKAT KERAS (2026-11-29)**

Perbaikan berikut disinkronkan dengan firmware dan dokumentasi tanpa mengubah Bab I–V yang diuji: modul LCD yang dipakai adalah 2004 (20 kolom × 4 baris) dengan adapter I²C (alamat umum 0x27 atau 0x3F, ditentukan oleh pemindaian nyata). Tampilan memakai empat baris: judul sistem, status (`STATUS: AMAN` / `AIR TINGGI!` / `SENSOR?`), nilai ADC beserta tegangannya, serta pembacaan INA219 atau keterangan tidak tersedia. Harga LCD pada RAB tetap merupakan estimasi historis; harga aktual modul 2004 belum diverifikasi dan tidak ditambahkan tanpa bukti pembelian. Dimensi enclosure untuk LCD 2004 juga masih TBD dan tidak dinyatakan siap cetak.

**DAFTAR PUSTAKA**

1. Kementerian Pendidikan dan Kebudayaan. *Buku Fisika SMA Kelas XII*. Jakarta: Pusat Kurikulum dan Perbukuan. (Materi listrik arus searah, Hukum Ohm, dan rangkaian listrik).
2. Jurnal Teknik Universitas Diponegoro. *Sistem Monitoring Ketinggian Air*. https://ejournal.undip.ac.id/index.php/teknik/article/download/23342/15383 (diakses November 2026).
3. Academia.edu. *Perancangan Sistem Pemrosesan Sinyal pada Alat Pendeteksi Ketinggian Air sebagai Peringatan Dini Banjir Berbasis ESP32*. https://www.academia.edu/169384793/ (diakses November 2026).
4. Espressif Systems. *ESP32 DevKit V1 Datasheet dan Technical Reference Manual*. https://www.espressif.com/sites/default/files/documentation/esp32_datasheet_en.pdf (diakses November 2026).
5. Jameco Electronics. *Water Level Indicator Electronics Project*. https://www.jameco.com/Jameco/workshop/JamecoBuilds/water-level-indicator-electronics-project.html (diakses November 2026).
6. Hackster.io. *IoT Solution for Water Level Monitoring Using ThingsCloud*. https://www.hackster.io/pankaj6/iot-solution-for-water-level-monitoring-using-thingscloud-0bae0e (diakses November 2026).
7. Random Nerd Tutorials. *ESP32 ADC – Read Analog Values with Arduino IDE*. https://randomnerdtutorials.com/esp32-adc-analog-read-arduino-ide/ (diakses November 2026).
8. r/embedded (Reddit). *How do I safely power my 16×2 I²C LCD at 5 V with ESP8266 (3.3 V only)?* (2023).
9. Curtocircuito. *Water Sensor Module User's Manual (K-0135)*.
10. Coolaxc. *Flood Early-Warning Alarm (proyek Arduino)*.

**LAMPIRAN: FORMAT DATA PENGUJIAN**

## **Lampiran 1. Kalibrasi Sensor Ketinggian Air**

| No. | Kondisi air | Pembacaan 1 | Pembacaan 2 | Pembacaan 3 | Pembacaan 4 | Pembacaan 5 | Rata-rata | Simpangan baku |
| --- | ----------- | ----------- | ----------- | ----------- | ----------- | ----------- | --------- | -------------- |
| 1 | Kering | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 2 | Air di bawah sensor | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 3 | Air menyentuh sensor | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 4 | Air di atas sensor | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |

Nilai ambang naik: `SENSOR_ON = `[Isi]`  
Nilai ambang turun: `SENSOR_OFF = `[Isi]`

## **Lampiran 2. Uji Fungsi dan Waktu Respons**

| No. | Aksi | LED hijau | LED merah | Buzzer | Tampilan LCD | Waktu respons (s) | Sesuai / tidak |
| --- | ---- | --------- | --------- | ------ | ------------ | ----------------- | -------------- |
| 1 | Air dinaikkan ke sensor | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 2 | Air diturunkan di bawah ambang | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 3 | Pengulangan 1 | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 4 | Pengulangan 2 | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 5 | Pengulangan 3 | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |

## **Lampiran 3. Pengukuran Besaran Listrik**

| No. | Kondisi | Tegangan sumber (V) | Tegangan LED (V) | Arus rangkaian (mA) | Daya (mW) | Arus INA219 (mA) | Daya INA219 (mW) |
| --- | ------- | ------------------- | ---------------- | ------------------- | --------- | ---------------- | ---------------- |
| 1 | Normal (LED hijau) | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 2 | Bahaya (LED merah + buzzer) | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |
| 3 | Buzzer aktif saja | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] | \[Isi\] |

Catatan: kolom INA219 diisi dari pembacaan modul pada jalur 5 V; kolom multimeter tetap dipakai sebagai pembanding. Daya dihitung \(P = V \times I\) dengan \(V\) dalam volt dan \(I\) dalam ampere; energi \(\sum P\,\Delta t/3600\) dalam Wh dengan \(\Delta t\) dalam detik. Seluruh angka harus berasal dari pengukuran nyata.

## **Lampiran 4. Dokumentasi**

| No. | Jenis dokumentasi | Keterangan |
| --- | ----------------- | ---------- |
| 1 | Foto wadah dan posisi sensor | \[Isi\] |
| 2 | Foto rangkaian pada breadboard | \[Isi\] |
| 3 | Foto kondisi normal (LED hijau) | \[Isi\] |
| 4 | Foto kondisi bahaya (LED merah + buzzer) | \[Isi\] |
| 5 | Tangkapan layar Serial Monitor (pembacaan sensor dan alamat I²C LCD) | \[Isi\] |
| 6 | Foto tampilan LCD pada kondisi normal dan bahaya | \[Isi\] |
