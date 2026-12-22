#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres =====
#define MY_ADR 0
#define CANAL 3             // identique sur TOUS les nœuds
#define SF 8
#define NB_ADR 10           // adresses 0 à 9
#define PERTE_DATA_PCT 0    // simule des collisions : % de DATA ignorées (ex. 30)
// ======================

#define E0 0
#define E1 1
#define E2 2
#define E3 3
#define TYPE_DATA 1
#define TYPE_ACK 2

uint8_t state, src, j;
bool nouvelle;
uint8_t RxSeq[NB_ADR];      // un NumSeq par émetteur (sinon fausses duplications)
uint32_t cpt[NB_ADR];       // trames reçues par émetteur
uint32_t doublons[NB_ADR];  // duplications par émetteur
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxbuf[RH_RF95_MAX_MESSAGE_LEN];
uint8_t rxlen;

void gererEcran() {
  if (M5.Lcd.getCursorY() > 220) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void setup() {
  M5.begin();
  
  M5.Power.begin();
  M5.Lcd.println("Rx puits ALOHA @0");

  if (!rf95.init())
    M5.Lcd.println("init M5 failed");
  else
    M5.Lcd.println("init M5 OK");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | 0x04), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  M5.Lcd.printf("Canal %d SF%d perte sim %d%%\n", CANAL, SF, PERTE_DATA_PCT);

  randomSeed(esp_random());
  for (j = 0; j < NB_ADR; j++) { RxSeq[j] = 255; cpt[j] = 0; doublons[j] = 0; }
  state = E0;
}

void loop() {
  gererEcran();

  switch (state) {

    case E0:
      rf95.setModeRx();
      state = E1;
      break;

    case E1:   // attente : DATA, pour moi, adresse source valide
      if (rf95.available()) {
        rxlen = sizeof(rxbuf);
        if (rf95.recv(rxbuf, &rxlen) && rxlen == 6 && rxbuf[2] == TYPE_DATA
            && rxbuf[1] == MY_ADR && rxbuf[0] < NB_ADR) {
          if (random(100) < PERTE_DATA_PCT) {
            M5.Lcd.printf("(DATA E%d perdue, simulee)\n", rxbuf[0]);
            state = E0;
          } else {
            state = E2;
          }
        } else {
          state = E0;
        }
      }
      break;

    case E2:   // affichage ou duplication, par émetteur
      src = rxbuf[0];
      nouvelle = (rxbuf[3] != RxSeq[src]);
      if (nouvelle) {
        RxSeq[src] = rxbuf[3];
        cpt[src]++;
        M5.Lcd.printf("E%d DATA %d (total E%d: %lu)\n", src, rxbuf[3], src, cpt[src]);
      } else {
        doublons[src]++;
        M5.Lcd.printf("E%d duplication %d (x%lu)\n", src, rxbuf[3], doublons[src]);
      }
      state = E3;
      break;

    case E3:   // ACK vers la source, même NumSeq que la DATA
      txbuf[0] = MY_ADR;
      txbuf[1] = src;
      txbuf[2] = TYPE_ACK;
      txbuf[3] = rxbuf[3];
      rf95.send(txbuf, 4);
      rf95.waitPacketSent();
      state = E0;
      break;

    default:
      state = E0;
      break;
  }
}