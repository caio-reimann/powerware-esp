# Powerware 9120 in Home Assistant, through an ESP32-H2

An Eaton/Powerware 9120 3000 VA (3 kVA) UPS, read over RS-232 by an ESP32-H2 and published to Home Assistant with ESPHome.

The ESP32-H2 has no Wi-Fi. The transport is Zigbee, as an end device. Home Assistant needs a Zigbee coordinator (the Home Assistant Zigbee integration, or another coordinator already attached to it) with joining allowed. The H2 has one radio: this setup does not use OpenThread.

The module on the board, marked on the shield in the bench photo, is **ESP32-H2-MINI-1**. That is the module on the ESP32-H2-DevKitM-1 development board. The USB that enumerated on this computer is the chip's native USB (`303a:1001`, descriptor revision `1.02`, port `/dev/ttyACM0`). That descriptor is also used by the ESP32-C5, C6, C61, and P4; the marking on the shield is what fixes the target as `esp32h2`.

## Parts

- Board with the Espressif ESP32-H2-MINI-1 module (DevKitM-1).
- MAX3232 RS-232-to-TTL module, board marking **HW-044**. Female DB-9 on the RS-232 side, 2.54 mm header `GND / TXD / RXD / VCC` on the TTL side, about 35 × 31 × 14 mm. Supply 3 V to 5 V. The charge-pump capacitors are already on the board. Do not solder a loose MAX3232 or add capacitors.
- Two male DB-9 solder-cup connectors and two short plastic hoods, from a kit of five connectors and five hoods. The other three sets stay spare.
- An Ethernet patch cable used as the serial cable. Four twisted pairs. Only the orange pair and the green pair are soldered (T568B colors). The blue and brown pairs are cut back.
- Four female-to-female jumper wires for the TTL header. Both the HW-044 and the DevKit have male pins.
- A 330 Ω resistor, for the LED.
- A 5 mm blue LED, water-clear lens, about 4000 mcd at 20 mA, viewing angle about 20°, forward voltage about 3.0 V to 3.2 V, body about 5 mm in diameter and 8.6 mm tall.
- A generic momentary pushbutton, normally open, two terminals. Not a latching switch.
- A USB supply for the H2, on the same native USB port that is already connected.
- A Zigbee coordinator in Home Assistant, within range of the H2 radio.

The MAX3232 accepts 3.0 V to 5.5 V. The ESP32-H2 is 3.3 V and does not tolerate 5 V on a GPIO. Power the module from the DevKit **3V3** pin. Do not use the DevKit 5V pin. A printable A4 copy of the assembly steps is [docs/assembly.pdf](docs/assembly.pdf).

## 9120 serial port

Source: *Powerware 9120 User's Guide, 700–3000 VA*, table *Communication Port Pin Assignment* (the 700 to 3000 VA guide; the 6000 VA guide changes pin 4). The documented connector is a female DB-9 on the rear panel. That guide does not describe an RJ connector for the serial port, and this repository does not invent an RJ pinout. The X-Slot is for an optional card (SNMP or relays). It is not the RS-232 port used here.

The UPS USB port and the DB-9 do not work at the same time, according to the same guide.

| Pin | Name in the guide | Function | Direction, from the UPS |
| --- | --- | --- | --- |
| 1 | Low Batt | low-battery contact | output |
| 2 | RxD | transmits to the external equipment | output |
| 3 | TxD | receives from the external equipment | input |
| 4 | — | no connection | — |
| 5 | GND | signal ground | — |
| 6 | — | no connection | — |
| 7 | — | no connection | — |
| 8 | AC Fail | utility-failure contact | output |
| 9 | Power Source | +8 V to +24 V | output |

Only pins 2, 3, and 5 go into the MAX3232. Pins 1 and 8 are relay contacts, not RS-232. Pin 9 is a +8 V to +24 V supply.

Pin 3 has a second function, written in the guide: an RS-232 low level for more than 0.4 s, while utility power is absent, turns the output off until utility returns (*Conditional Power Off*). The UART idles at mark. Turning the output off through the protocol is an explicit command, described under Actions, and does not happen because the pin sits idle. Before trusting the wiring, test with utility present and no critical load.

All of this is done on the external connector. Do not open the UPS.

## MAX3232 wiring

The TTL side of the HW-044, printed `GND`, `TXD`, `RXD`, `VCC` on the 2.54 mm header:

| Module pin | Connects to |
| --- | --- |
| VCC | 3V3 on the DevKitM-1 (header J1). Do not use the 5V pin. |
| GND | GND on the DevKit, and also DB-9 pin 5 on the UPS |
| RXD | DevKit GPIO10 (UART TX). TTL input of the module: it receives what the ESP sends. |
| TXD | DevKit GPIO11 (UART RX). TTL output of the module: it delivers what came from the UPS. |

GPIO10 and GPIO11 are on header J3 of the ESP32-H2-DevKitM-1, marked `10` and `11`. They were chosen because they are not boot pins (GPIO8, GPIO9, GPIO2, GPIO3, GPIO25), not the native USB (GPIO26 D− and GPIO27 D+), and not the console UART0 (GPIO24 TX and GPIO23 RX, wired to the USB-UART bridge on the other USB port).

The HW-044 brings RS-232 out on the female DB-9, so the rows below are the cable, not a loose header. A module that has only a header, and no DB-9, would be wired by signal direction instead:

| RS-232 side of the module | UPS DB-9 pin |
| --- | --- |
| RX, MAX3232 input (RIN) | 2 (UPS output) |
| TX, MAX3232 output (TOUT) | 3 (UPS input) |
| GND | 5 |

The HW-044 female DB-9 is wired as a DCE, the same way a serial port on a PC expects a modem: pin 2 is the RS-232 output (T1OUT), pin 3 is the RS-232 input (R1IN), pin 5 is ground. The 9120 female connector also transmits on pin 2 and receives on pin 3. A straight cable would tie the two transmitters together. This cable crosses 2 and 3 and leaves 5 straight:

- UPS pin 2 → module pin 3
- UPS pin 3 → module pin 2
- UPS pin 5 → module pin 5

On a T568B Ethernet patch cable, use two twisted pairs and cut the other two back under the jacket:

| Pair | Solid wire | White wire |
| --- | --- | --- |
| Orange | module pin 2 and UPS pin 3 | pin 5 at both ends |
| Green | module pin 3 and UPS pin 2 | pin 5 at both ends |
| Blue, brown | not used | not used |

Both white wires land on pin 5 at each end, so pin 5 has two conductors. Pins 1, 4, 6, 7, 8, and 9 stay empty. Solder the cups, check continuity with the cable unplugged, then close a short plastic hood on each male. If the hood has a clamp, it bites the outer jacket, not the loose pairs.

The TTL names on the HW-044 are the module's names. `TXD` is the TTL output and goes to GPIO11. `RXD` is the TTL input and comes from GPIO10. If the silkscreen on the board in hand reads the other way, follow the chip direction (the ESP transmit pin into T1IN, R1OUT into the ESP receive pin) and swap only those two jumpers. Do not swap 3V3 and GND.

## Pairing button and LED

Both sit on the same J3 header, below the UART. GPIO12 and GPIO22 are also outside the boot pins, the native USB, and UART0. The board BOOT button stays for flashing only.

| Part | Connects to |
| --- | --- |
| One button terminal | GPIO12, silkscreen `12` |
| The other button terminal | any `G` pin |
| 330 Ω resistor and the LED anode (longer lead) | GPIO22, silkscreen `22` |
| LED cathode (shorter lead, flat on the package) | any `G` pin |

The pull-up is internal. The button counts only when it closes to ground. Holding it for 10 seconds straight clears the Zigbee pairing and reboots the H2, which looks again for a coordinator that is allowing joins. Releasing it before 10 seconds does nothing. A latching button would hold that line and is the wrong part.

The LED is on at a high level. It changes state every 0.5 s while the end device is not on a network. When pairing completes, it stays on without blinking. This blue LED is rated about 4000 mcd at 20 mA, with a forward voltage of about 3.0 V to 3.2 V. The GPIO is 3.3 V, so 330 Ω leaves well under 2 mA, which is enough for a 20° indicator and stays clear of the pin's limit. Do not omit the resistor. If the LED stays dark, try 220 Ω or 150 Ω, still in series. Do not tie the LED straight across GPIO22 and ground.

## Diagrams

On the bench board, viewed from the front with the module up and the USB sockets down, **3V3** is the first pin on the left. On the right column, just below RX, are **10** and **11** (UART), then **12** (button to ground) and **22** (LED with a resistor to ground). The shortest ground to the MAX3232 is the **G** at the top of that column. The button and the LED may use any other `G`. **5V** is the next-to-last pin on the left, above the bottom G, beside the UART connector: it stays unwired. The right connector, marked USB, is the native USB. The left one, marked UART, is the USB-UART bridge.

On the back, with the module label up, the image is mirrored: 3V3 on the right, and 10, 11, 12, and 22 on the left. The wiring drawing has the button and LED circuit along the bottom.

![DevKitM-1 wiring to the MAX3232, the button, the LED, and the DB-9](docs/ligacao.svg)

![Real DB-9 solder side with the cable wires marked](docs/cabo-real.png)

![Front view of the male pins, wide row on top](docs/cabo-frente.jpg)

![Where each Ethernet wire is soldered](docs/cabo-fios.svg)

![DB-9 cable assembly, pins 2 and 3 crossed](docs/cabo-db9.svg)

On the cable, the solder-cup view of the male matches the hole view of the 9120. Wide row up: left to right, 5, 4, 3, 2, 1. The pin face is the reverse of that: pins toward you, wide row up, left to right 1, 2, 3, 4, 5. Pins 2 and 3 cross between the two males. Pin 5 is straight. Pins 1, 4, 6, 7, 8, and 9 stay empty. The UPS transmits on pin 2 and receives on pin 3.

With the cable still unplugged, a continuity meter must find UPS pin 2 to module pin 3, UPS pin 3 to module pin 2, and pin 5 to pin 5. Pin 2 must not conduct to pin 2. Pin 9 must be isolated from 2, 3, and 5 on both ends. The same for pins 1 and 8. Then the cable goes into the UPS with utility present and no critical load.

## Flash the firmware

These steps are for Debian, Ubuntu, and other apt-based distributions. The native USB of the H2 is the Espressif device `303a:1001`. It shows up as `/dev/ttyACM0`. Do not use the other USB socket on the DevKit: that one is the USB-UART bridge on GPIO23/GPIO24.

There is no secret to fill in. `secrets.yaml.example` only records that. Pairing does not use a Thread dataset, a Zigbee network key in the YAML, or an ESPHome API key.

### Linux packages

```bash
sudo apt update
sudo apt install python3 python3-venv python3-pip git
```

That is enough. ESPHome downloads its own ESP-IDF toolchain on the first compile. No extra serial-port package is required. The kernel creates `/dev/ttyACM0` when the native USB enumerates.

### ESPHome

ESPHome 2026.11 or newer. The Zigbee component in this project uses the ESP-IDF that version ships. Do not pin an older version in `esp32.framework.version`.

From the project directory:

```bash
cd ~/projects/powerware-esp
python3 -m venv .venv
.venv/bin/pip install -U pip
.venv/bin/pip install "esphome>=2026.11.0"
```

`.venv/`, `.esphome/`, and `secrets.yaml` stay out of Git.

### Permission on the serial port

`/dev/ttyACM0` is owned by `root:dialout` and is mode `crw-rw----`. A user who is not in `dialout` gets this ESPHome error:

```text
ERROR You do not have read or write permission on the selected serial port.
```

Opening the port from Python fails the same way: `PermissionError: [Errno 13] Permission denied: '/dev/ttyACM0'`.

Add your user to the group once:

```bash
sudo usermod -aG dialout "$USER"
```

The group file changes immediately. The login session does not. Log out and back in, or reboot, then check that `dialout` is in the current session:

```bash
id
ls -l /dev/ttyACM0
```

`id` must list `dialout`. If `/etc/group` already contains your user (`getent group dialout`) but `id` does not, this terminal was opened before the group was added.

To flash from that same terminal, without logging out:

```bash
sg dialout -c 'cd ~/projects/powerware-esp && .venv/bin/esphome run powerware-9120.yaml --device /dev/ttyACM0'
```

### Write the image

With `dialout` already active in the session:

```bash
cd ~/projects/powerware-esp
.venv/bin/esphome run powerware-9120.yaml --device /dev/ttyACM0
```

`run` compiles if needed, writes the image, and then prints the USB log until you press Ctrl+C. Confirm the port first if more than one adapter is plugged in:

```bash
lsusb -d 303a:1001
ls -l /dev/ttyACM0
```

If the write does not start, hold BOOT, tap RESET, and release BOOT.

Later writes use the same USB port. The H2 has no IP network, so there is no ESPHome OTA.

## Protocol

Eaton/Powerware XCP, the same family as the NUT `bcmxcp` driver. The 9120 is a known device for that driver.

| | |
| --- | --- |
| Framing | 8 data bits, no parity, 1 stop bit (8N1). No software handshake. |
| Baud | There is no single baud rate. The scan follows the NUT driver: 19200, 9600, 4800, 2400, 1200. The spec example is 19200 8N1. |
| Response time | Up to 2.5 s. The NUT header says 1 s is too short for the PW9120, and the spec allows the UPS up to 2 s before it starts answering. |

Public sources, with no invented bytes:

- Eaton, *XCP Protocol Specification*, rev. C1, 13 February 2009: <https://networkupstools.org/protocols/eaton/XCP_Rev_C1_Public_021309.pdf>
- NUT `drivers/bcmxcp.h`, `drivers/bcmxcp.c`, and `drivers/bcmxcp_ser.c` at <https://github.com/networkupstools/nut>
- *Powerware 9120 User's Guide, 700–3000 VA*, communication-port table

Command frame (spec §3.2.2): `AB | length | command | checksum`. The checksum is an 8-bit two's complement: the sum of every byte, including the checksum, is zero. The authorization block in spec §4.3.1 is `AB 04 CF 69 E8 D5 5C` and has no response.

Response frame (spec §3.2.3): `AB | block number | length | sequence | data | checksum`. For requests `0x31` through `0x43`, the block number is the command minus `0x30`. Command `0xA0` (requested-only mode) returns the identification block, block number `0x01`, which is what NUT checks. Several sequences are joined until bit `0x80` of the sequence byte is set.

During discovery the firmware sends `0x1D` (the byte `bcmxcp_ser.c` sends, with the comment "ESC"), waits, sends the authorization, waits 0.5 s, and requests `0xA0`. If `0xA0` does not answer, it requests identification block `0x31`. Spec §4.6 calls the menu-backout character `0x1B`. The two sources disagree; the code keeps the byte from the driver that talks to the 9120.

After identification the firmware requests the command list `0x40` (spec §5.1.1). Each control action is preceded by the authorization block and a 0.5 s wait. The spec §4.3 minimum is 0.25 s. The expected response is the ACK, block `0x09`.

## What Home Assistant receives

The binary sensors, the numeric sensors, the four action switches, and the shutdown delay enter the Zigbee coordinator. Model, firmware, status, alarms, and serial link are text: they stay on the USB log, because this ESPHome Zigbee component does not export `text_sensor`. Zigbee attribute names are ASCII.

Identification, read from block `0x31` (or from the `0xA0` response):

- **Model**: descriptive text from the block. The spec says that text does not include the manufacturer, so there is no manufacturer sensor.
- **Firmware**: CPU versions from the block, in the NUT format (`major.minor` in hexadecimal). The first five names follow the spec order: panel, inverter, rectifier, mains, display.
- **Nominal power**: the kVA byte times 1000, or, if that byte is zero, the following word (VA/50, low byte first) times 50.
- **Serial link**: the baud rate that answered, always 8N1.

Status, block `0x33`:

- **Status**: text for byte 1 of spec §5.5.1. An unknown code uses the high nibble, as the spec asks, and the hexadecimal value is included.
- **Online**: on when the status is not battery (`0xF0`), not off (`0x1x`), and not output open (`0x2x`). Bypass, buck, and boost count as online; the status text distinguishes them.
- **On battery**: status `0xF0`, or bit 3 of the topology byte (byte 2), or alarm 168.
- **Low battery**: bit 5 of the topology byte, or alarm 56.

Meters, block `0x34`. The map comes from the identification block: a zero byte means the meter is absent; each present meter takes 4 bytes, in map order. Index 0 is meter 1 in the spec.

- **Input voltage**: meter 57, phase-to-neutral. If the block says one phase, or does not say the phase count, and that map byte is zero, meter 4 (phase-to-phase) is used.
- **Output voltage**: meter 79, phase-to-neutral. Under the same condition, if it is absent, meter 1 is used. Inverter voltage is left out: the spec warns that it can differ from the voltage at the load.
- **Battery charge**: meter 35, percent of usable energy.
- **Runtime**: meter 36, seconds until low-battery cutoff.
- **Load**: meter 48 if the UPS map byte is not zero. In the public 2009 PDF that meter is marked unused; the current NUT `bcmxcp.h` maps index 47 to load percent. If the byte is zero, load is `100 × output VA / nominal VA` (meters 24 and 72), the same calculation as `calculate_ups_load()` in NUT. If neither exists, the sensor is unavailable.

Alarms, block `0x35`. Each 1 bit in the map from the identification block corresponds to one byte in the alarm block. A zero byte is inactive. The number in brackets is the spec / NUT index. The names cover the alarms that matter on a 9120; the others appear as `alarm N`, with no invented name. On old equipment the spec says the byte only separates zero from non-zero.

The poll repeats every 30 s. If three polls fail, the baud rate is scanned again. During that gap the numbers are unavailable and the status and alarm texts become `no communication`. The binary sensors keep the last value until the next poll. An action in progress waits until the poll finishes; a second action, while the first has not finished, is refused.

## Actions

Home Assistant shows four switches. Turning one on sends the command and the switch returns to off. They are not the output state.

| Switch | Command | Effect |
| --- | --- | --- |
| Turn output on | `0x89` | Turns the output on immediately. |
| Turn output off | `0x8B` | Cuts the output immediately. It stays off until an on command or the UPS front button. |
| Shutdown and restart | `0x8A` | Cuts the output after the delay and turns it back on only when utility is back and stable. |
| Battery test | `0xB1` | The UPS runs from the battery. The start delay is 10 s and the duration is 30 s, the pair from the spec §6.2.1 example and from NUT. |

**Shutdown delay** is the number, in seconds, for command `0x8A`. The initial value is 120, the NUT default. The range is 0 to 65534, the spec limit. Zero cuts immediately and still restarts when utility returns.

If the UPS answers the `0x40` list, a switch sends a command only when that command is on the list. The others still appear in Home Assistant, but a press only writes a warning to the USB log. If the 9120 has no such list, all four actions are available. In that case NUT offers output off, shutdown and restart, and the battery test; turn output on is included here because it is the pair of the immediate off command.

A command advertised outside those four, for example bypass (`0x88`) or system test (`0xB2`), stays in the log only. There is no button for it.

Turning the output off cuts the load. The battery test takes the UPS off utility for about 40 s. Do both without critical equipment on the output.

## Left out

- Bypass, individual outlets, off at a date and time, the beeper, and output-voltage trim. If the UPS advertises those commands, the USB log records the code and the firmware does not send them.
- Manufacturer as a value read from the UPS.
- Inverter voltage in place of output voltage.
- L2 and L3 as separate sensors. The 3000 VA 9120 is single-phase. If the block says more than one phase, the published voltage is phase A only, and there is no switch to the phase-to-phase measurement.
- An RJ pinout. The 700–3000 VA guide documents a DB-9.
- A check against a live 9120. The protocol is implemented from the sources above; this machine has not talked to the UPS.

## Home Assistant

Allow joining on the Zigbee coordinator before powering the H2 for the first time. The firmware, with no network stored yet, starts network steering on its own and looks for a coordinator that is accepting devices. It searches for 30 seconds. After that window, another attempt runs about every 10 minutes. Press RESET on the board to start the 30-second search again.

The role is end device, not router, and the board does not sleep: USB powers the H2 while it reads the UPS. The power source announced in the basic cluster is DC.

To pair again, hold the GPIO12 button for 10 seconds while the coordinator is allowing joins. The LED blinks again until the new network accepts the H2. An end device that has already joined does not search for another network on every boot.
