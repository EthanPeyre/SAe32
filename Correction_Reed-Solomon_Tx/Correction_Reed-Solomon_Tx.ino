#include <M5Stack.h>
#include <SPI.h>
#include <RH_RF95.h>

#define RFM95_CS   5
#define RFM95_DIO0 36
#define RFM95_RST  26      // mettre -1 si le RESET n'est pas câblé

RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

uint8_t state;
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];

#define EMISSION 0
#define DELAI    1
#define canal    0

#define NB_TESTS 6
const char *nomTest[NB_TESTS] = {
  "1 Sans erreur",
  "2 Erreur 1 octet DATA",
  "3 Erreur sur S",
  "4 Erreur sur SP",
  "5 Erreurs multiples",
  "6 Erreur de longueur"
};
int test = 0;                       // test courant (0 à 5)

int i;
uint16_t S, SP;
uint32_t nbTrames = 0;

void afficheTest() {
  M5.Lcd.fillRect(0, 40, 320, 30, BLACK);
  M5.Lcd.setCursor(0, 40);
  M5.Lcd.setTextColor(YELLOW, BLACK);
  M5.Lcd.printf("Test %s", nomTest[test]);
  M5.Lcd.setTextColor(WHITE, BLACK);
}

void lireBoutons() {
  M5.update();
  if (M5.BtnA.wasPressed()) { test = (test + NB_TESTS - 1) % NB_TESTS; afficheTest(); }
  if (M5.BtnC.wasPressed()) { test = (test + 1) % NB_TESTS;            afficheTest(); }
}

void setup() {
  M5.begin(true, false, true);
  M5.Power.begin();
  Serial.begin(115200);

  M5.Lcd.setTextSize(2);
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.println("LoRa TX (tests)");

  SPI.begin(18, 19, 23, RFM95_CS);

  if (RFM95_RST >= 0) {
    pinMode(RFM95_RST, OUTPUT);
    digitalWrite(RFM95_RST, LOW);  delay(10);
    digitalWrite(RFM95_RST, HIGH); delay(10);
  }

  if (!rf95.init()) {
    Serial.println("RF95 init erreur");
    M5.Lcd.setTextColor(RED);
    M5.Lcd.println("RF95 init erreur");
    while (1) delay(1000);
  }
  Serial.println("RF95 init OK");

  rf95.setTxPower(8, false);
  rf95.setModemConfig(RH_RF95::Bw125Cr45Sf128);
  rf95.setFrequency(433.1 + canal * 0.1);

  M5.Lcd.setCursor(0, 20);
  M5.Lcd.println("A: test - | C: test +");
  afficheTest();

  state = EMISSION;
  delay(1000);
}

void loop() {
  lireBoutons();

  switch (state) {
    case EMISSION: {
      uint8_t len = 24;             // longueur normale de la trame

      // ---- construction de la trame correcte ----
      S = 0; SP = 0;
      for (i = 0; i < 20; i++) {
        txbuf[i] = 255;
        S  = S  + txbuf[i];
        SP = SP + txbuf[i] * (i + 1);
      }
      txbuf[20] = S & 0x00FF;  txbuf[21] = (S & 0xFF00) >> 8;
      txbuf[22] = SP & 0x00FF; txbuf[23] = (SP & 0xFF00) >> 8;

      // ---- injection de l'erreur selon le test ----
      switch (test) {
        case 0: break;                              // sans erreur
        case 1: txbuf[9]  = 0x30; break;            // 1 octet de DATA (rang 10)
        case 2: txbuf[20] = 0x00; break;            // octet de poids faible de S
        case 3: txbuf[22] = 0x00; break;            // octet de poids faible de SP
        case 4: txbuf[3]  = 0x10;                   // 2 octets de DATA (rangs 4 et 13)
                txbuf[12] = 0x80; break;
        case 5: len = 23; break;                    // trame trop courte
      }

      // ---- affichage série de ce qui est réellement envoyé ----
      Serial.printf("TEST %s | trame de %d octets : ", nomTest[test], len);
      for (i = 0; i < len; i++) Serial.printf("|%02X", txbuf[i]);
      Serial.println();

      rf95.send(txbuf, len);
      rf95.waitPacketSent();
      nbTrames++;

      M5.Lcd.fillRect(0, 80, 320, 160, BLACK);
      M5.Lcd.setCursor(0, 80);
      M5.Lcd.setTextColor(CYAN, BLACK);
      M5.Lcd.printf("Trame envoyee : %lu\n", nbTrames);
      M5.Lcd.setTextColor(WHITE, BLACK);
      M5.Lcd.printf("Longueur : %d\n", len);

      state = DELAI;
      break;
    }

    case DELAI: {
      unsigned long t0 = millis();
      while (millis() - t0 < 1000) {   // attente 1 s sans bloquer les boutons
        lireBoutons();
        delay(10);
      }
      state = EMISSION;
      break;
    }
  }
}