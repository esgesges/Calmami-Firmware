# AGENTS.md — CalmDevice firmware v4.4

Guida per chi (persona o agente AI) deve modificare il firmware. Lingua dell'interfaccia: italiano, **solo caratteri ASCII**
(i font GFX non hanno le lettere accentate: si scrive `e'`, `puo'`, `Luminosita'`).

## Cos'e'
Dispositivo per chi soffre d'ansia: misura battito e SpO2 con due MAX30102, guida esercizi di respirazione/rilassamento su un
display TFT verticale, scegliendo e adattando gli esercizi a come l'utente reagisce ("make it yours"). Non e' un dispositivo medico.

## Hardware (valori da non indovinare)
| Componente | Dettaglio |
|---|---|
| MCU | ESP32-S3 (WROOM), core Arduino ESP32 **3.x** (usa `ledcAttachChannel`) |
| Display | TFT 3.2" ST7789 240x320, SPI. CS=IO10, DC=IO9, RST=IO8, MOSI=IO11, SCLK=IO12. Retroilluminazione IO18 (via Q1, attivo alto, PWM 20 kHz) |
| Rotazione | `TFT_ROTATION = 2` (verticale ruotato di 180 gradi; usare 0 se capovolto) |
| Sensore 1 | MAX30102, `Wire` su SDA=IO7, SCL=IO6 |
| Sensore 2 | MAX30102, `Wire1` su SDA=IO15, SCL=IO16 |
| Fuel gauge | MAX17048 (I2C 0x36) su IO1 (SDA) / IO2 (SCL). **Non ha un bus proprio**: `Wire` viene spostato su IO1/IO2 per pochi ms e poi rimesso su IO7/IO6 (`aggiornaBatteria()`) |
| Caricabatteria | TP4056 (CHRG#/STDBY# pilotano solo LED, non sono collegati a GPIO: lo stato di carica si ricava dal MAX17048) |
| Alimentazione | TPS63020 buck-boost |
| Pulsante | IO3, pull-up esterno, premuto = LOW |
| Buzzer | IO21, passivo, PWM (risonanza ~4 kHz) |
| LED | verde 1 = IO13, verde 2 = IO14, blu = IO17 (attivi alti) |
| I2C | 100 kHz (nessun pull-up esterno sullo schema) |

PWM (LEDC): ch0,1 = LED verdi; ch2 = LED blu (1 kHz, 8 bit); ch4 = retroilluminazione (20 kHz, 10 bit); ch6 = buzzer (timer proprio, cambia frequenza).

## Mappa dei file (cartella `calm_device/`)
| File | Contenuto |
|---|---|
| `calm_device.ino` | Solo `setup()` e `loop()`. **Non aggiungere qui funzioni o tipi** (vedi sotto) |
| `types.h` | enum e struct condivisi (`Al`, `BtnEvent`, `Screen`, `Mode`, `Phase`, ...) |
| `theme.h` | temi scuro/chiaro (`T`, macro `COL_*`), colori delle modalita' e delle tecniche |
| `hardware.h` | pin, PWM, retroilluminazione, LED, buzzer con volume e coda di note non bloccante |
| `ppg.h` | elaborazione PPG: BPM (autocorrelazione), SpO2, qualita', finestra variabile |
| `sensors.h` | due MAX30102, regolazione LED, validazione dei risultati, MAX17048 e stato di carica |
| `adaptive.h` | motore "make it yours" (C++ puro, testato sul PC) |
| `techniques.h` | dati delle 10 tecniche (testi, fasi, passi) |
| `ble.h` | BLE: Heart Rate standard + servizio CalmDevice |
| `mascot.h` | mascotte: disegni e frasi |
| `bleota.h` | aggiornamento firmware via BLE, dall'app |
| `ui.h` | grafica, schermate, sessioni, impostazioni, comandi BLE |

### Regola importante: niente tipi/funzioni nel `.ino`
L'IDE Arduino genera in automatico i prototipi delle funzioni del `.ino` e li mette **prima della prima funzione**.
Un enum/struct definito dopo quel punto e usato in una firma produce errori come `'Al' has not been declared`.
Per questo i tipi stanno in `types.h` e la logica negli header.

## Interfaccia
Un solo pulsante: **pressione breve = avanti**, **pressione lunga (>= 0,8 s) = conferma / ferma**.

- **Menu principale** (4 modalita' + Impostazioni), dalla peggiore alla migliore:
  1. *Attacco di panico* — il programma sceglie da solo un esercizio (adattivo). **Se non si preme nulla, parte da solo dopo 3 s** (conto alla rovescia in basso). Succede una sola volta per accensione; qualsiasi pulsante o comando BLE lo annulla.
  2. *Attacco d'ansia* — il programma sceglie da solo un esercizio (adattivo).
  3. *Stress* — elenco dei 10 esercizi da scegliere (ritmo standard, non adattivo).
  4. *Battito* — misura live: indicatore BPM, SpO2 (indicativa), qualita' del segnale. Pressione lunga = esci.
  5. *Impostazioni* — luminosita' (15/30/50/75/100 %), volume buzzer (spento/basso/medio/alto), tema (scuro/chiaro), aggiorna firmware, azzera "make it yours" (richiede conferma con una seconda pressione lunga).
- Durante gli esercizi in alto a sinistra c'e' il BPM (cuore + valore). In alto a destra: fulmine (in carica), percentuale, batteria, punto BLE.
- Fine sessione completa -> riepilogo (BPM iniziale/finale, variazione). Pressione lunga durante una sessione = stop (torna al menu).

## "Make it yours" (`adaptive.h`)
Solo per *Attacco di panico* (contesto 0) e *Attacco d'ansia* (contesto 1).
- Candidati: panico {3, 5, 4}; ansia {4, 5, 1, 6, 2} (id tecniche, vedi `techniques.h`).
- Si prova prima ogni tecnica mai usata; poi scelta casuale pesata (softmax, T = 0,02) sul punteggio = frazione del BPM iniziale persa al minuto (media mobile esponenziale 0,4, valido solo con >= 60 s e BPM misurati a inizio e fine). L'ultima usata pesa x0,35; peso minimo 0,05 (nessuna tecnica viene mai esclusa).
- Ritmo (solo tecniche respiratorie 1-5): fattore 0,8..1,3 (passo 0,1), ricerca a scalata: se il recupero peggiora si inverte direzione.
- Fine sessione (controllata a fine ciclo): BPM filtrato <= obiettivo `min(max(0,8 x iniziale, 60), 95)` mantenuto 20 s dopo almeno 90 s; oppure tempo massimo (panico 8 min, ansia 6 min). Senza BPM validi: durata fissa (panico 3 min, ansia 4 min).
- Cronologia salvata in flash (`Preferences`, chiave `ad`, blob versionato; scartato se versione/dimensione non coincidono). **Nessuna domanda all'utente.**
- Test: `tests/test_adaptive.cpp` (`g++ -std=c++17 tests/test_adaptive.cpp && ./a.out`).

## Sensori (`ppg.h`, `sensors.h`)
- 50 campioni/s per sensore. Primo analisi dopo 3 s di segnale (`PPG_NMIN`), poi ogni 0,5 s (`PPG_PASSO`) con finestra crescente fino a 4 s (`PPG_N`).
- All'appoggio del dito (`ditoVeloce` false -> true) la misura riparte da zero e si scartano 0,4 s di campioni (`SALTA_CAMPIONI`): il gradino dal buio al segnale falsava l'analisi per secondi. Al distacco la misura sparisce subito.
- Un risultato e' mostrato dopo `COERENZA_K = 2` risultati concordi entro il 15 %; filtro di stazionarieta' (`PPG_STAZ_MAX`) contro i movimenti bruschi.
- Tempo al primo BPM (simulato): ~4,3 s (v3.1: ~9 s). Errore al primo valore: p95 ~2 BPM sul segnale pulito; il limite richiesto era 10 BPM. **Va verificato sul dito reale** (`PPG_DEBUG = true` in `sensors.h` stampa 2 righe/s).
- **SpO2**: curva non calibrata. Mostrare sempre come "indicativa", mai come valore diagnostico.
- Stato di carica: registro CRATE del MAX17048 (0x16, 0,208 %/h per LSB). In carica se >= +0,6 %/h (si spegne sotto +0,2). La latenza del registro va verificata sulla scheda reale.

## LED e buzzer
- Esercizi respiratori: blu = respiro che sale; verdi = espirazione (luminosita' = quanto manca).
- Battito: verdi = zona (< 100 BPM entrambi, 100-119 uno, oltre spenti).
- Buzzer (non bloccante, coda di 10 note, volume 0 = silenzio): click sui tasti, tick del conto alla rovescia, melodia di inizio/fine, tick morbido al cambio fase.

## Bluetooth (BLE)
Nome `CalmDevice`. Heart Rate standard `0x180D` / `0x2A37` (flag 0x06 = contatto, 0x04 = no contatto; BPM 0 = nessuna misura).
Servizio CalmDevice `7a1c0001-5b2e-4f6a-9c3d-2e8f1a4b6c01`:
- Stato `...0002` (read/notify): `[stato 0=idle/1=sessione, tecnica 0-10]`
- Comando `...0003` (write): `0x01 <id>` avvia tecnica (ritmo standard) · `0x02` stop · **`0x03 <m>` avvia l'esercizio adattivo (1 = panico, 2 = ansia)** · `0x10` modalita' aggiornamento (solo dal menu principale)
- Comando `0x20`: azzera la cronologia "make it yours".
- Eventi `...0004` (notify, v4.1): `0x01` fine sessione = `[01, tecnica, contesto(0 manuale/1 panico/2 ansia), motivo|0x80 se emergenza, durata u16 LE, bpm iniziale, bpm finale, spo2 media, eta' u16 LE (secondi da quando e' finita)]` (11 byte; le sessioni concluse senza telefono sono messe in coda in RAM, max 8, e inviate 3 s dopo la connessione) · `0x02` emergenza (ripetuta ogni secondo finche' e' consegnata) · `0x04 [bpm, spo2]` misura live a 1 Hz.
- Impostazioni `...0005` (read/write/notify): `[luminosita 0-4, volume 0-3, tema 0 chiaro/1 scuro, mascotte 0-5]`. Il quarto byte c'e' dalla v4.2; se l'app ne scrive solo 3 la mascotte resta invariata. Il tema scritto durante una sessione si applica al ritorno al menu.
- **Emergenza (v4.1)**: nell'esercizio "attacco di panico" (adattivo, contesto 0) 4 pressioni brevi del pulsante entro 4 s inviano l'evento `0x02`, suonano il buzzer e mostrano "EMERGENZA inviata" (o "Telefono scollegato!" se non c'e' connessione, riprovando ogni secondo). La posizione, l'SMS e la chiamata sono fatti dall'app, non dal firmware.
L'app Android (`com.calmami`) resta compatibile: nessun comando e' stato rimosso; EVENT e CONFIG sono opzionali per le app piu' vecchie.

## Come compilare
Arduino IDE, scheda *ESP32S3 Dev Module*, core ESP32 3.x. Librerie: Adafruit GFX, Adafruit ST7735 and ST7789 Library, Adafruit BusIO, SparkFun MAX3010x.
Impostare *Partition Scheme* con OTA e *Flash Size* uguale al modulo reale.

## Stato della verifica (leggere prima di fidarsi)
Verificato sul PC (compilazione con librerie finte, test, rendering delle schermate in `host_test/`): logica adattiva, pipeline sensori su segnali simulati, layout delle schermate, assenza di scritture fuori schermo.
**NON verificato su ESP32 reale**: compilazione con il vero core, prestazioni (fps), qualita' del segnale sul dito, registro CRATE, suoni, luminosita' dei LED, memoria RAM libera con BLE + canvas.

## Inversione colori del display
`TFT_INVERT` in `ui.h` (false). La libreria Adafruit ST7789 attiva l'inversione (INVON) in `init()`; su questo pannello il tema scuro appariva chiaro e viceversa. Se i colori risultano al negativo, cambiare questo valore, non i temi.

## Mascotte (v4.2, `mascot.h`)
Sostituisce l'orb. 6 personaggi (0 Nuvoletta, 1 Goccia, 2 Pesce palla, 3 Medusa, 4 Fiammella, 5 Fantasmino), se ne vede uno solo, scelto in Opzioni -> Mascotte o dall'app. NVS: chiave `masc`.
- Disegni via codice su griglia 120x120, antialias a 4 sotto-righe, parametri `b` respiro, `s` agitazione, `t` tempo. Nessuna bitmap: la flash e' quasi piena.
- Le versioni piccole (`mascotBox`) riusano il buffer del canvas: non disegnare altro nel canvas tra `mascotBox` e il suo push.
- Dove appare: accensione (`bootAnimation`, al posto del vecchio delay), menu, attesa del battito, esercizi (respiro, passi, conteggio), riepilogo. NON durante l'aggiornamento firmware.
- `sessionMood` non supera 0.6: negli esercizi la mascotte non ha mai la faccia spaventata. Non cambiarlo senza motivo.
- Frasi: ASCII, neutre nel genere, senza promesse. `host_test/harness3.cpp` controlla che entrino nei fumetti.
- Stesso ordine e stessi disegni nell'app (`Mascots.kt`): modificarli insieme.
- Confronti di tempo con `int32_t`, non `long` (sul PC `long` e' a 64 bit e i test mentirebbero).

## Aggiornamento via BLE (v4.3, `bleota.h`)
Dalla v4.4 e' l'unico aggiornamento senza cavo: il WiFi e' stato tolto per liberare memoria. Un errore in `bleota.h` costringe a usare l'USB: provarlo sempre prima di pubblicare.
- Servizio separato `7a1c0010-...`: CTRL `...0011`, DATA `...0012`, VER `...0013` (versione). Il servizio principale usa gia' 12 dei 15 handle riservati da `createService`: nuove caratteristiche li' sparirebbero senza errori.
- Protocollo in testa a `bleota.h`; lato app `FirmwareUpdater.kt`. `OTA_WINDOW` deve essere uguale nei due.
- **Conferma fisica obbligatoria** (tenere premuto): il BLE non e' associato, chiunque vicino puo' scrivere. Non toglierla.
- Le callback BLE copiano soltanto in un buffer circolare; flash, display e notifiche solo da `loop()`.
- Controlli: descrittore app, chip ESP32-S3, dimensione, SHA-256. La partizione si attiva solo dopo l'hash (`Update.end`).
- Rifiutato con batteria sotto il 20% (se non in carica) o durante un esercizio.
- Nessun ritorno automatico alla versione precedente se il nuovo firmware parte ma non funziona.
- Test: `host_test/harness4.cpp`.

## Battito mostrato (v4.4, `BpmStabile` in `sensors.h`)
- `rawBpm()` = valore grezzo; `combinedBpm()` = quello mostrato e inviato all'app, media degli ultimi 10 s. Il primo valore esce subito: la media non deve MAI ritardare il primo BPM (lo controlla `sens/test_sensor.cpp`).
- Letture oltre il 12% dalla media ignorate per 3 s (6 s oltre il 30%): poi la media riparte da li'. Se il segnale si perde con il dito appoggiato si tiene l'ultimo valore per 5 s.
- Negli esercizi il battito e' grande in alto (`bpmStrip`), in colore neutro anche se alto: un numero rosso agiterebbe chi sta male.

## Pubblicare una versione
1. Cambiare `FW_VERSION` in `calm_device.ino` (es. "4.5") e compilare con "Esporta binario compilato".
2. Provare l'aggiornamento via Bluetooth sul proprio dispositivo.
3. Su GitHub creare una release con tag `v4.5` (uguale a `FW_VERSION`), non pre-release, e allegare `calm_device.ino.bin` (non il merged).
L'app confronta il tag con la versione letta dal dispositivo: se non coincidono, propone l'aggiornamento all'infinito.
