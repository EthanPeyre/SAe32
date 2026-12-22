#include <M5Stack.h>
#include <SimpleWiNo.h>

#define MAX_DATA_LEN      64
#define MULTICAST_ADDRESS 0x0010   // identique sur toutes les cartes
#define NODE_ADDRESS      0x0001   // à changer sur chaque carte (0x0002, 0x0003...)
#define TTL_MAX 7 // TTL pour la 4.3

#define DEBUG_TTL   //

SimpleWiNo wino;

uint8_t nseq = 0;   // numéro de séquence du prochain paquet émis 4.4

// Affiche sur le moniteur série ET sur l'écran du M5Stack
void afficher(const char* msg) {
  BSP_SERIAL.println(msg);
  M5.Lcd.println(msg);
}

void setup(void)
{
  M5.begin();                          // en premier
  BSP_BOARD_INIT();
  BSP_SERIAL.begin(115200);            // pas de while(!BSP_SERIAL)
  wino.init();
  wino.set(NODE_SHORT_ADDRESS, NODE_ADDRESS);
  wino.set(NODE_PANID, 0xcafe);
  wino.set(NODE_TXPOWER, 4);
  wino.set(NODE_FREQUENCY, 868100000);
  wino.set(NODE_BANDWIDTH, 125000);
  wino.set(NODE_SPREADING_FACTOR, 7);
  char buf[40];
  snprintf(buf, sizeof(buf), "Adresse : 0x%X", wino.get(NODE_SHORT_ADDRESS));
  afficher(buf);
}

void loop(void)
{
  uint8_t data[MAX_DATA_LEN + 1];   // +1 pour le '\0' d'affichage
  uint8_t len = 0;
  uint16_t srcMacAddr;
  char buf[40];
  int i;

  wino.process();

// Emission
if (BSP_SERIAL.available() > 0) {
  while (BSP_SERIAL.available() > 0) BSP_SERIAL.read();

  len = 0;                                          // ← à remettre
  wino.encodeUi16(MULTICAST_ADDRESS, &data[len]);   // ← @dst, à remettre
  len += 2;
  data[len] = 0;                                    // ttl initial
  len += 1;
  wino.encodeUi16(NODE_ADDRESS, &data[len]);        // @src
  len += 2;
  data[len] = nseq;                                 // nseq
  len += 1;
  nseq++;
  memcpy(&data[len], "test", 4);
  len += 4;

  afficher("Envoi du paquet...");
  wino.send(0xFFFF, data, len);
  afficher("Envoye !");
}

  // Réception
  if (wino.recv(&srcMacAddr, data, &len)) {
   
    // affichage octet
    for (int k = 0; k < len; k++) {
      BSP_SERIAL.print(data[k], HEX);
      BSP_SERIAL.print(" ");
      }
      BSP_SERIAL.println();

    i = 0;
    uint16_t multicastAddress = wino.decodeUi16(&data[i]);
    i += 2;
    uint8_t ttl = data[i];
    i += 1;
    uint16_t srcAddr = wino.decodeUi16(&data[i]);       // 4.4
    i += 2;
    uint8_t seq = data[i];                              // 4.4
    i += 1;

  // Macros debug TTL
  #ifdef DEBUG_TTL
    snprintf(buf, sizeof(buf), "dst=0x%X ttl=%d src=0x%X seq=%d", multicastAddress, ttl, srcAddr, seq);
    afficher(buf);
  #endif

   // 3. Test et réémission
   if (multicastAddress == MULTICAST_ADDRESS && ttl <= TTL_MAX) {
     data[len] = '\0';
      afficher((char*)&data[i]);
      data[2] = ttl + 1;               // le TTL est toujours à l'octet 2
      wino.send(0xFFFF, data, len);
    } else {
    afficher("Ignore");
   }
  }
}

//Node 1
