<p align="right"><a href="README.md">English</a> · <b>Italiano</b></p>

<p align="center"><img src="images/hero.png" alt="IU2VTM firmware, Quansheng UV-K5 V1" width="100%"></p>

# IU2VTM · Quansheng UV-K5 V1

**Messaggi di testo via radio**, uno **spettro che scorre le memorie** e uno **schermo che si legge con la radio in mano, senza avvicinarla**, insieme a radio FM, VOX e cifratura nei 60 KB della prima UV-K5.

Dialoga con il firmware gemello per la [UV-K1 / UV-K5 V3](https://github.com/FabioGandini/iu2vtm-quansheng-k1-messenger-double-spectrum): stesse schermate, stessi tasti, stessi messaggi.

**[⬇ Scarica](https://github.com/FabioGandini/uv-k5-iu2vtm/releases/latest/download/iu2vtm-k5v1-display.packed.bin)** · [Caratteristiche](#caratteristiche) · [Schermate](#schermate) · [Messenger](#messenger) · [Spettro](#spettro) · [Installazione](#installazione)

> [!WARNING]
> Firmware sperimentale: lo usi a tuo rischio. Prima di cominciare salva calibrazione e configurazione della radio. Gran parte delle verifiche è fatta in un simulatore, non su molte radio diverse.

## Caratteristiche

### Si legge a colpo d'occhio

- **Due VFO sempre sullo schermo**, ognuno con numero di canale, nome, frequenza, modulazione, potenza, shift e larghezza di banda. Nulla è nascosto per far posto ai caratteri grandi.
- **Il VFO che riceve diventa bianco su nero**: vedi subito quale dei due sta parlando.
- **S-meter a quadrati**, pieni e vuoti, con uno stacco dopo S9, più il valore in dBm.
- **Un segno sull'ultimo VFO ricevuto**: sai dove rispondere anche quando il corrispondente ha finito.
- In trasmissione la stessa barra mostra il **livello del microfono**.

### Messaggi di testo, senza rete

- **Messenger da radio a radio** in AFSK 1200, con conferma di consegna e il tuo nominativo davanti a ogni messaggio.
- **Ping**: chiede chi è a portata; ogni radio risponde al suo turno con nominativo, dBm e una stima della distanza.
- **Cifratura ChaCha20 a 256 bit**, per i servizi in cui è ammessa.
- Ascolta in sottofondo: un suono e una busta in alto avvisano che è arrivato un messaggio.

### Trovare chi trasmette

- **Spettro sulla banda e sulle memorie.** Sulle memorie è uno scanner molto veloce: si ferma sul canale attivo e ne mostra il nome, con la sua modulazione e la sua larghezza di banda.
- **15 liste di scansione**: ripetitori, simplex, nautici, aerei… Accendi solo quelle che servono.
- **Dallo spettro al VFO** con il `PTT`: il segnale trovato è pronto per rispondere.
- **Ricerca di frequenza e tono** su `F`+`4`, e scansione normale tra due frequenze.
- Il **guadagno in ricezione** scelto nello spettro resta anche quando esci.

### Per l'uso di tutti i giorni

- Ricezione in **FM, AM e USB**; CTCSS e DCS; tre livelli di potenza.
- **Radio FM** con le memorie delle stazioni.
- **VOX** con sensibilità e ritardo, tono a **1750 Hz**, **allarme** (solo sulla radio o anche in aria), **password all'accensione**.
- **Offset in ricezione** (`RxOffs`) per leggere la frequenza giusta con un upconverter.
- **Tasti laterali**: scegli tu cosa fanno, con pressione breve e lunga.

### Il tasto `F`

| Tasti | Funzione | Tasti | Funzione |
|:--|:--|:--|:--|
| `F` `0` | radio FM | `F` `6` | potenza |
| `F` `1` | copia il canale nel VFO | `F` `7` | lista del canale |
| `F` `2` | altro VFO | **`F` `8`** | **spettro** |
| `F` `3` | VFO o memorie | `F` `9` | canale preferito (`1 Call`) |
| `F` `4` | ricerca di frequenza e tono | `MENU` premuto a lungo | **messenger** |

## Schermate

Prese dal firmware stesso, con le proporzioni del display vero (i suoi punti sono più alti che larghi).

<table>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-idle.png" width="270" alt="In attesa"><br><b>In attesa</b><br>Canale, nome e frequenza dei due VFO</td>
<td align="center" valign="top" width="33%"><img src="images/screen-rxA.png" width="270" alt="Riceve su A"><br><b>Riceve su A</b><br>Bianco su nero, S-meter e dBm al centro</td>
<td align="center" valign="top" width="33%"><img src="images/screen-rxB.png" width="270" alt="Riceve su B"><br><b>Riceve su B</b><br>Il tratto sotto il 2: il PTT risponderebbe lì</td>
</tr>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-after.png" width="270" alt="B ha appena finito"><br><b>B ha appena finito</b><br>Il segno <code>&gt;</code> indica l'ultimo VFO ricevuto</td>
<td align="center" valign="top" width="33%"><img src="images/screen-tx.png" width="270" alt="Trasmette"><br><b>Trasmette</b><br>Frequenza di TX e livello del microfono</td>
<td align="center" valign="top" width="33%"><img src="images/screen-vfo.png" width="270" alt="Modo VFO"><br><b>Modo VFO</b><br>Cifre grandi</td>
</tr>
</table>

### Leggere lo schermo

<p align="center"><img src="images/display-map.png" width="720" alt="Mappa dello schermo"></p>

| N. | Significato |
|:--|:--|
| 1 | Canale, nel **riquadro nero**: VFO principale. `F6` = modo VFO, banda 6 |
| 2 | Modulazione (`CT` / `DC` se c'è un tono), potenza, verso dello shift. Potenza: `L`, `M`, `H` |
| 3 | Squelch e passo del VFO principale. In ricezione al loro posto c'è l'S-meter |
| 4 | L'altro VFO |
| 5 | Nome del canale; alla sua destra la lista di scansione, se c'è |
| 6 | Frequenza |
| 7 | Larghezza di banda |
| 8 | CTCSS o DCS del VFO principale |
| 9 | Batteria e stato |

## Messenger

<p align="center"><img src="images/k1-k5-link.png" width="100%" alt="UV-K1 ⇄ UV-K5 V1"></p>

Testi brevi tra radio sulla stessa frequenza, senza alcuna rete: AFSK 1200 baud. Li ricevono tutte le radio a portata con `MsgRX` attivo.

<table>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-write.png" width="270" alt="Scrivi"><br><b>Scrivi</b><br>Lettere come sui vecchi cellulari</td>
<td align="center" valign="top" width="33%"><img src="images/screen-chat.png" width="270" alt="Leggi"><br><b>Leggi</b><br><code>&lt;</code> ricevuto · <code>&gt;</code> inviato · <code>+</code> consegnato</td>
<td align="center" valign="top" width="33%"><img src="images/screen-ping.png" width="270" alt="Ping"><br><b>Ping</b><br>Chi risponde, distanza stimata, dBm</td>
</tr>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-call.png" width="270" alt="Il tuo nominativo"><br><b>Il tuo nominativo</b><br>Tieni premuto <code>GIÙ</code>, scrivi, <code>MENU</code></td>
<td align="center" valign="top" width="33%"><img src="images/screen-icon.png" width="270" alt="Messaggio da leggere"><br><b>Messaggio da leggere</b><br>La busta in alto, finché non apri il messenger</td>
</tr>
</table>

| Tasto | Nel messenger |
|:--|:--|
| `0`–`9` | scrivi |
| `*` | maiuscole → minuscole → numeri |
| `F` | cancella un carattere; tenuto premuto: cancella tutto |
| `MENU` | invia |
| `SU` / `GIÙ` | scorri i messaggi; `SU` con la riga vuota richiama l'ultimo inviato |
| `SU` tenuto premuto | ping |
| `GIÙ` tenuto premuto | scrivi il tuo nominativo, che resta salvato |
| `EXIT` | esci; mentre scrivi il nominativo: annulla |

- **Per aprirlo:** tieni premuto `MENU` dalla schermata principale.
- **Menu:** `MsgRX` ricevi, `MsgACK` manda la conferma di consegna, `MsgEnc` cifra.
- **Lunghezza:** 29 caratteri, compreso il nominativo, che viene messo da solo davanti a ogni messaggio. Restano in memoria gli ultimi 8.
- **Ping senza collisioni:** un numero in fondo al nominativo (`IU*ABC01`, `IU*ABC02`…) dà a ogni radio il suo turno per rispondere.
- **La distanza è solo una stima** ricavata dal segnale: antenne, case e colline la cambiano molto.

> [!IMPORTANT]
> Sulle bande radioamatoriali la cifratura in genere non è ammessa: lì tieni `MsgEnc` spento. Trasmetti solo dove la tua licenza lo consente.

## Spettro

`F`+`8`. Dal modo VFO mostra un pezzo di banda; da un canale scorre **le tue memorie** e mostra il nome di quella attiva.

<table><tr>
<td align="center" width="50%"><img src="images/screen-spec.png" width="380" alt="Banda"><br><b>Banda</b></td>
<td align="center" width="50%"><img src="images/screen-specch.png" width="380" alt="Memorie"><br><b>Memorie</b></td>
</tr></table>

| Tasto | Nello spettro |
|:--|:--|
| `PTT` | esci portando nel VFO il segnale trovato |
| `MENU` | fermati sul picco, sintonia fine |
| `SU` / `GIÙ` | spostati nella banda |
| `1` / `7` | passo |
| `3` / `9` | scala dei livelli |
| `*` / `F` | soglia |
| `4` | banda: quanti passi. Memorie: lista di scansione |
| `5` | banda: scrivi una frequenza. Memorie: una sola lista |
| `0` / `6` | modulazione / larghezza di banda |
| Tasto laterale 1 | ignora quel segnale |
| `EXIT` | esci |

Per le liste dopo la 9: `0` = 10, `*` = 11, `F` = 12, `MENU` = 13, `SU` = 14, `GIÙ` = 15.

## Installazione

| File | Schermo |
|:--|:--|
| [`iu2vtm-k5v1-display.packed.bin`](https://github.com/FabioGandini/uv-k5-iu2vtm/releases/latest/download/iu2vtm-k5v1-display.packed.bin) | **nuovo, caratteri grandi** |
| [`iu2vtm-k5v1-classic-display.packed.bin`](https://github.com/FabioGandini/uv-k5-iu2vtm/releases/latest/download/iu2vtm-k5v1-classic-display.packed.bin) | quello precedente, con le stesse funzioni |

Tutte le versioni sono nelle [Releases](https://github.com/FabioGandini/uv-k5-iu2vtm/releases).

1. Salva calibrazione e configurazione della radio.
2. Spegni la radio, tieni premuto `PTT` e accendila: è in modalità aggiornamento.
3. Scrivi il file `.packed.bin` con il solito programma di aggiornamento della UV-K5.
4. Tieni premuto `MENU` per aprire il messenger, poi `GIÙ` per scrivere il tuo nominativo.

**CHIRP:** usa [il driver di questo firmware](https://github.com/FabioGandini/uv-k5-iu2vtm/tree/main/chirp) (*File → Load Module*), ancora sperimentale. Gli altri driver scrivono la potenza in modo diverso: la radio trasmetterebbe al livello sbagliato.

> [!NOTE]
> Solo per la **UV-K5 V1** (processore DP32G030). Per UV-K1 e UV-K5 V3 c'è [l'altro firmware](https://github.com/FabioGandini/iu2vtm-quansheng-k1-messenger-double-spectrum).

## Codice sorgente

| Ramo | Contenuto |
|:--|:--|
| [`main`](https://github.com/FabioGandini/uv-k5-iu2vtm/tree/main) | il firmware di questa pagina |
| [`k5-slim-funzioni`](https://github.com/FabioGandini/uv-k5-iu2vtm/tree/k5-slim-funzioni) | lo stesso con lo schermo precedente |

Per compilarlo: `make`, con arm-none-eabi-gcc. La pagina precedente è [qui](README.previous.md).

## Ringraziamenti

Questo lavoro poggia su quello di altri: [ntoivola](https://github.com/ntoivola) (15 liste e base NUNU), [DualTachyon](https://github.com/DualTachyon/uv-k5-firmware) (primo firmware libero), [OneOfEleven](https://github.com/OneOfEleven), [egzumer](https://github.com/egzumer/uv-k5-firmware-custom), [fagci](https://github.com/fagci) (spettro), [joaquimorg](https://github.com/joaquimorg) e [kamilsss655](https://github.com/kamilsss655/uv-k5-firmware-custom) (messenger, cifratura, spettro delle memorie).

Un grazie particolare a **[Gogu-Qs / GOGUFW](https://github.com/Gogu-Qs/GOGUFW-UV-K1-Messenger)**: il modo in cui il messenger ascolta in sottofondo e aspetta il canale libero si è ispirato al suo lavoro sulla UV-K1, e il suo Messenger e il *Range Check* tra più radio, pubblicati prima, sono stati un riferimento per il ping, arrivato in questo firmware dal gemello per UV-K1.

Licenza: [Apache 2.0](LICENSE). Il codice di questo fork è scritto con l'aiuto di Claude (Anthropic).

73 de **IU2VTM**
