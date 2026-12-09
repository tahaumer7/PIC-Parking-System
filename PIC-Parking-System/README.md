# Smart Parking Slot Monitoring System (PIC16F877)

A three-slot car parking monitor built around a **PIC16F877 / PIC16F877A** microcontroller, written in **C (MPLAB XC8)** and simulated in **Proteus**. Each slot has an **HC-SR04 ultrasonic sensor**; the system shows which slots are free on LEDs and a 16x2 LCD, sounds a buzzer when the parking is full, and reports its status over a **Bluetooth (UART)** link to a phone.

A personal embedded systems project. The design was first verified in Proteus and then built on a breadboard, where it was later working on the hardware.

![Proteus simulation running](docs/images/simulation-running.png)

## Features

- **3 parking slots**, one HC-SR04 ultrasonic sensor per slot
- **Microsecond echo timing** with Timer1 (1 count = 1 µs at 4 MHz)
- **Hysteresis** to stop flicker: occupied at 20 cm or closer, free again only at 25 cm or farther
- **Fault detection**: a missing or faulty sensor is shown as *unknown* (`U`) instead of a wrong colour
- **Green / red LED per slot** (green = free, red = occupied, both off = unknown)
- **16x2 LCD** showing total, free, occupied and unknown counts, and `Parking Full` when all slots are taken
- **Buzzer** that sounds only when the parking is full
- **Bluetooth status** at 9600 baud: sent on every change, or on request by sending `?`
- **Non-blocking design**: a 4 ms Timer2 interrupt schedules the sensors and puts a timeout on every wait, so the program never freezes
- Sensors are fired **one at a time** (every 80 ms) so they cannot hear each other's echoes

## Hardware

| Component | Qty | Notes |
|---|---|---|
| PIC16F877 (simulation) / PIC16F877A (hardware) | 1 | 4 MHz crystal (XT), 2 x 22 pF |
| HC-SR04 ultrasonic sensor | 3 | One per slot |
| 16x2 character LCD (HD44780 / LM016L) | 1 | 8-bit parallel in this firmware |
| LEDs (green + red) | 6 | 330 Ω each |
| Active buzzer + NPN transistor (BC547 / 2N2222) | 1 | 1 kΩ base resistor |
| HC-05 Bluetooth module | 1 | 1 kΩ / 2 kΩ divider on its RXD pin |
| 10 kΩ resistor, 100 nF capacitors, 5 V supply | | MCLR pull-up and decoupling |

![Block diagram](docs/images/block-diagram.png)

## Pin mapping (firmware in this repo)

| PIC pin | Pin no. | Connected to |
|---|---|---|
| RA0, RA1, RA2 | 2, 3, 4 | TRIG of sensors 1, 2, 3 |
| RC1, RC2, RC3 | 16, 17, 18 | ECHO of sensors 1, 2, 3 |
| RB0, RB1 | 33, 34 | Slot 1 LED green, red |
| RB2, RB3 | 35, 36 | Slot 2 LED green, red |
| RB4, RB5 | 37, 38 | Slot 3 LED green, red |
| RC0 | 15 | Buzzer driver transistor |
| RA3 | 5 | LCD RS |
| RA5 | 7 | LCD E (R/W tied to GND) |
| RD0 to RD7 | 19-22, 27-30 | LCD D0 to D7 |
| RC6 / RC7 | 25 / 26 | UART TX / RX (Bluetooth), 9600 8N1 |
| OSC1 / OSC2 | 13 / 14 | 4 MHz crystal |
| MCLR | 1 | 10 kΩ pull-up to 5 V |

## How it works

1. Every 80 ms the next sensor (1, 2, 3, 1, ...) gets a 12 µs trigger pulse.
2. Timer1 measures the echo pulse width in microseconds (distance in cm ≈ echo µs / 58).
3. The width is classified:
   - below 116 µs (2 cm) or above 23,200 µs (4 m): **unknown**
   - 1,160 µs (20 cm) or less: **occupied**
   - 1,450 µs (25 cm) or more: **free**
   - in between: keep the previous state (hysteresis)
4. If a slot changes, the LEDs, LCD, buzzer and Bluetooth status are updated.

![Program flowchart](docs/images/flowchart.png)

### Bluetooth / serial status

Send `?` from any Bluetooth serial terminal app to get a status line, for example:

```
T=3 F=1 O=2 U=0 S=FOO
```

`T` = total slots, `F` = free, `O` = occupied, `U` = unknown, `S` = state of slots 1, 2, 3 (`F` free, `O` occupied, `?` unknown). When all slots are taken the line ends with `PARKING FULL`.

## Tools

- **MPLAB X IDE** with the **XC8** C compiler (free version)
- **Proteus 8** (Design Suite) for schematic and simulation
- K150 programmer for the real chip

## Repository layout

```
firmware/
  parking.c          C source (MPLAB XC8)
  Parking.hex        compiled program, ready to load into Proteus or a programmer
proteus/
  parking_system.pdsprj   Proteus project (schematic + simulation)
docs/images/         diagrams, simulation screenshots and hardware photo
```

## How to run the simulation

1. Install **Proteus 8** (the project was made with Proteus 8.13).
2. Open `proteus/parking_system.pdsprj`.
3. Double-click the PIC (U1) and set **Program File** to `firmware/Parking.hex` from this repo (the saved path points to the original computer's Desktop). Check that the clock is **4 MHz**.
4. Press **Play** (bottom-left).
5. Change the distance on each HC-SR04 using its up/down arrows:
   - 20 cm or less: that slot's LED turns red
   - 25 cm or more: it turns green
   - all three occupied: LCD shows `Parking Full T:3` and the buzzer turns on
6. The **Virtual Terminal** shows the status line on every change.

## How to rebuild the firmware

1. In MPLAB X, create a new **Standalone Project**, device **PIC16F877**, compiler **XC8**.
2. Add `firmware/parking.c` to *Source Files*.
3. Build (hammer icon). The new `.hex` is in `dist/default/production/`.

## Results

**Simulation:** all functions worked in Proteus: correct free / occupied detection with the 20 cm / 25 cm band, unknown state for invalid echoes, full-parking alarm, and the Bluetooth status line.

![Parking full in simulation](docs/images/simulation-parking-full.png)

**Hardware:** the circuit was built on a breadboard with a PIC16F877A. The first power-up did not work (LEDs switching randomly, LCD blank), so a power-up self-test and a raw-distance command were added to help debug. After this, the circuit was later working on the hardware.

![Breadboard prototype](docs/images/breadboard-prototype.jpg)

### Hardware version differences

The firmware in this repo is the **Proteus version** (PIC16F877, parallel LCD). For the breadboard build the design was moved to the **PIC16F877A** and changed as follows (see the wiring diagram below):

- Removed `WRT = ON` from the config bits (not valid on the 877A) and switched off the analog comparators (`CMCON = 0x07`)
- LCD moved to an **I2C backpack (PCF8574)** on RC3 (SCL) / RC4 (SDA), saving 8 pins; ECHO 3 moved from RC3 to **RC5**
- Added a power-up self-test and a `d` Bluetooth command that prints the raw distance of each sensor

![Hardware wiring](docs/images/hardware-wiring.png)

## Author

**Muhammad Taha Umer**: design, firmware, Proteus simulation and hardware build.
