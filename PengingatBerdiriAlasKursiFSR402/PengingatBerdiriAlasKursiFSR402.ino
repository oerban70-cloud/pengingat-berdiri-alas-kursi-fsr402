// Pengingat Berdiri — Alas Kursi FSR402 + ESP32
//
// Cara kerja:
//   Alas kursi berisi sensor FSR402. Saat seseorang duduk, berat badan
//   menekan FSR sehingga hambatannya turun dan tegangan di titik ADC naik.
//   FSR dipasang seri dengan resistor 10k sebagai pembagi tegangan:
//   3V3 -> FSR402 -> titik ADC -> resistor 10k -> GND.
//   ESP32 membaca tegangan di titik ADC tiap 100 ms. Bila duduk terus
//   selama 45 menit, buzzer berbunyi (bip 3x, ulang tiap 60 detik) dan
//   LED merah menyala sampai pengguna berdiri.
//
// Wiring:
//   FSR402      : kaki 1 -> 3V3, kaki 2 -> GPIO34 (ADC) + resistor 10k ke GND
//   Buzzer aktif 5V (aktif HIGH): + -> GPIO25, - -> GND
//   LED merah   : GPIO26 -> resistor 220 ohm -> GND
//   Catu        : ESP32 DevKit via USB 5V; FSR dari 3V3
//
// Library: tidak ada (hanya Arduino core ESP32).
// Board: ESP32 Dev Module (ESP32 core 4.0.0).

// ---------------- konfigurasi pin ----------------
const int PIN_FSR_ADC = 34;  // ADC1, input-only (tanpa pull-up/down)
const int PIN_BUZZER = 25;   // buzzer aktif 5V, aktif HIGH
const int PIN_LED = 26;      // LED merah, aktif HIGH

// ---------------- konfigurasi sensor ----------------
const int AMBANG_DUDUK = 1500;    // ADC >= ini dianggap duduk
const int AMBANG_BERDIRI = 900;   // ADC <= ini dianggap berdiri (histeresis)
const unsigned long INTERVAL_BACA_MS = 100;      // jeda antar pembacaan ADC, ms
const unsigned long DEBOUNCE_MS = 3000;          // status baru sah setelah bertahan selama ini, ms
const unsigned long INTERVAL_SERIAL_MS = 5000;   // jeda antar print Serial, ms
const long BAUD_SERIAL = 115200;                 // baud rate Serial Monitor

// ---------------- konfigurasi timer duduk ----------------
const unsigned long BATAS_DUDUK_MS = 2700000UL;  // 45 menit duduk terus-menerus, ms

// ---------------- konfigurasi pengingat ----------------
const int JUMLAH_BIP = 3;                        // bip per siklus pengingat
const unsigned long DURASI_BIP_MS = 300;         // buzzer nyala per bip, ms
const unsigned long JEDA_BIP_MS = 300;           // buzzer mati antar bip, ms
const unsigned long INTERVAL_PENGINGAT_MS = 60000;  // jeda antar siklus bip, ms
// Satu siklus bip = JUMLAH_BIP * (DURASI_BIP_MS + JEDA_BIP_MS) = 1800 ms.

// ---------------- status duduk ----------------
enum StatusDuduk {
  BERDIRI,
  DUDUK
};

StatusDuduk statusSaatIni = BERDIRI;      // status yang sudah lolos debounce
StatusDuduk statusKandidat = BERDIRI;     // status yang sedang diuji debounce
unsigned long waktuKandidatMulai = 0;     // millis saat kandidat mulai bertahan
unsigned long waktuDudukMulai = 0;        // millis saat status DUDUK disahkan
unsigned long waktuBacaTerakhir = 0;      // millis pembacaan ADC terakhir
unsigned long waktuSerialTerakhir = 0;    // millis print Serial terakhir

// ---------------- status pengingat ----------------
bool pengingatAktif = false;               // true bila sudah duduk 45 menit
unsigned long waktuSiklusMulai = 0;        // millis awal siklus bip berjalan
int nilaiAdcTerakhir = 0;                  // ADC terakhir, untuk print Serial

// ---------------- baca sensor ----------------
// Membaca ADC GPIO34 satu kali dan menyimpannya untuk print Serial.
int bacaSensor() {
  nilaiAdcTerakhir = analogRead(PIN_FSR_ADC);
  return nilaiAdcTerakhir;
}

// ---------------- perbarui status duduk ----------------
// Menentukan status kandidat dari ADC dengan histeresis:
//   ADC >= AMBANG_DUDUK   -> kandidat DUDUK
//   ADC <= AMBANG_BERDIRI -> kandidat BERDIRI
//   di antara keduanya     -> pertahankan status terakhir (tidak ada kandidat baru)
// Status kandidat baru disahkan hanya bila bertahan DEBOUNCE_MS terus-menerus.
// Saat status disahkan menjadi BERDIRI, timer duduk direset dan pengingat mati.
void updateStatus(int nilaiAdc, unsigned long sekarang) {
  StatusDuduk kandidatBaru = statusSaatIni;

  if (nilaiAdc >= AMBANG_DUDUK) {
    kandidatBaru = DUDUK;
  } else if (nilaiAdc <= AMBANG_BERDIRI) {
    kandidatBaru = BERDIRI;
  } else {
    // Zona histeresis: pertahankan status terakhir, batalkan kandidat yang tertunda.
    statusKandidat = statusSaatIni;
    return;
  }

  if (kandidatBaru == statusSaatIni) {
    // Sudah sesuai status berjalan, tidak ada yang perlu di-debounce.
    statusKandidat = statusSaatIni;
    return;
  }

  if (kandidatBaru != statusKandidat) {
    // Kandidat baru muncul: mulai hitung waktu bertahannya.
    statusKandidat = kandidatBaru;
    waktuKandidatMulai = sekarang;
    return;
  }

  if (sekarang - waktuKandidatMulai >= DEBOUNCE_MS) {
    // Kandidat bertahan cukup lama: sahkan sebagai status baru.
    statusSaatIni = statusKandidat;
    if (statusSaatIni == DUDUK) {
      waktuDudukMulai = sekarang;
    } else {
      // Berdiri: timer duduk reset dan pengingat berhenti.
      waktuDudukMulai = 0;
      pengingatAktif = false;
      digitalWrite(PIN_BUZZER, LOW);
      digitalWrite(PIN_LED, LOW);
    }
  }
}

// ---------------- hitung lama duduk ----------------
// Mengembalikan lama duduk terus-menerus dalam milidetik.
// Nol bila status saat ini BERDIRI.
unsigned long hitungDuduk(unsigned long sekarang) {
  if (statusSaatIni != DUDUK) {
    return 0;
  }
  return sekarang - waktuDudukMulai;
}

// ---------------- pengingat berdiri ----------------
// Bila lama duduk mencapai BATAS_DUDUK_MS, aktifkan mode pengingat:
// LED merah menyala selama mode pengingat, buzzer berbunyi bip 3x
// (nyala 300 ms, mati 300 ms) lalu ulang tiap 60 detik selama masih duduk.
// Berdiri mematikan pengingat (ditangani di updateStatus).
// Non-blocking: memakai millis, tanpa delay.
void pengingat(unsigned long lamaDuduk, unsigned long sekarang) {
  if (statusSaatIni != DUDUK) {
    return;
  }

  if (!pengingatAktif) {
    if (lamaDuduk >= BATAS_DUDUK_MS) {
      pengingatAktif = true;
      waktuSiklusMulai = sekarang;
    } else {
      return;
    }
  }

  // Mode pengingat aktif: LED menyala terus selama masih duduk.
  digitalWrite(PIN_LED, HIGH);

  // Posisi di dalam siklus pengingat (0..INTERVAL_PENGINGAT_MS).
  unsigned long posisiSiklus = sekarang - waktuSiklusMulai;
  if (posisiSiklus >= INTERVAL_PENGINGAT_MS) {
    // Siklus selesai, mulai siklus berikutnya.
    waktuSiklusMulai = sekarang;
    posisiSiklus = 0;
  }

  // Jadwal bip di awal siklus: tiap bip nyala DURASI_BIP_MS lalu mati JEDA_BIP_MS.
  // Di luar jendela bip (setelah bip terakhir), buzzer diam sampai siklus berikut.
  const unsigned long durasiSatuBip = DURASI_BIP_MS + JEDA_BIP_MS;
  const unsigned long jendelaBip = (unsigned long)JUMLAH_BIP * durasiSatuBip;
  bool buzzerNyala = false;
  if (posisiSiklus < jendelaBip) {
    unsigned long posisiDalamBip = posisiSiklus % durasiSatuBip;
    buzzerNyala = (posisiDalamBip < DURASI_BIP_MS);
  }
  digitalWrite(PIN_BUZZER, buzzerNyala ? HIGH : LOW);
}

// ---------------- cetak status ke Serial ----------------
void cetakStatus(int nilaiAdc, unsigned long lamaDuduk) {
  Serial.print("ADC=");
  Serial.print(nilaiAdc);
  Serial.print(" status=");
  Serial.print(statusSaatIni == DUDUK ? "DUDUK" : "BERDIRI");
  Serial.print(" duduk=");
  Serial.print(lamaDuduk / 60000UL);
  Serial.print(" menit");
  if (pengingatAktif) {
    Serial.print(" (INGAT BERDIRI!)");
  }
  Serial.println();
}

void setup() {
  Serial.begin(BAUD_SERIAL);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_BUZZER, LOW);
  digitalWrite(PIN_LED, LOW);

  // GPIO34 adalah ADC1 input-only; tidak perlu pull-up/down.
  pinMode(PIN_FSR_ADC, INPUT);

  Serial.println("Pengingat Berdiri (alas kursi FSR402) siap.");
  Serial.println("Duduk 45 menit -> buzzer bip 3x + LED merah.");
}

void loop() {
  unsigned long sekarang = millis();

  if (sekarang - waktuBacaTerakhir >= INTERVAL_BACA_MS) {
    waktuBacaTerakhir = sekarang;
    int nilaiAdc = bacaSensor();
    updateStatus(nilaiAdc, sekarang);
    unsigned long lamaDuduk = hitungDuduk(sekarang);
    pengingat(lamaDuduk, sekarang);
  }

  if (sekarang - waktuSerialTerakhir >= INTERVAL_SERIAL_MS) {
    waktuSerialTerakhir = sekarang;
    cetakStatus(nilaiAdcTerakhir, hitungDuduk(sekarang));
  }
}
