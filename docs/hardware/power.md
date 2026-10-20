# Power, battery, and shutdown

[Hardware overview](../../hardware.md)

Current USB-C PD proposal; adapter, converter, and soft-power circuitry remain to be selected. See [audio, MIDI, and USB](io.md) for the Pi/USB constraints.

## USB-C power proposal

```text
45 W or higher USB PD brick / PD power bank (must offer 15 V at 3 A)
    → USB-C PD sink configured for 15 V
    → protected 15 V input
    → suitably rated 5 V buck regulator (6 A continuous design target)
    → protected power distribution on the one custom PCB
        → Pi
        → LEDs and AHCT buffer
        → Pico 2 and compatible display supply
        → audio circuit supply/filtering
```

The PD sink negotiates voltage; the buck converts it. Ordinary USB-C 5 V current advertisement does not provide the previous 5 V/6 A allocation. Require the selected 15 V contract before enabling the full load; handle unsupported sources instead of assuming a successful negotiation. A 45 W input provides headroom for a 30 W 5 V output plus conversion losses, subject to the actual converter's efficiency and thermal limits. This is a capacity target, not measured consumption. With Pi 4, reserve 3 A for the Pi, 2 A for LEDs, and 1 A for controls/audio/headroom, then verify all loads.

Use header-mounted PD and buck modules for the first prototype rather than adding fine-pitch power ICs immediately. An [Adafruit HUSB238 breakout](https://learn.adafruit.com/adafruit-usb-type-c-power-delivery-switchable-breakout?view=all) demonstrates selectable 15 V operation; final module selection must meet negotiated current and protection requirements. A regulator candidate is the [Pololu D24V90F5](https://www.pololu.com/product/2866), with output capability checked at the selected input voltage and enclosure temperature. Do not substitute a nominal "3 A" LM2596 module for a 6 A continuous design.

The **470 µF / 10 V capacitor belongs only on the downstream 5 V rail**. Capacitors and protection on the 15 V side need appropriate voltage ratings (25 V or higher is a starting point). Keep LED/buck switching currents away from audio supply and signal returns while maintaining a sound common-ground layout.

## Battery and rear power control

For the first portable prototype, a complete USB PD power bank can feed the same POWER input if it offers the required 15 V/3 A profile. Capacity in mAh alone does not establish power capability. Do not assume pass-through charging, uninterrupted switchover, or simultaneous charge/discharge; verify those capabilities on the exact bank. An internally mounted bank needs an accessible charging arrangement. A final integrated battery/UPS design is a separate power-path choice, not just a parallel connection to the brick.

Use the rear control as a **shutdown request to a soft-power circuit**: request Linux shutdown, wait for a confirmed safe state, then disable Pi/LED/audio power. Turning on must be supported by the power circuit independently of a running Pi. The always-on/startup/latch behavior and selected controller remain to be designed; a hard switch alone does not provide orderly shutdown.

## Earlier Pi 3B baseline

This earlier direct-5-V arrangement is retained as an alternative for a Pi 3B prototype. It does not meet the proposed USB-C PD/audio design on its own.

For the Pi 3B design, use **one external regulated 5 V DC supply rated for at least 6 A (30 W)**, distributed to separate Pi and control/LED branches. This is the design target, not a selected adapter part number. No 5 V conversion circuit is needed on the controller PCB when the input is already regulated 5 V. The same PCB needs a 3.3 V supply for the MCU: use the selected Pico/module's onboard regulator if mounting a module, or design the required regulator and support circuitry if placing a bare MCU. With the selected Pico 2, use its onboard regulator; do not connect 5 V to a 3.3 V pin.

| Allocation | Supply capacity reserved |
| --- | ---: |
| Pi 3B, including its attached USB loads | 2.5 A |
| 28 LEDs | 2 A |
| MCU and display | 0.5 A provisional |
| Spare capacity | 1 A |
| Supply target | 6 A at 5 V |

These are capacity allocations, not expected continuous consumption. The display/module choice must be checked against the provisional control budget. The Pi's 2.5 A allocation already includes USB peripherals; do not count them twice. Raspberry Pi lists a 2.5 A supply recommendation and a **1.2 A aggregate USB peripheral limit** for Pi 3B in its [power documentation](https://www.raspberrypi.com/documentation/computers/raspberry-pi.html). A bigger external supply does not raise that USB limit; use a separately powered interface/hub if needed.

```text
External regulated 5 V / 6 A supply
           |
ONE CUSTOM CONTROL PCB
           |
     DC input/protection and 5 V distribution
           +---- 28 RGB LEDs + AHCT buffer (5 V)
           +---- 3.3 V regulator/module ---- MCU + compatible display
           +---- Pi power output ---- Pi 3B micro-USB input

MCU UART TX/RX + common GND -------- Pi GPIO header
Buttons and encoder contacts ------- MCU (all on the control PCB)
```

"Branches" are copper paths/nets on this one PCB, not separate LED and MCU boards. Buttons and encoder contacts are scanned inputs with pull-ups; they do not need separate power adapters. Display voltage must match the selected module.

Use a DC inlet, wiring, and any main power switch rated for at least the full 6 A DC path; many small barrel jacks are not rated that high. Match the inlet and polarity to the selected adapter. Keep LED current out of the Pi's USB power path. Use separate supply/return branches for Pi and LEDs at the distribution point without splitting the PCB ground plane. Verify the voltage at the Pi and farthest LED under load; cable/connector loss matters with a 5 V system. Input protection and fuse values must be coordinated with the actual adapter and wiring before the final PCB.

Power the Pi from the custom PCB through a short micro-USB lead for the prototype. UART uses the GPIO header independently of that power cable. Do not also feed the Pi GPIO 5 V pins when using micro-USB power. A later single header/harness carrying both power and data is possible, but feeding power through the 5 V header bypasses the micro-USB input protection path; the custom PCB must provide appropriate protection and current-rated power contacts. Do not treat ordinary signal GPIOs as power inputs. Shut the Pi down before switching off main power.
