#include <SPI.h>
#include <RH_RF95.h>
#include <M5Stack.h>
#include <stdarg.h>

#define RFM95_CS 5
#define RFM95_DIO0 36
RH_RF95 rf95(RFM95_CS, RFM95_DIO0);

// ===== Paramètres =====
#define CANAL 3
#define SF 8
#define CRC_RADIO 0
#define EIT_MS 2000
#define PAYLOAD_VARIE 0    // 0 = 20 octets à 255 (exemple du cours) | 1 = valeurs différentes
#define COULEURS 1         // 0 = tout en blanc
#define SIM_MASQUE 0xDA    // 255 ^ 0xDA = 37 : reproduit l'exemple du cours
// ======================

// Scénarios d'erreur, changés avec le bouton B (appliqués APRÈS le calcul de S et SP)
struct Scenario { const char *nom; int8_t o1; int8_t o2; uint8_t longueur; };
const Scenario SCEN[] = {
  {"aucune erreur",     -1, -1, 24},
  {"octet 0 (rang 1)",   0, -1, 24},
  {"octet 10 (rang 11)", 10, -1, 24},
  {"S (octet 20)",       20, -1, 24},
  {"SP (octet 22)",      22, -1, 24},
  {"2 octets (0 et 5)",   0,  5, 24},
  {"longueur 23",        -1, -1, 23},
};
const uint8_t NB_SCEN = sizeof(SCEN) / sizeof(SCEN[0]);

#define EMISSION 0
#define DELAI 1

uint8_t state, i, scen = 0;
uint16_t S, SP;
uint32_t nbTrames = 0, tEmission = 0;
bool emissionPause = false;
uint8_t txbuf[RH_RF95_MAX_MESSAGE_LEN];

void aff(uint16_t couleur, const char *fmt, ...) {
  char buf[128];
  va_list args;
  va_start(args, fmt);
  vsnprintf(buf, sizeof(buf), fmt, args);
  va_end(args);
  Serial.print(buf);
  M5.Lcd.setTextColor(COULEURS ? couleur : WHITE, BLACK);
  M5.Lcd.print(buf);
}

void gererEcran() {
  if (M5.Lcd.getCursorY() > 200) {
    M5.Lcd.fillScreen(BLACK);
    M5.Lcd.setCursor(0, 0);
  }
}

void afficherHex(const uint8_t *b, uint8_t n, uint16_t c) {
  char h[2 * 24 + 1];
  h[0] = 0;
  if (n > 24) n = 24;
  for (uint8_t k = 0; k < n; k++) sprintf(h + 2 * k, "%02X", b[k]);
  aff(c, "%s\n", h);
}

void setup() {
  Serial.begin(115200);
  M5.begin();
  M5.Power.begin();
  aff(CYAN, "Tx Reed-Solomon\n");

  if (!rf95.init()) aff(RED, "init M5 failed\n");
  else              aff(GREEN, "init M5 OK\n");

  RH_RF95::ModemConfig cfg = { 0x72, (uint8_t)((SF << 4) | (CRC_RADIO ? 0x04 : 0x00)), 0x04 };
  rf95.setModemRegisters(&cfg);
  rf95.setFrequency(867.1 + CANAL * 0.2);
  aff(WHITE, "Canal %d SF%d CRC radio %d\n", CANAL, SF, CRC_RADIO);
  aff(WHITE, "A:pause  B:scenario suivant\n");
  aff(YELLOW, "Scenario : %s\n", SCEN[scen].nom);

  state = EMISSION;
  delay(2000);
}

void loop() {
  M5.update();
  if (M5.BtnA.wasPressed()) {
    emissionPause = !emissionPause;
    if (emissionPause) aff(YELLOW, "-- emission en pause --\n");
    else               aff(YELLOW, "-- emission reprise --\n");
  }
  if (M5.BtnB.wasPressed()) {
    scen = (scen + 1) % NB_SCEN;
    aff(YELLOW, "Scenario : %s\n", SCEN[scen].nom);
  }

  switch (state) {

    case EMISSION:
      if (emissionPause) break;
      gererEcran();

      S = 0;
      SP = 0;
      for (i = 0; i < 20; i++) {
        txbuf[i] = PAYLOAD_VARIE ? (uint8_t)(i * 13 + 7) : 255;
        S  += txbuf[i];
        SP += txbuf[i] * (i + 1);
      }
      txbuf[20] = S & 0xFF;   txbuf[21] = S >> 8;
      txbuf[22] = SP & 0xFF;  txbuf[23] = SP >> 8;

      nbTrames++;
      aff(CYAN, "#%lu  %s\n", (unsigned long)nbTrames, SCEN[scen].nom);
      aff(WHITE, "S=%u SP=%u\n", S, SP);        // valeurs correctes, calculées avant l'erreur

      if (SCEN[scen].o1 >= 0) txbuf[SCEN[scen].o1] ^= SIM_MASQUE;
      if (SCEN[scen].o2 >= 0) txbuf[SCEN[scen].o2] ^= SIM_MASQUE;
      afficherHex(txbuf, SCEN[scen].longueur, WHITE);   // trame réellement émise

      rf95.send(txbuf, SCEN[scen].longueur);
      rf95.waitPacketSent();
      tEmission = millis();
      state = DELAI;
      break;

    case DELAI:
      if (millis() - tEmission >= EIT_MS) state = EMISSION;
      break;
  }
}