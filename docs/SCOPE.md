# T32Solder — Project Scope

> **An STM32-based USB-C PD soldering station for T12 cartridges.**

---

## Core Principles

| Principle | Description |
|-----------|-------------|
| **Cheap** | Minimize BOM cost — no expensive or niche parts. |
| **Reliable** | Stable temperature control, hardware protection, robust code. |
| **Portable** | Compact form factor, runs off a USB-C PD power bank. |
| **Easy to source** | All components available from LCSC, AliExpress, or common distributors. |

---

## In Scope

### Power
- [ ] **USB-C PD input** — negotiates 20V from a PD source
- [ ] Support for standard PD profiles (20V @ 3A+)
- [ ] Input protection (reverse polarity, over-voltage)

### Heating & Cartridge
- [ ] **T12 cartridge** compatibility
- [ ] Fast heating — target < 5s from idle to 300°C
- [ ] Closed-loop PID temperature control
- [ ] Temperature range: 100°C – 450°C
- [ ] Sleep / standby when iron is idle (motion or timeout based)

### Microcontroller
- [ ] **STM32F103C8T6** — "Blue Pill" class MCU
- [ ] Firmware written in C (STM32 HAL or bare-metal)

### Human-Machine Interface (HMI)
- [ ] **1.3" SH1106 OLED display** (I²C or SPI, whichever chosen)
- [ ] **Rotary encoder** with push button — for menu navigation and setpoint adjustment
- [ ] Status screen (temperature, setpoint, power)
- [ ] Simple menu: set temperature, calibration, system info

### PCB & Enclosure
- [ ] Single PCB design (controller + power stage)
- [ ] Compact layout — fits in a portable enclosure
- [ ] Easy to hand-assemble (through-hole + large SMD pads)

---

## In Scope — v1 Nice-to-Haves

- [ ] Second push button for quick actions (e.g., boost to 400°C)
- [ ] Buzzer for feedback (button press, temperature reached)
- [ ] Temperature calibration routine in firmware
- [ ] USB-C E-marked cable detection
- [ ] Firmware update via UART bootloader (DFU-like)

## Design Constraints

| Parameter | Target |
|-----------|--------|
| Max continuous current (heater) | 3 A @ 20 V |
| Max peak current | 5 A (transient) |
| Temperature accuracy | ±5°C (at tip) |
| Display refresh rate | ≥ 24 Hz |
| Encoder steps per menu item | 1:1 or 2:1 detent-to-action |
| PCB layers | 2-layer (cost) |
