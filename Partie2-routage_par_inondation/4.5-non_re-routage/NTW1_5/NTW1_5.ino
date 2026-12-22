#include <M5Stack.h>
#include <SimpleWiNo.h>


#define MAX_DATA_LEN      64
#define MULTICAST_ADDRESS 0x0010   // identique sur toutes les cartes
#define NODE_ADDRESS      0x0001   // à changer sur chaque carte
#define TTL_MAX           7        // 4.3
#define DEBUG_TTL
SimpleWiNo wino;
uint8_t  nseq = 0;                 // 4.4 : numéro de séquence du prochain paquet émis
uint16_t lastSrc = 0xFFFF;         // 4.5 : dernier paquet routé
uint8_t  lastSeq = 0;


// 4.5 : vrai si le paquet a déjà été routé, sinon le mémorise et renvoie faux
bool dejaRoute(uint16_t src, uint8_t seq) {
  if (src == lastSrc && seq == lastSeq) return true;
  lastSrc = src;
  lastSeq = seq;
  return false;
}


void afficher(const char* msg) {
  BSP_SERIAL.println(msg);
  M5.Lcd.println(msg);
}


void setup(void)
{
  M5.begin();
  BSP_BOARD_INIT();
  BSP_SERIAL.begin(115200);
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
  uint8_t data[MAX_DATA_LEN + 1];
  uint8_t len = 0;
  uint16_t srcMacAddr;
  char buf[60];
  int i;


  wino.process();


  // Émission
  if (BSP_SERIAL.available() > 0) {
    while (BSP_SERIAL.available() > 0) BSP_SERIAL.read();


    len = 0;
    wino.encodeUi16(MULTICAST_ADDRESS, &data[len]);   // @dst
    len += 2;
    data[len] = 0;                                    // ttl initial
    len += 1;
    wino.encodeUi16(NODE_ADDRESS, &data[len]);        // @src
    len += 2;
    data[len] = nseq;                                 // nseq
    len += 1;
    memcpy(&data[len], "test", 4);
    len += 4;


    lastSrc = NODE_ADDRESS;                           // 4.5 : la source marque son paquet
    lastSeq = nseq;
    nseq++;


    afficher("Envoi du paquet...");
    wino.send(0xFFFF, data, len);
    afficher("Envoye !");
  }


  // Réception
  if (wino.recv(&srcMacAddr, data, &len)) {
    i = 0;
    uint16_t multicastAddress = wino.decodeUi16(&data[i]);
    i += 2;
    uint8_t ttl = data[i];
    i += 1;
    uint16_t srcAddr = wino.decodeUi16(&data[i]);
    i += 2;
    uint8_t seq = data[i];
    i += 1;


#ifdef DEBUG_TTL
    snprintf(buf, sizeof(buf), "dst=0x%X ttl=%d src=0x%X seq=%d", multicastAddress, ttl, srcAddr, seq);
    afficher(buf);
#endif


    if (multicastAddress == MULTICAST_ADDRESS && ttl <= TTL_MAX && !dejaRoute(srcAddr, seq)) {
      data[len] = '\0';
      afficher((char*)&data[i]);
      data[2] = ttl + 1;
      wino.send(0xFFFF, data, len);
    } else {
      afficher("Ignore");
    }
  }
}

// Node 1
