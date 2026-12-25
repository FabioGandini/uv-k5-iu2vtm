<p align="right"><b>English</b> · <a href="README.it.md">Italiano</a></p>

<p align="center"><img src="images/hero.png" alt="IU2VTM firmware, Quansheng UV-K5 V1" width="100%"></p>

# IU2VTM · Quansheng UV-K5 V1

**Text messages over the air**, a **spectrum that scans the memories** and a **display you can read at arm's length**, together with FM broadcast radio, VOX and encryption in the 60 KB of the first UV-K5.

It talks to its twin for the [UV-K1 / UV-K5 V3](https://github.com/FabioGandini/iu2vtm-quansheng-k1-messenger-double-spectrum): same screens, same keys, same messages.

**[⬇ Download](https://github.com/FabioGandini/uv-k5-iu2vtm/releases/latest/download/iu2vtm-k5v1-display.packed.bin)** · [Features](#features) · [Screens](#screens) · [Messenger](#messenger) · [Spectrum](#spectrum) · [Install](#install)

> [!WARNING]
> Experimental firmware, use it at your own risk. Save the calibration and the configuration of the radio before you start. Most checks were made in a simulator, not on many different radios.

## Features

### Read it at a glance

- **Two VFOs always on the display**, each with channel number, name, frequency, modulation, power, offset and bandwidth. Nothing is hidden to make room for the large characters.
- **The VFO that receives turns white on black**: you see at once which of the two is talking.
- **S-meter in boxes**, full and empty, with a space after S9, plus the value in dBm.
- **A mark on the last VFO received**, so you know where to answer even after the station has finished.
- On transmission the same bar shows the **microphone level**.

### Text messages, without a network

- **Messenger from radio to radio** in AFSK 1200, with delivery receipt and your callsign put before each message.
- **Ping**: it asks who is in range; each radio answers in its turn with callsign, dBm and an estimate of the distance.
- **ChaCha20 encryption, 256 bit**, for the services where it is allowed.
- It listens in the background: a tone and an envelope at the top tell you that a message has arrived.

### Find who is on the air

- **Spectrum on the band and on the memories.** On the memories it is a very fast scanner: it stops on the active channel, with its name, modulation and bandwidth.
- **15 scan lists**: repeaters, simplex, marine, airband… Turn on only those you need.
- **From the spectrum to the VFO** with the `PTT`: the signal you found is ready to be answered.
- **Frequency and tone finder** on `F`+`4`, and normal scan between two frequencies.
- **RX gain** set in the spectrum also stays when you leave it.

### For everyday use

- **FM, AM and USB** reception; CTCSS and DCS; three power levels.
- **FM broadcast radio** with the station memories.
- **VOX** with sensitivity and delay, **1750 Hz** tone, **alarm** (only on the radio or also on the air), **power-on password**.
- **RX offset** (`RxOffs`) to read the right frequency with an upconverter.
- **Side keys**: you choose what they do, with a short and a long press.

### The `F` key

| Keys | Function | Keys | Function |
|:--|:--|:--|:--|
| `F` `0` | FM broadcast radio | `F` `6` | power |
| `F` `1` | copy the channel to the VFO | `F` `7` | scan list of the channel |
| `F` `2` | other VFO | **`F` `8`** | **spectrum** |
| `F` `3` | VFO or memories | `F` `9` | favourite channel (`1 Call`) |
| `F` `4` | frequency and tone finder | `MENU` held | **messenger** |

## Screens

Captured from the firmware itself, with the proportions of the real LCD (its dots are taller than wide).

<table>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-idle.png" width="270" alt="Waiting"><br><b>Waiting</b><br>Channel, name, frequency of both VFOs</td>
<td align="center" valign="top" width="33%"><img src="images/screen-rxA.png" width="270" alt="Receiving on A"><br><b>Receiving on A</b><br>White on black, S-meter and dBm in the middle</td>
<td align="center" valign="top" width="33%"><img src="images/screen-rxB.png" width="270" alt="Receiving on B"><br><b>Receiving on B</b><br>The line under the 2: the PTT would answer there</td>
</tr>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-after.png" width="270" alt="B has just finished"><br><b>B has just finished</b><br>The <code>&gt;</code> marks the last VFO received</td>
<td align="center" valign="top" width="33%"><img src="images/screen-tx.png" width="270" alt="Transmitting"><br><b>Transmitting</b><br>TX frequency and microphone level</td>
<td align="center" valign="top" width="33%"><img src="images/screen-vfo.png" width="270" alt="VFO mode"><br><b>VFO mode</b><br>Big digits</td>
</tr>
</table>

### What is what on the display

<p align="center"><img src="images/display-map.png" width="720" alt="Map of the display"></p>

| No. | Meaning |
|:--|:--|
| 1 | Channel, in a **black box**: the main VFO. `F6` = VFO mode, band 6 |
| 2 | Modulation (`CT` / `DC` when there is a tone), power, offset direction. Power: `L`, `M`, `H` |
| 3 | Squelch and step of the main VFO. While receiving, here there is the S-meter |
| 4 | The other VFO |
| 5 | Channel name; on its right the scan list, if any |
| 6 | Frequency |
| 7 | Bandwidth |
| 8 | CTCSS or DCS of the main VFO |
| 9 | Battery and status |

## Messenger

<p align="center"><img src="images/k1-k5-link.png" width="100%" alt="UV-K1 ⇄ UV-K5 V1"></p>

Short texts between radios on the same frequency, without a network: AFSK 1200 baud. Received by all the radios in range that have `MsgRX` on.

<table>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-write.png" width="270" alt="Write"><br><b>Write</b><br>Letters as on an old mobile phone</td>
<td align="center" valign="top" width="33%"><img src="images/screen-chat.png" width="270" alt="Read"><br><b>Read</b><br><code>&lt;</code> received · <code>&gt;</code> sent · <code>+</code> delivered</td>
<td align="center" valign="top" width="33%"><img src="images/screen-ping.png" width="270" alt="Ping"><br><b>Ping</b><br>Who answers, estimated distance, dBm</td>
</tr>
<tr>
<td align="center" valign="top" width="33%"><img src="images/screen-call.png" width="270" alt="Your callsign"><br><b>Your callsign</b><br>Hold <code>DOWN</code>, write, <code>MENU</code></td>
<td align="center" valign="top" width="33%"><img src="images/screen-icon.png" width="270" alt="Message waiting"><br><b>Message waiting</b><br>The envelope at the top, until you open the messenger</td>
</tr>
</table>

| Key | In the messenger |
|:--|:--|
| `0`–`9` | write |
| `*` | capitals → small letters → numbers |
| `F` | delete a character; held: clear everything |
| `MENU` | send |
| `UP` / `DOWN` | scroll the messages; `UP` on an empty line brings back the last one you sent |
| `UP` held | ping |
| `DOWN` held | write your callsign, saved in the radio |
| `EXIT` | leave; while writing the callsign: cancel |

- **Open it:** hold `MENU` on the main screen.
- **Menu:** `MsgRX` receive, `MsgACK` send the delivery receipt, `MsgEnc` encrypt.
- **Length:** 29 characters, callsign included: it is put before each message on its own. The last 8 messages stay in memory.
- **Ping without collisions:** a number at the end of the callsign (`IU*ABC01`, `IU*ABC02`…) gives each radio its own turn to answer.
- **The distance is only an estimate** made from the signal level: antennas, buildings and hills change it a lot.

> [!IMPORTANT]
> Encryption is generally not allowed on the amateur bands: keep `MsgEnc` off there. Transmit only where your licence lets you.

## Spectrum

`F`+`8`. From VFO mode it shows a piece of band; from a channel it scans **your memories** and shows the name of the one that is active.

<table><tr>
<td align="center" width="50%"><img src="images/screen-spec.png" width="380" alt="Band"><br><b>Band</b></td>
<td align="center" width="50%"><img src="images/screen-specch.png" width="380" alt="Memories"><br><b>Memories</b></td>
</tr></table>

| Key | In the spectrum |
|:--|:--|
| `PTT` | leave and take the signal found to the VFO |
| `MENU` | stop on the peak, fine tuning |
| `UP` / `DOWN` | move along the band |
| `1` / `7` | step |
| `3` / `9` | scale of the levels |
| `*` / `F` | threshold |
| `4` | band: how many steps. Memories: scan list |
| `5` | band: type a frequency. Memories: only one list |
| `0` / `6` | modulation / bandwidth |
| Side key 1 | ignore that signal |
| `EXIT` | leave |

For the lists after the 9th: `0` = 10, `*` = 11, `F` = 12, `MENU` = 13, `UP` = 14, `DOWN` = 15.

## Install

| File | Display |
|:--|:--|
| [`iu2vtm-k5v1-display.packed.bin`](https://github.com/FabioGandini/uv-k5-iu2vtm/releases/latest/download/iu2vtm-k5v1-display.packed.bin) | **new, large characters** |
| [`iu2vtm-k5v1-classic-display.packed.bin`](https://github.com/FabioGandini/uv-k5-iu2vtm/releases/latest/download/iu2vtm-k5v1-classic-display.packed.bin) | the previous one, with the same functions |

All the versions are in the [Releases](https://github.com/FabioGandini/uv-k5-iu2vtm/releases).

1. Save calibration and configuration of the radio.
2. Switch the radio off, hold `PTT` and switch it on: it is in flash mode.
3. Write the `.packed.bin` file with the usual UV-K5 flashing program.
4. Hold `MENU` to open the messenger, then hold `DOWN` to write your callsign.

**CHIRP:** use [the driver of this firmware](https://github.com/FabioGandini/uv-k5-iu2vtm/tree/main/chirp) (*File → Load Module*), still experimental. Other drivers write the power in a different way: the radio would transmit at the wrong level.

> [!NOTE]
> For the **UV-K5 V1** (DP32G030 processor) only. For the UV-K1 and UV-K5 V3 there is [the other firmware](https://github.com/FabioGandini/iu2vtm-quansheng-k1-messenger-double-spectrum).

## Source code

| Branch | Content |
|:--|:--|
| [`main`](https://github.com/FabioGandini/uv-k5-iu2vtm/tree/main) | the firmware of this page |
| [`k5-slim-funzioni`](https://github.com/FabioGandini/uv-k5-iu2vtm/tree/k5-slim-funzioni) | the same with the previous display |

To build it: `make`, with arm-none-eabi-gcc. The previous page is [here](README.previous.md).

## Credits

This work stands on that of others: [ntoivola](https://github.com/ntoivola) (15 lists and the NUNU base), [DualTachyon](https://github.com/DualTachyon/uv-k5-firmware) (first open firmware), [OneOfEleven](https://github.com/OneOfEleven), [egzumer](https://github.com/egzumer/uv-k5-firmware-custom), [fagci](https://github.com/fagci) (spectrum), [joaquimorg](https://github.com/joaquimorg) and [kamilsss655](https://github.com/kamilsss655/uv-k5-firmware-custom) (messenger, encryption, memory spectrum).

Special thanks to **[Gogu-Qs / GOGUFW](https://github.com/Gogu-Qs/GOGUFW-UV-K1-Messenger)**: the way the messenger listens in the background and waits for a free channel was informed by his work on the UV-K1, and his Messenger and multi-radio *Range Check*, published earlier, were a reference for the ping, which came to this firmware from its UV-K1 twin.

Licence: [Apache 2.0](LICENSE). The code of this fork was written with the help of Claude (Anthropic).

73 de **IU2VTM**
