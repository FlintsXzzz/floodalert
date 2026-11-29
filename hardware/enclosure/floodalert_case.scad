// FLOODALERT - kotak parameter untuk ESP32, LCD 2004 (20x4) dan wadah air.
// PERINGATAN: dimensi LCD belum diukur secara fisik. File ini BUKAN final/print-ready.
// Semua ukuran dalam mm. Nilai di sini adalah titik awal; ukur komponen nyata
// dan isi kolom "nilai_terukur" di params.csv sebelum mencetak.
// Tidak ada berkas STL yang disimpan di repositori.

wall        = 2.4;   // ketebalan dinding
case_x      = 100;   // panjang kotak elektronik
case_y      = 70;    // lebar kotak elektronik
case_z      = 35;    // tinggi badan kotak
lid_t       = 2.4;   // ketebalan tutup
clearance   = 0.35;  // toleransi cetak untuk lubang

box_x       = 80;    // wadah air (transparan)
box_y       = 50;
box_z       = 30;
box_wall    = 2.0;

lcd_w       = 0;     // TBD: ukur badan LCD 2004 (20x4) - belum diukur
lcd_h       = 27;
lcd_depth   = 12;

led_d       = 5.5;   // LED merah dan hijau 5 mm
buzzer_d    = 12.2;
gland_d     = 8.0;   // kabel sensor air
usb_w       = 12.5;
usb_h       = 6.5;
dc_d        = 6.5;

stand_d     = 7.0;   // penyangga papan ESP32
stand_h     = 8.0;
stand_inset = 7.0;

vent_w      = 2.0;
vent_l      = 16.0;
vent_count  = 5;
vent_gap    = 5.0;

// Badan kotak: dasar, dinding, penyangga papan, dan lubang kabel/konektor.
module case() {
  difference() {
    union() {
      // Dasar dan dinding.
      cube([case_x, case_y, wall]);
      translate([0, 0, wall])
        difference() {
          cube([case_x, case_y, case_z - wall]);
          translate([wall, wall, -1])
            cube([case_x - 2 * wall, case_y - 2 * wall,
                  case_z - wall + 2]);
        }

      // Empat penyangga papan dari sudut dasar.
      for (x = [stand_inset, case_x - stand_inset - stand_d])
        for (y = [stand_inset, case_y - stand_inset - stand_d])
          translate([x, y, wall])
            cylinder(d = stand_d, h = stand_h, $fn = 24);
    }

    // Kabel sensor air masuk lewat sisi kiri.
    translate([-1, case_y / 2, wall + 10])
      rotate([0, 90, 0])
        cylinder(d = gland_d + clearance, h = wall + 2, $fn = 24);

    // USB dan jack DC di sisi kanan.
    translate([case_x - wall, 14, wall + 9])
      cube([wall + 2, usb_w + clearance, usb_h + clearance]);
    translate([case_x - wall, case_y - 22, wall + 9])
      rotate([0, 90, 0])
        cylinder(d = dc_d + clearance, h = wall + 2, $fn = 24);

    // Ventilasi di dinding belakang.
    for (i = [0 : vent_count - 1])
      translate([18 + i * vent_gap, case_y - wall - 1, wall + 6])
        cube([vent_w + clearance, wall + 2, vent_l + clearance]);
  }

  // Wadah air transparan diletakkan di luar kotak elektronik, bukan dicetak
  // sebagai bagian yang sama; ini hanya penanda ruang di perakitan.
  %translate([case_x + 10, (case_y - box_y) / 2, 0])
    difference() {
      cube([box_x, box_y, box_z]);
      translate([box_wall, box_wall, box_wall])
        cube([box_x - 2 * box_wall, box_y - 2 * box_wall, box_z]);
    }
}

// Tutup: bukaan LCD, lubang LED, dan lubang buzzer.
module lid() {
  difference() {
    cube([case_x, case_y, lid_t]);

    // LCD menghadap ke atas.
    translate([(case_x - lcd_w) / 2, 8, -1])
      cube([lcd_w + clearance, lcd_h + clearance, lid_t + 2]);

    // LED merah/hijau dan buzzer.
    translate([16, case_y - 20, -1])
      cylinder(d = led_d + clearance, h = lid_t + 2, $fn = 24);
    translate([16, case_y - 34, -1])
      cylinder(d = led_d + clearance, h = lid_t + 2, $fn = 24);
    translate([case_x - 22, case_y - 27, -1])
      cylinder(d = buzzer_d + clearance, h = lid_t + 2, $fn = 32);

    // Ventilasi tambahan di tutup.
    for (i = [0 : vent_count - 1])
      translate([18 + i * vent_gap, case_y - 9, -1])
        cube([vent_w + clearance, 3 + clearance, lid_t + 2]);
  }
}

// Render kedua bagian; tutup diangkat supaya lubang terlihat.
case();
translate([0, case_y + 12, 0])
  lid();
