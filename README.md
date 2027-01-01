# CalmDevice v5.8 — "Make it yours"

Dispositivo per aiutare chi soffre d'ansia a calmarsi: misura battito e SpO2, e guida esercizi di respirazione e rilassamento
scegliendo e adattando quelli che funzionano meglio per te. **Non e' un dispositivo medico.**

## Come si usa
Un solo pulsante: **breve = avanti**, **lungo = conferma/ferma**.

1. **Attacco di panico** — dopo 3 secondi senza toccare nulla ascolta il battito e, appena lo sente, inizia l'esercizio.
2. **Attacco d'ansia** — il dispositivo sceglie l'esercizio.
3. **Stress** — scegli tu uno dei 10 esercizi.
4. **Battito** — misura live (BPM, SpO2 indicativa, qualita' del segnale).
5. **I tuoi progressi** — quanto cala il battito, cosa ti aiuta di piu', ultime 30 sessioni.
6. **Opzioni** — battito a riposo, avvio automatico, promemoria, luminosita', volume del buzzer, tema chiaro/scuro, aggiornamento firmware, azzera "make it yours".

Appoggia il dito su uno dei due sensori: il primo battito compare dopo circa 4-5 secondi.
Durante gli esercizi il battito e' in alto a sinistra; a fine sessione vedi quanto e' cambiato.

## "Make it yours"
Panico e ansia imparano da come reagisce il tuo battito: provano prima tutti gli esercizi, poi scelgono piu' spesso quelli
che ti fanno calmare prima (senza mai escluderne nessuno) e regolano il ritmo del respiro. Niente domande: usa solo i sensori.
I dati restano nella memoria del dispositivo. Puoi cancellarli da Impostazioni.

## Aggiornare il firmware
Dall'app: Home o Impostazioni -> Firmware. Se c'e' una versione nuova su GitHub premi *Installa*; altrimenti *Scegli un file .bin* e seleziona `calm_device.ino.bin`. Poi tieni premuto il pulsante sul dispositivo per confermare. Il WiFi non serve piu'.

## Installazione (Arduino IDE)
- Scheda *ESP32S3 Dev Module*, core ESP32 **3.x**, Serial Monitor 115200.
- Librerie: Adafruit GFX, Adafruit ST7735 and ST7789, Adafruit BusIO, SparkFun MAX3010x.
- Partition Scheme con slot OTA; Flash Size = quella del modulo.
- Apri `calm_device/calm_device.ino` (gli altri file `.h` devono stare nella stessa cartella).

## Dati importanti (pin e componenti)
| | |
|---|---|
| Display ST7789 240x320 | CS 10, DC 9, RST 8, MOSI 11, SCLK 12, backlight 18 |
| MAX30102 #1 / #2 | I2C IO7/IO6 (`Wire`) / IO15/IO16 (`Wire1`) |
| MAX17048 | IO1/IO2 (condivide `Wire`, spostato per pochi ms) |
| Pulsante / Buzzer | IO3 (pull-up esterno) / IO21 |
| LED verde 1, 2, blu | IO13, IO14, IO17 |

Dettagli tecnici, protocollo BLE (incluso il nuovo comando `0x03` per avviare l'esercizio adattivo) e regole di modifica: vedi `AGENTS.md`.

## Limiti da conoscere
- La SpO2 e' **indicativa**: la curva non e' calibrata. Non usarla per decisioni mediche.
- Il tempo di misura e la precisione sono stati verificati su segnali simulati: controlla sul dito reale (`PPG_DEBUG` in `sensors.h`).
- Lo stato di carica dipende dal registro del MAX17048: se l'icona non segue la ricarica, regola le soglie in `sensors.h`.

## Test sul PC
Cartella `host_test/`: test del motore adattivo, simulazione del tempo al primo battito e rendering delle schermate (vedi `host_test/LEGGIMI.txt`).


## Novita' v4.1 (con la nuova app)
- Emergenza: 4 pressioni del pulsante durante l'esercizio "attacco di panico" avvisano l'app, che invia la posizione al contatto e lo chiama.
- Eventi (sessioni, misure BPM/SpO2) e impostazioni (luminosita', volume buzzer, tema) via BLE; comando `0x20` per azzerare "make it yours".
- Il primo flash della v4.1 si fa come sempre (USB o OTA della versione precedente). Non provato su un ESP32 reale.

## Novita' v4.2: mascotte
Scegli il personaggio in Opzioni -> Mascotte (premi per cambiare, tieni premuto per confermare) o dall'app. Saluta all'accensione, parla nel menu, tiene compagnia mentre il sensore misura e respira con te negli esercizi.

## Novita' v4.3: aggiornamento via Bluetooth
Nell'app: Impostazioni -> Aggiorna via Bluetooth, scegli `calm_device.ino.bin`, poi tieni premuto il pulsante sul dispositivo per confermare.

## Novita' v4.4
- Battito piu' stabile (media degli ultimi 10 secondi) senza rallentare la prima misura.
- Negli esercizi il battito e' grande, in alto; la mascotte resta al centro.
- Simbolo Bluetooth in alto a destra, sbarrato se l'app non e' collegata.
- Aggiornamento solo via Bluetooth: tolto il WiFi, piu' memoria libera.

## Novita' v4.5: funziona anche senza app
- Configurazione guidata alla prima accensione, con misura del battito a riposo (1 minuto). Si ripete da Opzioni -> Rifai la guida.
- Attacco di panico: l'esercizio aspetta il primo battito. Se il battito non arriva parte comunque dopo 20 s (35 s con il dito appoggiato); premi per iniziare subito.
- I tuoi progressi, promemoria (1, 2 o 3 ore), avvio automatico disattivabile, schermo attenuato quando non lo usi.
- 4 pressioni senza telefono: messaggio di aiuto per chi ti e' vicino.

## Novita' v4.6
- Due secondi per prepararsi prima di ogni esercizio. L'attacco di panico parte subito, come prima.
- La guida iniziale presenta anche "make it yours".

## Novita' v5.0
- Durante gli esercizi vedi l'istruzione successiva e quanti secondi dura, al posto delle frasi motivazionali.
- Pausa tra un'istruzione e l'altra: 1 secondo nel respiro, 2 secondi negli esercizi guidati. Nessuna pausa nell'attacco di panico.
- Luminosita' con una schermata tutta sua: premi per +5%, tieni premuto per farla salire e scendere, lascia per salvare.
- Schermo attenuato: la prima pressione lo riaccende soltanto. La luce sale in modo graduale ma veloce.

## Novita' v5.1
- Negli esercizi l'ossigenazione (SpO2, indicativa) e' in alto a destra, accanto al battito.
- Lo schermo si attenua dopo 30 secondi senza pressioni, non solo nel menu principale. Durante esercizi e misure resta acceso.

## Novita' v5.2
- Interfaccia piu' fluida: le schermate cambiano in dissolvenza, gli elenchi scorrono, i testi appaiono gradualmente. L'attacco di panico parte senza attese, come prima.
- Mentre tieni premuto, una linea in alto mostra quanto manca.
- Testi rivisti: piu' semplici, piu' gentili e adatti a chiunque.

## Novita' v5.3
- Tre mascotte nuove: Ranocchio, Germoglio (fiorisce man mano che ti calmi) e Gattino. Non ci sono piu' Nuvoletta, Goccia e Medusa: chi le usava trova il Ranocchio.
- A riposo lo schermo diventa molto piu' scuro di prima.

## Novita' v5.4
- Nuova mascotte: lo Squalo.

## Novita' v5.5
- Mascotte piu' fluide: espressioni, occhi e bocca cambiano gradualmente, code, pinne e foglie seguono il corpo con morbidezza e nel menu ci sono piu' fotogrammi al secondo.

## Novita' v5.6
- Cinque mascotte nuove: Panda, Stella, Luna, Koala e Tartaruga. Ora sono 12.

## Novita' v5.7
- Mascotte ridisegnate: sagome curve e continue, occhi piu' espressivi, ombre leggere. La Luna ha un berretto da notte.

## Novita' v5.8
- Stile pixel: tutte le mascotte anche a quadretti. Si sceglie in Opzioni -> Stile mascotte o dall'app (1.5).
