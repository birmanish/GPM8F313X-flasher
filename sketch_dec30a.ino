/*
  Essais d'ecriture puis programmation de la puce 2 (CK2/DA2) GPM8F3133D. Uno / Nano 5 V.
  Efface TOUTE la puce puis y écrit un petit firmware de test inoffensif.
  L'effacement est DEFINITIF.

  BATTERIE DU CONTROLEUR DEBRANCHEE, condensateurs a 0 V.
    5V  -> +5          GND -> GND
    D2  -> 330 ohms -> CK2
    D3  -> 330 ohms -> DA2
  Moniteur série : 115200 bauds
    i         : lit l'identifiant (sans danger)
    ESSAI2    : efface, essaie plusieurs facons d'ecrire, garde celle qui
                marche, puis flashe et teste le firmware
    t         : refait seulement le test du firmware
*/
const byte CK = 2, DA = 3;
const byte ATTENTE_US = 2;

// Firmware de test : saut en 0x0000, programme en 0x0100, le reste a FF.
const byte SAUT[] PROGMEM = {0x02, 0x01, 0x00};
const byte PROG[] PROGMEM = {0xC2, 0xAF, 0x75, 0x81, 0x30, 0xC2, 0xA3, 0x75, 0x97, 0x00, 0x75, 0xA3, 0x08, 0xC2, 0xC2, 0x75, 0x97, 0x01, 0x75, 0xC3, 0x04, 0x75, 0x97, 0x00, 0x7D, 0x03, 0xD2, 0xC2, 0xD2, 0xA3, 0x12, 0x01, 0x33, 0xC2, 0xC2, 0xC2, 0xA3, 0x12, 0x01, 0x33, 0xDD, 0xF0, 0x7D, 0x04, 0x12, 0x01, 0x33, 0xDD, 0xFB, 0x80, 0xE5, 0x7A, 0x03, 0x7B, 0x00, 0x7C, 0x00, 0xDC, 0xFE, 0xDB, 0xFA, 0xDA, 0xF6, 0x22};
// Octets presents d'origine en 0x8C-0x8E, remis tels quels.
const byte ORIG[] PROGMEM = {0xD2, 0x60, 0x22};

typedef byte (*Source)(unsigned int);   // doit rester avant la premiere fonction

byte image(unsigned int a) {
  if (a < sizeof(SAUT)) return pgm_read_byte(SAUT + a);
  if (a >= 0x8C && a < 0x8C + sizeof(ORIG)) return pgm_read_byte(ORIG + (a - 0x8C));
  if (a >= 0x100 && a < 0x100 + sizeof(PROG)) return pgm_read_byte(PROG + (a - 0x100));
  return 0xFF;                 // y compris 0x8F : la puce reste deverrouillee
}

bool rapide = false;           // acces direct au port (Uno / Nano : D2 = PD2, D3 = PD3)
void broche(byte p, bool n) {
#ifdef __AVR__
  if (rapide) {
    if (n) PORTD |= (1 << p); else PORTD &= ~(1 << p);
    delayMicroseconds(1);
    return;
  }
#endif
  digitalWrite(p, n); delayMicroseconds(ATTENTE_US);
}
void ck(bool n) { broche(CK, n); }
void da(bool n) { broche(DA, n); }

void debut() {                 // CK haut, DA descend, CK bas
  pinMode(DA, OUTPUT);
  da(HIGH); ck(HIGH); da(LOW); ck(LOW);
}

void fin() {                   // DA bas, CK haut, DA monte, CK bas
  pinMode(DA, OUTPUT);
  da(LOW); ck(HIGH); da(HIGH); ck(LOW);
}

void bitSortie(bool b) { da(b); ck(HIGH); ck(LOW); }

void octetSortie(byte o) {
  for (byte m = 0x80; m; m >>= 1) bitSortie(o & m);
}

byte octetEntree() {
  byte o = 0;
  pinMode(DA, INPUT_PULLUP);
  delayMicroseconds(ATTENTE_US);
  for (byte i = 0; i < 8; i++) {
    ck(HIGH);
    o = (o << 1) | (digitalRead(DA) ? 1 : 0);
    ck(LOW);
  }
  return o;
}

void hex2(byte o);

// Une trame : bit de direction, n octets envoyés, puis un octet lu si lire = true
byte trame(bool dir, const byte *o, byte n, bool lire) {
  byte r = 0;
  noInterrupts();              // CK haut plus de 120 us = reset
  debut();
  bitSortie(dir);
  for (byte i = 0; i < n; i++) octetSortie(o[i]);
  if (lire) r = octetEntree();
  fin();
  interrupts();
  return r;
}

void ordre(byte a, byte b, byte c) { byte t[] = {a, b, c}; trame(0, t, 3, false); }
void debug(byte a, byte b)         { byte t[] = {a, b};    trame(1, t, 2, false); }

bool lireId(bool montrer) {
  const byte attendu[3] = {0x01, 0x45, 0x8F};
  bool ok = true;
  if (montrer) Serial.print(F("ID :"));
  for (byte n = 0; n < 3; n++) {
    byte t[] = {0x00, n};
    ordre(0xA3, 0x00, 0x00);
    byte o = trame(1, t, 2, true);
    if (o != attendu[n]) ok = false;
    if (montrer) { Serial.print(' '); hex2(o); }
  }
  if (montrer) Serial.println(ok ? F("  -> GPM8F3133D") : F("  -> inattendu"));
  return ok;
}

bool reveiller(bool montrer) {
  pinMode(CK, OUTPUT); pinMode(DA, OUTPUT);
  digitalWrite(DA, HIGH);
  digitalWrite(CK, HIGH); delay(5);
  digitalWrite(CK, LOW);  delay(10);
  ordre(0xA7, 0xA5, 0x5A);
  return lireId(montrer);
}

bool entrer(bool montrer) {   // séquence du paragraphe 5.1, telle quelle
  if (!reveiller(montrer)) return false;
  const byte statut = 0x31;
  delay(200);
  debug(0x3C, 0xA5);
  debug(0x36, 0x01); debug(0x36, 0x15); debug(0x36, 0x06);
  for (byte i = 0; i < 3; i++) trame(1, &statut, 1, true);
  delay(20);
  debug(0x36, 0x04);
  for (byte i = 0; i < 3; i++) { debug(0x36, 0x1F); debug(0x36, 0x00); }
  debug(0x36, 0x0C);
  debug(0x33, 0xA5);
  ordre(0xA7, 0xA5, 0x5A);
  return lireId(montrer);
}
bool reentrer() { return entrer(false); }

void quitter() { pinMode(DA, INPUT); pinMode(CK, INPUT); }

void lireBloc(byte haut, byte *dest, unsigned int depart, byte nb) {
  // lit nb octets à l'adresse haut:depart
  const byte zero = 0;
  byte t[] = {haut, (byte)depart};
  ordre(0xA0, 0x00, 0x00);
  dest[0] = trame(1, t, 2, true);
  for (byte i = 1; i < nb; i++) dest[i] = trame(1, &zero, 0, true);
  trame(0, &zero, 1, false);
}


void hex2(byte o) { if (o < 16) Serial.print('0'); Serial.print(o, HEX); }

// ---- Facons d'ecrire ----
const byte NB_VARIANTES = 13;
void nomVariante(byte v) {
  switch (v) {
    case 0: Serial.print(F("0 reference          ")); break;
    case 1: Serial.print(F("1 attente courte     ")); break;
    case 2: Serial.print(F("2 attente longue     ")); break;
    case 3: Serial.print(F("3 bus rapide         ")); break;
    case 4: Serial.print(F("4 deux octets/trame  ")); break;
    case 5: Serial.print(F("5 bloc en une trame  ")); break;
    case 6: Serial.print(F("6 adresse a part     ")); break;
    case 7: Serial.print(F("7 pause avant STOP   ")); break;
    case 8: Serial.print(F("8 CK haut au repos   ")); break;
    case 9: Serial.print(F("9 une adresse/octet  ")); break;
    case 10: Serial.print(F("10 flux continu      ")); break;
    case 11: Serial.print(F("11 flux, 2 directions")); break;
    case 12: Serial.print(F("12 flux, dir par oct.")); break;
  }
}

// Un START, A0 00 00, adresse, tous les octets a la suite, un seul STOP.
void ecrireFlux(unsigned int base, unsigned int n, byte v, Source src) {
  noInterrupts();
  debut();
  bitSortie(0);
  octetSortie(0xA0); octetSortie(0x00); octetSortie(0x00);
  if (v >= 11) bitSortie(0);
  octetSortie(base >> 8); octetSortie(base & 0xFF);
  for (unsigned int i = 0; i < n; i++) {
    if (v == 12 && i) bitSortie(0);
    octetSortie(src(base + i));        // environ 150 us par octet
  }
  fin();
  interrupts();
  delay(2);
}

// Ecrit n octets a partir de base (dans un meme bloc de 256).
void ecrire(unsigned int base, unsigned int n, byte v, Source src) {
  if (v >= 10) { ecrireFlux(base, n, v, src); return; }
  unsigned int att = v == 1 ? 5 : v == 2 ? 1000 : 60;
  rapide = (v == 3);
  ordre(0xA0, 0x00, 0x00);
  unsigned int i = 0;
  bool ckHaut = false;
  while (i < n) {
    if (v == 9 && i) { trame(1, 0, 0, true); ordre(0xA0, 0x00, 0x00); }
    unsigned int paquet = v == 4 ? 2 : v == 5 ? n : 1;
    noInterrupts();
    if (ckHaut) da(LOW), ck(LOW);      // START direct, CK deja haut
    else debut();
    bitSortie(0);
    if (i == 0 || v == 9) {
      octetSortie((base + i) >> 8); octetSortie((base + i) & 0xFF);
      if (v == 6) { fin(); delayMicroseconds(60); debut(); bitSortie(0); }
    }
    for (unsigned int k = 0; k < paquet && i < n; k++) {
      octetSortie(src(base + i)); i++;
      if (v == 5) delayMicroseconds(60);
    }
    if (v == 7) delayMicroseconds(200);
    if (v == 8 && i < n) {             // STOP sans redescendre CK, 40 us max
      da(LOW); ck(HIGH); da(HIGH); delayMicroseconds(40);
      ckHaut = true;
      continue;                        // interruptions coupees : CK haut < 120 us
    }
    fin();
    interrupts();
    delayMicroseconds(att);
  }
  rapide = false;
  trame(1, 0, 0, true);                // lecture a vide : fin de bloc
}

byte motif(unsigned int a) { return (byte)(0x11 + (a & 0x0F) * 0x0D); }

// Essaie chaque variante dans sa propre zone vide. Renvoie la premiere exacte.
int8_t essayer() {
  byte l[32];
  int8_t bonne = -1;
  Serial.print(F("  attendu              "));
  for (byte i = 0; i < 16; i++) { hex2(motif(i)); Serial.print(' '); }
  Serial.println(F("puis FF"));
  for (byte v = 0; v < NB_VARIANTES; v++) {
    if (!reentrer()) { Serial.println(F("  la puce ne repond plus")); return -1; }
    ecrire(0x1000 + v * 0x100u, 16, v, motif);
    if (!reentrer()) { Serial.println(F("  la puce ne repond plus")); return -1; }
    lireBloc(0x10 + v, l, 0, 32);
    bool ok = true;
    Serial.print(F("  ")); nomVariante(v);
    for (byte i = 0; i < 32; i++) {
      hex2(l[i]); Serial.print(' ');
      if (l[i] != (i < 16 ? motif(i) : 0xFF)) ok = false;
    }
    Serial.println(ok ? F("<- BON") : F(""));
    if (ok && (bonne < 0 || v == 10)) bonne = v;
  }
  // Un seul octet a une adresse impaire, puis a une adresse paire.
  if (!reentrer()) return -1;
  ecrire(0x2001, 1, 0, motif);
  ecrire(0x2008, 1, 0, motif);
  if (!reentrer()) return -1;
  lireBloc(0x20, l, 0, 16);
  Serial.print(F("  seuls en 1 et 8      "));
  for (byte i = 0; i < 16; i++) { hex2(l[i]); Serial.print(' '); }
  Serial.println();
  return bonne;
}

// Compare les 32 Ko a l'image (ou a FF). Renvoie le nombre d'ecarts.
unsigned int comparer(bool vide) {
  byte l[16];
  unsigned int ecarts = 0;
  for (unsigned int a = 0; a < 0x8000u; a += 16) {
    lireBloc(a >> 8, l, a & 0xFF, 16);
    for (byte i = 0; i < 16; i++) {
      byte v = vide ? 0xFF : image(a + i);
      if (l[i] == v) continue;
      if (vide && l[i] == image(a + i)) continue;   // 0x8C-0x8E : peut etre fixe en usine
      if (ecarts++ < 8) {
        Serial.print(F("  ecart en ")); hex2((a + i) >> 8); hex2((a + i) & 0xFF);
        Serial.print(F(" : lu ")); hex2(l[i]); Serial.print(F(", attendu ")); hex2(v);
        Serial.println();
      }
    }
  }
  return ecarts;
}

// Cherche le motif du firmware : 3 impulsions courtes puis une pause.
bool ecouter() {
  unsigned long d[18], avant = 0, t0 = millis();
  byte n = 0;
  bool etat = digitalRead(DA);
  while (n < 19 && millis() - t0 < 10000UL) {
    bool e = digitalRead(DA);
    if (e == etat) continue;
    etat = e;
    unsigned long m = micros();
    if (n) d[n - 1] = m - avant;
    avant = m; n++;
  }
  Serial.print(F("  changements vus : ")); Serial.println(n);
  if (n < 19) return false;
  unsigned long court = d[0];
  for (byte i = 1; i < 18; i++) if (d[i] < court) court = d[i];
  if (court < 500) return false;       // parasites
  int8_t premier = -1;
  for (byte i = 0; i < 18; i++) {
    bool longue = d[i] > 4 * court && d[i] < 6 * court;
    if (!longue && d[i] > 2 * court) return false;
    if (longue && premier < 0) premier = i;
    if (premier >= 0 && longue != ((i - premier) % 6 == 0)) return false;
  }
  return premier >= 0 && premier < 6;
}

void tester() {
  Serial.println(F("Demarrage du firmware, ecoute sur DA (10 s max)..."));
  pinMode(CK, OUTPUT); pinMode(DA, INPUT);
  digitalWrite(CK, HIGH); delay(5); digitalWrite(CK, LOW);
  delay(50);
  bool ok = ecouter();
  quitter();
  Serial.println(ok ? F("GAGNE : la puce 2 execute notre firmware.")
                    : F("Motif non detecte. Debrancher/rebrancher l'USB puis taper t."));
}

bool effacer() {
  Serial.println(F("Effacement..."));
  ordre(0xA2, 0x00, 0x00);
  delay(200);
  if (!reentrer()) { quitter(); Serial.println(F("ARRET : la puce ne repond plus apres l'effacement.")); return false; }
  if (comparer(true)) { quitter(); Serial.println(F("ARRET : la puce n'est pas vide. Rien n'a ete ecrit.")); return false; }
  return true;
}

void flasher() {
  if (!entrer(true)) { quitter(); Serial.println(F("Identifiant incorrect : RIEN n'a ete efface.")); return; }
  if (!effacer()) return;
  Serial.println(F("Puce vide. Essais d'ecriture :"));
  int8_t v = essayer();
  if (v < 0) { quitter(); Serial.println(F("FIN : aucune facon n'est exacte. Copier tout ce texte.")); return; }
  Serial.print(F("On garde la facon ")); Serial.println(v);
  if (!effacer()) return;
  Serial.println(F("Ecriture du firmware..."));
  ecrire(0x0000, 256, v, image);
  ecrire(0x0100, 256, v, image);
  if (!entrer(true)) { quitter(); Serial.println(F("ARRET : la puce ne repond plus apres l'ecriture.")); return; }
  Serial.println(F("Relecture des 32 Ko..."));
  unsigned int e = comparer(false);
  if (e) { quitter(); Serial.print(F("ECHEC, octets differents : ")); Serial.println(e); return; }
  Serial.println(F("ECRITURE VERIFIEE : 32768 octets identiques."));
  tester();
}

char ligne[12];
byte nl = 0;
unsigned long dernier = 0;

void setup() {
  pinMode(CK, INPUT);
  pinMode(DA, INPUT);
  Serial.begin(115200);
  Serial.println(F("PUCE 2 SEULEMENT (CK2/DA2). i = identifiant   ESSAI2 = essais puis flash   t = test"));
}

void loop() {
  bool finLigne = false;
  if (Serial.available()) {
    char c = Serial.read();
    dernier = millis();
    if (c == '\n' || c == '\r') finLigne = true;
    else if (nl < sizeof(ligne) - 1) ligne[nl++] = c;
  } else if (nl && millis() - dernier > 300) finLigne = true;
  if (!finLigne || !nl) return;
  ligne[nl] = 0; nl = 0;
  if (!strcmp(ligne, "i")) { reveiller(true); quitter(); }
  else if (!strcmp(ligne, "t")) tester();
  else if (!strcmp(ligne, "ESSAI2")) flasher();
  else Serial.println(F("Commande inconnue, rien fait."));
}