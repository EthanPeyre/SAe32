#include <M5Stack.h>
#include <SPI.h>
#include <RH_RF95.h>

#define RFM95_CS   5
#define RFM95_DIO0 36
#define RFM95_RST  26      // mettre -1 si le RESET n'est pas câblé

RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

uint8_t state;
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;
int rxFrames;
int i, j, erreur, rang;
uint16_t Sr, SPr, Sc, SPc;

#define ECOUTE    1
#define TEST_RX   2
#define AFFICHAGE 3

#define canal 0

void statut(const char *msg, uint16_t couleur) {
  M5.Lcd.setTextColor(couleur, BLACK);
  M5.Lcd.println(msg);
  M5.Lcd.setTextColor(WHITE, BLACK);
}

void setup() {
  M5.begin(true, false, true);
  M5.Power.begin();
  Serial.begin(115200);

  M5.Lcd.setTextSize(2);
  M5.Lcd.fillScreen(BLACK);
  M5.Lcd.setCursor(0, 0);
  M5.Lcd.println("LoRa RX");

  SPI.begin(18, 19, 23, RFM95_CS);

  if (RFM95_RST >= 0) {
    pinMode(RFM95_RST, OUTPUT);
    digitalWrite(RFM95_RST, LOW);  delay(10);
    digitalWrite(RFM95_RST, HIGH); delay(10);
  }

  if (!rf95.init()) {
    Serial.println("RF95 init erreur");
    statut("RF95 init erreur", RED);
    while (1) delay(1000);
  }
  Serial.println("RF95 init OK");
  statut("RF95 init OK", GREEN);

  // même configuration que l'émetteur
  rf95.setTxPower(8, false);
  rf95.setModemConfig(RH_RF95::Bw125Cr45Sf128);
  rf95.setFrequency(433.1 + canal * 0.1);

  state = ECOUTE;
  rxFrames = 0;
  delay(3000);
  Serial.println("boucle principale");
}

void loop() {
  M5.update();

  switch (state) {
    case ECOUTE:
      state = TEST_RX;
      break;

    case TEST_RX:
      if (rf95.available())
        state = AFFICHAGE;
      else
        state = ECOUTE;
      break;

    case AFFICHAGE:
      rxlen = sizeof(rxbuf);          // à remettre à la taille max avant chaque recv()
      if (rf95.recv(rxbuf, &rxlen)) {
        rxFrames++;
        Serial.printf("AFFICHAGE : Trame[%d] de %d octets : |", rxFrames, rxlen);
        for (j = 0; j < rxlen; j++)
          Serial.printf("%02X|", rxbuf[j]);
        Serial.println();

        // rxlen = 23;       // simulation erreur de longueur
        // rxbuf[19] = 48;   // simulation erreur sur un octet

        M5.Lcd.fillRect(0, 40, 320, 200, BLACK);
        M5.Lcd.setCursor(0, 40);
        M5.Lcd.setTextColor(CYAN, BLACK);
        M5.Lcd.printf("Trame %d (%d o)\n", rxFrames, rxlen);
        M5.Lcd.printf("RSSI: %d dBm\n", rf95.lastRssi());
        M5.Lcd.setTextColor(WHITE, BLACK);

        if (rxlen != 24) {
          Serial.printf("erreur de longueur de trame : %d !\n", rxlen);
          statut("Erreur de longueur !", RED);
        }
        else {
          Sr  = rxbuf[20] + rxbuf[21] * 256;
          SPr = rxbuf[22] + rxbuf[23] * 256;

          Sc = 0; SPc = 0;
          for (i = 0; i < 20; i++) {
            Sc  = Sc  + rxbuf[i];
            SPc = SPc + rxbuf[i] * (i + 1);
          }
          Serial.printf("Sr=%d SPr=%d Sc=%d SPc=%d\n", Sr, SPr, Sc, SPc);
          M5.Lcd.printf("Sr=%u Sc=%u\nSPr=%u SPc=%u\n", Sr, Sc, SPr, SPc);

          if (Sr != Sc) {
            Serial.println("une correction est utile !");
            erreur = (int)Sc - (int)Sr;
            Serial.printf("Valeur erreur = %d\n", erreur);

            rang = ((int)SPc - (int)SPr) / erreur;
            Serial.printf("Rang erreur = %d\n", rang);

            if (rang >= 1 && rang <= 20) {
              Serial.printf("correction de %02X en %02X\n",
                            rxbuf[rang - 1], rxbuf[rang - 1] - erreur);
              statut("Erreur corrigee", YELLOW);
              M5.Lcd.printf("Octet %d: %02X -> %02X\n", rang,
                            rxbuf[rang - 1], (uint8_t)(rxbuf[rang - 1] - erreur));
            }
            else {
              Serial.println("Erreur sur la redondance, pas sur les DATA utiles");
              statut("Erreur redondance", ORANGE);
            }
          }
          else if (SPr != SPc) {
            Serial.println("Erreur sur la redondance, pas sur les DATA utiles");
            statut("Erreur redondance", ORANGE);
          }
          else {
            statut("Trame OK", GREEN);
          }
        }
      }
      state = ECOUTE;
      break;

    default:
      break;
  }
}