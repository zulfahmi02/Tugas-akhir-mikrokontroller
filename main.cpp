#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

#define WIFI_SSID     "BOT MIKRO"
#define WIFI_PASSWORD "password"
#define BOT_TOKEN     "8848363109:AAHpiWJiIpdfk0clkWQXYarOgxRTRvE3O3c"
#define CHAT_ID       "5882902700"

#define PIN_DHT22       4
#define PIN_MQ135      34
#define PIN_MQ6        35
#define PIN_FLAME      32
#define PIN_SOIL       33
#define PIN_PIR        13
#define PIN_RELAY      26
#define PIN_BUZZER     27
#define I2C_SDA        21
#define I2C_SCL        22

#define DHT_TYPE       DHT22
#define OLED_WIDTH     128
#define OLED_HEIGHT    64
#define OLED_ADDR      0x3C

#define SUHU_MAKS          35.0f
#define KELEMBAPAN_MAKS    80.0f
#define UDARA_BURUK        2500
#define GAS_BAHAYA         2500
#define AMBANG_API         1000
#define AMBANG_ALAS_BASAH  3000

#define INTERVAL_BACA         3000
#define INTERVAL_TELEGRAM     1000
#define COOLDOWN_NOTIF_KRITIS 15000
#define COOLDOWN_NOTIF_INFO   30000

DHT dht(PIN_DHT22, DHT_TYPE);
Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
WiFiClientSecure client;
UniversalTelegramBot bot(BOT_TOKEN, client);

float suhu = 0, kelembapan = 0;
int nilaiMQ135 = 0, nilaiMQ6 = 0, nilaiFlame = 0, nilaiSoil = 0;
bool adaGerakan = false;
bool statusRelay = false;
bool statusBuzzer = false;

unsigned long waktuBacaTerakhir = 0;
unsigned long waktuTelegramTerakhir = 0;
unsigned long waktuNotifKritisTerakhir = 0;
unsigned long waktuNotifInfoTerakhir = 0;

int halamanOLED = 0;
unsigned long waktuGantiHalaman = 0;

void koneksiWiFi() {
  Serial.print("Menghubungkan ke WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  int coba = 0;
  while (WiFi.status() != WL_CONNECTED && coba < 30) {
    delay(500);
    Serial.print(".");
    coba++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi terhubung! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nGagal terhubung WiFi, lanjut tanpa notifikasi.");
  }
}

void kirimTelegramKritis(String pesan) {
  if (WiFi.status() != WL_CONNECTED) return;
  unsigned long sekarang = millis();
  if (sekarang - waktuNotifKritisTerakhir < COOLDOWN_NOTIF_KRITIS) return;
  waktuNotifKritisTerakhir = sekarang;
  bot.sendMessage(CHAT_ID, pesan, "Markdown");
  Serial.println("[KRITIS] " + pesan);
}

void kirimTelegramInfo(String pesan) {
  if (WiFi.status() != WL_CONNECTED) return;
  unsigned long sekarang = millis();
  if (sekarang - waktuNotifInfoTerakhir < COOLDOWN_NOTIF_INFO) return;
  waktuNotifInfoTerakhir = sekarang;
  bot.sendMessage(CHAT_ID, pesan, "Markdown");
  Serial.println("[INFO] " + pesan);
}

void headerOLED(const char* judul, int x) {
  oled.fillRect(0, 0, 128, 12, SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_BLACK);
  oled.setCursor(x, 2);
  oled.print(judul);
  oled.setTextColor(SSD1306_WHITE);
}

void tampilOLED() {
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);

  if (halamanOLED == 0) {
    headerOLED("SUHU & KELEMBAPAN", 7);

    oled.setTextSize(1);
    oled.setCursor(0, 15);
    oled.print("Suhu :");
    oled.setTextSize(2);
    oled.setCursor(44, 14);
    oled.print(suhu, 1);
    oled.print(" C");

    oled.drawLine(0, 34, 128, 34, SSD1306_WHITE);

    oled.setTextSize(1);
    oled.setCursor(0, 38);
    oled.print("Hum  :");
    oled.setTextSize(2);
    oled.setCursor(44, 37);
    oled.print(kelembapan, 1);
    oled.print(" %");

    oled.setTextSize(1);
    oled.setCursor(0, 57);
    oled.print("Status: ");
    oled.print(suhu > SUHU_MAKS ? "!! PANAS" : "NORMAL");

  } else if (halamanOLED == 1) {
    headerOLED("KUALITAS UDARA", 20);

    bool udaraBuruk = nilaiMQ135 > UDARA_BURUK;
    bool gasBahaya  = nilaiMQ6   > GAS_BAHAYA;

    oled.setTextSize(1);
    oled.setCursor(0, 15);
    oled.print("MQ135 : "); oled.print(nilaiMQ135);

    oled.setCursor(0, 26);
    if (udaraBuruk) {
      oled.fillRect(0, 24, 128, 10, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
      oled.setCursor(10, 26); oled.print("!! UDARA BURUK !!");
      oled.setTextColor(SSD1306_WHITE);
    } else {
      oled.print("Status  : BAIK");
    }

    oled.drawLine(0, 38, 128, 38, SSD1306_WHITE);

    oled.setCursor(0, 42);
    oled.print("MQ6   : "); oled.print(nilaiMQ6);

    oled.setCursor(0, 53);
    if (gasBahaya) {
      oled.fillRect(0, 51, 128, 10, SSD1306_WHITE);
      oled.setTextColor(SSD1306_BLACK);
      oled.setCursor(10, 53); oled.print("!! GAS BERBAHAYA!");
      oled.setTextColor(SSD1306_WHITE);
    } else {
      oled.print("Status  : AMAN");
    }

  } else if (halamanOLED == 2) {
    headerOLED("STATUS KANDANG", 20);

    bool adaApi  = (nilaiFlame < AMBANG_API);
    bool alasBsh = (nilaiSoil  > AMBANG_ALAS_BASAH);

    oled.setTextSize(1);
    oled.setCursor(0, 15);
    oled.print("Api   : "); oled.print(adaApi     ? "!! TERDETEKSI" : "Aman");
    oled.setCursor(0, 27);
    oled.print("Gerak : "); oled.print(adaGerakan ? "!! TERDETEKSI" : "Aman");
    oled.setCursor(0, 39);
    oled.print("Alas  : "); oled.print(alasBsh    ? "!! BASAH"      : "Normal");
    oled.setCursor(0, 51);
    oled.print("Kipas : "); oled.print(statusRelay  ? "ON " : "OFF");
    oled.print("  Buz:");   oled.print(statusBuzzer ? "ON"  : "OFF");
  }

  oled.display();
}

void bacaSensor() {
  float s = dht.readTemperature();
  float k = dht.readHumidity();
  if (!isnan(s)) suhu = s;
  if (!isnan(k)) kelembapan = k;

  nilaiMQ135 = analogRead(PIN_MQ135);
  nilaiMQ6   = analogRead(PIN_MQ6);
  nilaiFlame = analogRead(PIN_FLAME);
  nilaiSoil  = analogRead(PIN_SOIL);
  adaGerakan = digitalRead(PIN_PIR);

  Serial.printf("[Sensor] Suhu:%.1f C | Hum:%.1f%% | MQ135:%d | MQ6:%d | Flame:%d | Soil:%d | PIR:%d\n",
    suhu, kelembapan, nilaiMQ135, nilaiMQ6, nilaiFlame, nilaiSoil, adaGerakan);
}

void evaluasiKondisi() {
  bool perluKipas      = (suhu > SUHU_MAKS) || (nilaiMQ135 > UDARA_BURUK);
  bool adaApi          = (nilaiFlame < AMBANG_API);
  bool adaGasBahaya    = (nilaiMQ6 > GAS_BAHAYA);
  bool alasTerlalBasah = (nilaiSoil > AMBANG_ALAS_BASAH);

  if (perluKipas && !statusRelay) {
    digitalWrite(PIN_RELAY, HIGH);
    statusRelay = true;
    Serial.println("[Relay] Kipas ON");
  } else if (!perluKipas && statusRelay) {
    digitalWrite(PIN_RELAY, LOW);
    statusRelay = false;
    Serial.println("[Relay] Kipas OFF");
  }

  bool bahayaBuzzer = adaApi || adaGasBahaya;

  if (bahayaBuzzer && !statusBuzzer) {
    digitalWrite(PIN_BUZZER, HIGH);
    statusBuzzer = true;
  } else if (!bahayaBuzzer && statusBuzzer) {
    digitalWrite(PIN_BUZZER, LOW);
    statusBuzzer = false;
  }

  if (adaApi) {
    kirimTelegramKritis("*[SmartKandang] PERINGATAN API!*\nFlame sensor mendeteksi api di kandang!\nNilai sensor: " + String(nilaiFlame));
  } else if (adaGasBahaya) {
    kirimTelegramKritis("*[SmartKandang] PERINGATAN GAS BERBAHAYA!*\nMQ6: " + String(nilaiMQ6) + "\nSegera periksa kandang!");
  }

  if (adaGerakan) {
    kirimTelegramInfo("*[SmartKandang] Gerakan Terdeteksi*\nPIR mendeteksi pergerakan di kandang.");
  }

  if (suhu > SUHU_MAKS) {
    kirimTelegramInfo("*[SmartKandang] Suhu Tinggi!*\nSuhu: " + String(suhu, 1) + " C\nKipas dinyalakan otomatis.");
  }

  if (nilaiMQ135 > UDARA_BURUK) {
    kirimTelegramInfo("*[SmartKandang] Kualitas Udara Buruk!*\nMQ135: " + String(nilaiMQ135) + "\nKipas dinyalakan otomatis.");
  }

  if (alasTerlalBasah) {
    kirimTelegramInfo("*[SmartKandang] Alas Kandang Basah!*\nNilai kelembapan alas: " + String(nilaiSoil));
  }
}

void cekPesanTelegram() {
  if (WiFi.status() != WL_CONNECTED) return;

  int jumlahPesan = bot.getUpdates(bot.last_message_received + 1);
  while (jumlahPesan) {
    for (int i = 0; i < jumlahPesan; i++) {
      String teks = bot.messages[i].text;
      String dari = bot.messages[i].chat_id;
      teks.toLowerCase();

      if (teks == "/status") {
        String balasan = "*SmartKandang v1.0 - Status Terkini*\n";
        balasan += "Suhu: " + String(suhu, 1) + " C\n";
        balasan += "Kelembapan: " + String(kelembapan, 1) + " %\n";
        balasan += "MQ135 (Udara): " + String(nilaiMQ135) + "\n";
        balasan += "MQ6 (Gas): " + String(nilaiMQ6) + "\n";
        balasan += "Flame: " + String(nilaiFlame) + "\n";
        balasan += "Soil Moisture: " + String(nilaiSoil) + "\n";
        balasan += "Gerakan PIR: " + String(adaGerakan ? "Ya" : "Tidak") + "\n";
        balasan += "Kipas: " + String(statusRelay ? "ON" : "OFF") + "\n";
        bot.sendMessage(dari, balasan, "Markdown");

      } else if (teks == "/kipason") {
        digitalWrite(PIN_RELAY, HIGH);
        statusRelay = true;
        bot.sendMessage(dari, "Kipas dinyalakan secara manual.", "");

      } else if (teks == "/kipasoff") {
        digitalWrite(PIN_RELAY, LOW);
        statusRelay = false;
        bot.sendMessage(dari, "Kipas dimatikan secara manual.", "");

      } else if (teks == "/help") {
        String bantuan = "*SmartKandang - Perintah Bot*\n";
        bantuan += "/status - Lihat semua data sensor\n";
        bantuan += "/kipason - Nyalakan kipas manual\n";
        bantuan += "/kipasoff - Matikan kipas manual\n";
        bantuan += "/help - Tampilkan bantuan ini";
        bot.sendMessage(dari, bantuan, "Markdown");
      }
    }
    jumlahPesan = bot.getUpdates(bot.last_message_received + 1);
  }
}

void setup() {
  Serial.begin(115200);
  Serial.println("\n=== SmartKandang v1.0 Booting ===");

  pinMode(PIN_PIR,    INPUT);
  pinMode(PIN_RELAY,  OUTPUT);
  pinMode(PIN_BUZZER, OUTPUT);
  digitalWrite(PIN_RELAY,  LOW);
  digitalWrite(PIN_BUZZER, LOW);

  Wire.begin(I2C_SDA, I2C_SCL);

  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR)) {
    Serial.println("OLED tidak ditemukan! Cek koneksi I2C.");
  } else {
    oled.clearDisplay();
    oled.setTextSize(1);
    oled.setTextColor(SSD1306_WHITE);
    oled.setCursor(0, 20);
    oled.println("  SmartKandang v1.0");
    oled.println("    Inisialisasi...");
    oled.display();
  }

  dht.begin();
  koneksiWiFi();
  client.setInsecure();

  Serial.println("Setup selesai. Sistem berjalan.");
}

void loop() {
  unsigned long sekarang = millis();

  if (sekarang - waktuBacaTerakhir >= INTERVAL_BACA) {
    waktuBacaTerakhir = sekarang;
    bacaSensor();
    evaluasiKondisi();
  }

  if (sekarang - waktuGantiHalaman >= 4000) {
    waktuGantiHalaman = sekarang;
    halamanOLED = (halamanOLED + 1) % 3;
  }
  tampilOLED();

  if (sekarang - waktuTelegramTerakhir >= INTERVAL_TELEGRAM) {
    waktuTelegramTerakhir = sekarang;
    cekPesanTelegram();
  }
}
