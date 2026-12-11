# Pengingat Berdiri — Alas Kursi FSR402

Alat pengingat berdiri berbasis ESP32 dan sensor gaya FSR402 yang dipasang di alas kursi. Kalau kamu duduk terlalu lama, alat ini mengingatkanmu untuk berdiri dan bergerak.

Video Short: https://www.youtube.com/shorts/-ulKTdDu340

## Masalah

Duduk berjam-jam tanpa jeda bikin badan pegal dan tidak sehat. Pengingat di HP gampang diabaikan karena tidak tahu apakah kita benar-benar sedang duduk atau tidak. Alat ini mendeteksi kondisi duduk secara nyata lewat sensor di alas kursi, jadi pengingat hanya berbunyi saat kamu memang sudah duduk terlalu lama.

## Cara kerja

1. Sensor FSR402 di alas kursi membaca tekanan saat diduduki. Nilai ADC dibaca dari GPIO34.
2. Nilai ADC di atas ambang duduk dianggap duduk; di bawah ambang berdiri dianggap berdiri. Ada histeresis di antara kedua ambang supaya status tidak lompat-lompat.
3. Status baru (duduk atau berdiri) baru disahkan setelah bertahan 3 detik terus-menerus (debounce).
4. Kalau kamu duduk terus-menerus selama 45 menit, mode pengingat aktif: buzzer berbunyi bip 3 kali, diulang tiap 60 detik, dan LED merah menyala sampai kamu berdiri.
5. Begitu kamu berdiri, timer duduk di-reset dan pengingat berhenti.

## Wiring

| Komponen | Koneksi |
| --- | --- |
| FSR402 kaki 1 | 3V3 |
| FSR402 kaki 2 | GPIO34 (ADC), plus resistor pembagi 10 kΩ ke GND |
| Buzzer aktif 5V, plus | GPIO25 (aktif HIGH) |
| Buzzer aktif 5V, minus | GND |
| LED merah | GPIO26, seri resistor 220 Ω ke GND |
| Catu daya | USB 5V |

Skema lengkap: lihat `schematic.png`.

## Konfigurasi

Semua nilai bisa diubah di bagian atas sketch `PengingatBerdiriAlasKursiFSR402.ino`:

| Pengaturan | Nilai |
| --- | --- |
| Ambang duduk | ADC 1500 ke atas |
| Ambang berdiri | ADC 900 ke bawah |
| Debounce status | 3 detik |
| Batas duduk sebelum pengingat | 45 menit |
| Pola pengingat | Bip 3 kali, tiap bip 300 ms nyala dan 300 ms mati, diulang tiap 60 detik |
| LED pengingat | LED merah menyala selama mode pengingat |

## Library

Tidak ada library eksternal. FSR402 dibaca langsung lewat ADC bawaan ESP32, buzzer dan LED dikendalikan lewat digital output biasa.

## Angka compile terverifikasi

| Ukuran | Nilai |
| --- | --- |
| Flash | 297.953 byte, 22 persen dari 1.310.720 byte |
| RAM | 23.336 byte, 7 persen dari 327.680 byte |
| Toolchain | arduino-cli 1.6.0, ESP32 core 4.0.0, board esp32:esp32:esp32 |

## Lisensi

MIT — lihat file `LICENSE`.
