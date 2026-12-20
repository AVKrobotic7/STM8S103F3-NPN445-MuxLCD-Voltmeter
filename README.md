# STM8S103F3-NPN445-MuxLCD-Voltmeter



## 🎯 Project Goal

**STM8S103F3-NPN445-MuxLCD-Voltmeter** is an ultra-low-power **3-digit (`0.00 V – 3.40 V`)** digital voltmeter built on the **STM8S103F3P6** microcontroller (`8 KB Flash`, `1 KB RAM`) that directly drives a bare **10-pin 3-digit TN positive reflective multiplexed glass LCD (`NPN445`, `1/4 duty`, `1/2 bias`)** without any external LCD controller IC or bias resistor network.

At startup, the firmware runs a segment self-test scrolling phrase (**`LESHA2026`**), then enters a continuous measurement loop that averages 4 consecutive 10-bit ADC samples on `PD5` (`AIN5`) and renders the voltage with a decimal point (`X.XX`).

---

## 📸 Hardware, Schematics & Live Display Photos

### NPN445 Glass LCD, Wiring Diagram & STM8S103F3P6 MCU

| NPN445 3-Digit Glass LCD (`10-Pin`) | Wiring Diagram (`STM8S + NPN445`) | STM8S103F3P6 Microcontroller |
| :---: | :---: | :---: |
| ![NPN445 LCD](docs/NPN445_1.jpg) | ![Wiring Diagram](docs/STM8S_digit3_2.jpg) | ![STM8S103F3P6 MCU](docs/ms1.jpg) |

*(Note: If `docs/ms1` has a `.jpg` or `.png` extension in your repository, ensure the filename matches `docs/ms1.jpg`.)*

### Assembled Prototype & Live Voltmeter Operation

| Prototype Board (`board1.jpg`) | Startup Banner (`screen1.jpg`) | Voltage Readout 1 (`screen2.jpg`) | Voltage Readout 2 (`screen3.jpg`) |
| :---: | :---: | :---: | :---: |
| ![Board Photo](docs/board1.jpg) | ![Display Screen 1](docs/screen1.jpg) | ![Display Screen 2](docs/screen2.jpg) | ![Display Screen 3](docs/screen3.jpg) |

| Screen |
| :---: |
| ![Screen](docs/screen4.jpg) |
---

## 🔌 Hardware Architecture & Pinout

To enable fast, single-cycle register manipulation (`GPIOC->DDR` and `GPIOC->ODR`) during the 8-step multiplexed refresh interrupt, all 4 Common backplanes (`COM1..COM4`) are grouped on **`GPIOC` (`PC3..PC6`)**, while the 6 segment lines (`S1..S6`) are mapped across **`GPIOD`** and **`GPIOA`**:

| LCD / Signal Function | LCD Pin (`NPN445`) | STM8S103F3P6 Pin | Register Bit Mask | GPIO / Peripheral Mode |
| :--- | :--- | :--- | :--- | :--- |
| **`COM1`** (Backplane 1: `D`) | Pin `10` | **`PC6`** | `0x40` (`1 << 6`) | Dynamic Tri-State (`High` / `Low` / `High-Z`) |
| **`COM2`** (Backplane 2: `C, E`) | Pin `9` | **`PC5`** | `0x20` (`1 << 5`) | Dynamic Tri-State (`High` / `Low` / `High-Z`) |
| **`COM3`** (Backplane 3: `B, G`) | Pin `8` | **`PC4`** | `0x10` (`1 << 4`) | Dynamic Tri-State (`High` / `Low` / `High-Z`) |
| **`COM4`** (Backplane 4: `A, F`) | Pin `7` | **`PC3`** | `0x08` (`1 << 3`) | Dynamic Tri-State (`High` / `Low` / `High-Z`) |
| **`SEG1` (`S1`)** (`1F, 1E, 1D, DOT`) | Pin `6` | **`PD3`** | `0x08` (`1 << 3`) | Output Push-Pull Fast |
| **`SEG2` (`S2`)** (`1A, 1B, 1G, 1C`) | Pin `5` | **`PA3`** | `0x08` (`1 << 3`) | Output Push-Pull Fast |
| **`SEG3` (`S3`)** (`2F, 2E, 2D`) | Pin `4` | **`PD2`** | `0x04` (`1 << 2`) | Output Push-Pull Fast |
| **`SEG4` (`S4`)** (`2A, 2B, 2G, 2C`) | Pin `3` | **`PD4`** | `0x10` (`1 << 4`) | Output Push-Pull Fast |
| **`SEG5` (`S5`)** (`3F, 3E, 3D`) | Pin `2` | **`PD6`** | `0x40` (`1 << 6`) | Output Push-Pull Fast |
| **`SEG6` (`S6`)** (`3A, 3B, 3G, 3C`) | Pin `1` | **`PC7`** | `0x80` (`1 << 7`) | Output Push-Pull Fast |
| **Analog Voltage Input (`0..3.4V`)** | `VIN` | **`PD5`** (`AIN5`) | `ADC1_CHANNEL_5` | Analog Input (`Schmitt Trigger Disabled`) |
| **Debug / Programming** | `SWIM` | **`PD1`** | `SWIM` | ST-LINK/V2 Programming & Debug |

---

## ⚙️ STM8CubeMX Project Configuration

To reproduce the peripheral setup in **STM8CubeMX** before compiling with **ST Visual Develop (STVD) + Cosmic CXSTM8**:

1. **MCU Selection:**
   * Series: `STM8S`, Line: `STM8S103`, Package: `TSSOP20` (**`STM8S103F3P6`**).
2. **Clock Configuration:**
   * Oscillator: Internal RC **`HSI` (`16 MHz`)**, `HSI Prescaler = /1` (`f_CPU = 16 MHz`, `f_MASTER = 16 MHz`).
3. **Timers → `TIM2` (Multiplexed LCD Refresh Timebase):**
   * `Prescaler`: **`128`** (`16 MHz / 128 = 125 kHz` timer tick).
   * `Counter Period (ARR)`: **`30`** (`125 kHz / (30 + 1) ≈ 4.03 kHz` interrupt rate; across 8 multiplex phases, full LCD frame rate is **`~504 Hz` / `63 Hz` per phase**, completely eliminating visible flicker while minimizing CMOS capacitive current).
   * `NVIC`: Enable **`TIM2 Update/Overflow Interrupt`** (`IRQ13` in `stm8_interrupt_vector.c`).
4. **Analog → `ADC1` (`PD5` / `AIN5`):**
   * Channel: **`IN5` (`PD5`)**, Continuous Conversion Mode, Right Alignment (`10-bit`, `0..1023`).
   * Prescaler: **`f_CPU / 8`** (`2 MHz` ADC clock, safely below the `4 MHz` STM8S limit).
   * Schmitt Trigger on `Channel 5`: **`Disabled`** (reduces analog input leakage).
5. **System Core → `GPIO` & `SYS`:**
   * `PA3`, `PD2`, `PD3`, `PD4`, `PD6`, `PC7`: `GPIO_Output` Push-Pull (`SEG1..SEG6`).
   * `PC3..PC6`: Dynamically switched in `LCD_Refresh()` between `Output Push-Pull` and `Input Floating (High-Z)` to synthesize `1/2 bias` mid-level voltages.
   * `SYS → Debug`: **`SWIM`** (`PD1`).

---

## 💻 Software Architecture (`main.c` & `stm8s_itc.c`)

### Top-Down Execution & Interrupt Diagram (Mermaid)

```mermaid
flowchart TD
    START(["Power-On / Reset<br/>STM8S103F3P6 @ 16 MHz HSI"]) --> INIT_SYS["1. System & Peripheral Initialization<br/>CLK HSI (/1) → GPIO_Config() → Timer_Config() → ADC_Config()"]
    INIT_SYS --> SPLASH["2. Power-On Segment Self-Test<br/>Sequential 3-Char Frames: LES → ESH → SHA → HA2 → A20 → 202 → 026"]
    SPLASH --> LOOP["3. Main Measurement Loop: while(1)"]

    LOOP --> ADC_AVG["4. 4× Oversampled ADC1 Acquisition (PD5 / AIN5)<br/>4× ADC1_StartConversion() → Poll EOC → adc_value = adc_sum / 4"]
    ADC_AVG --> CALC["5. Fixed-Point Voltage Scaling<br/>voltage = (adc_value * 340) / 1023  (0.00V .. 3.40V)"]
    CALC --> MATRIX["6. setDisplay(d2, d1, d0, dot_pos=2)<br/>Precompute 8-Step AC Segment Matrix: lcd_steps[0..7]"]
    MATRIX --> WAIT["7. ~200 ms Display Hold Delay"]
    WAIT --> LOOP

    TIM2_ISR(["Async Hardware Interrupt: TIM2_UPD_OVF_IRQHandler (IRQ13)"]) -.->|"Calls every ~250 µs"| REFRESH["LCD_Refresh() — 8-Step 1/4-Duty, 1/2-Bias State Machine<br/>1. Set COM1..4 (PC3..6) to High-Z (DDR=0, ODR=0)<br/>2. Output Segment Pattern: WriteRawSegments(lcd_steps[step])<br/>3. Drive Active COMx High (even step) or Low (odd step)"]
```

---

## 🔍 Detailed Technical Analysis: Driving a Bare 1/4-Duty, 1/2-Bias Glass LCD Without an LCD Controller

Unlike LED displays, liquid crystal panels like the **NPN445** (`11.5 × 10.3 mm`, `10-pin`, `2 mm` pitch, `3.0 V` TN positive reflective glass) are capacitive loads that suffer irreversible electrochemical degradation (segment burn-in) if driven by any net DC voltage.

1. **Multiplexed `1/4 Duty` & `1/2 Bias` Physics ([LEAP #663](https://leap.tardate.com/electronics101/displays/lcd3digit/) & [Pacific Display Tech Note](https://www.pacificdisplay.com/lcd_multiplex_drive.htm)):**
   * With **4 common backplanes (`COM1..COM4`)** and **6 segment lines (`S1..S6`)**, 24 individual segments (3 digits × 7 segments + decimal points) are controlled using only 10 pins (`4 × 6 = 24`).
   * A full refresh frame is divided into **8 time slots (`current_step = 0..7`)** — two opposite-polarity half-cycles per `COM` line — ensuring the average DC voltage across every pixel over a complete cycle is strictly **`0.00 V`**.
2. **Resistor-Free `1/2 Bias` Synthesis via GPIO High-Z (`LCD_Refresh`):**
   * Normally, a `1/2 bias` multiplexed LCD requires an external resistive voltage divider to hold inactive `COM` lines at `VCC/2`.
   * Instead, `LCD_Refresh()` exploits the capacitive nature of the glass pixels: at the start of every interrupt step, all four `COM` pins (`PC3..PC6`) are switched to **high-impedance input (`GPIOC->DDR &= 0x87`)**, allowing inactive backplanes to float naturally near `VCC/2` via capacitive coupling, while only the active `COMx` pin is driven to **`VCC` (`ODR = 1`)** on even steps (`0, 2, 4, 6`) and **`0 V` (`ODR = 0`)** on odd steps (`1, 3, 5, 7`).
3. **Precomputed 8-Step Waveform Buffer (`setDisplay`):**
   * To keep the `TIM2` interrupt handler ultra-fast (`< 15 µs`), `setDisplay()` precomputes the exact 6-bit segment masks for all 8 steps (`lcd_steps[0..7]`) whenever the voltage changes:
     * On **even steps** (`COMx = VCC`), `lcd_steps[step] = ~s_mask` (active segments are pulled to `0 V`, creating a `+VCC` potential across the pixel).
     * On **odd steps** (`COMx = 0 V`), `lcd_steps[step] = s_mask` (active segments are driven to `+VCC`, creating a `-VCC` potential across the pixel).
4. **4× Oversampled Fixed-Point Voltmeter (`0.00 V – 3.40 V`):**
   * In the main loop, `ADC1` (`PD5` / `AIN5`) takes 4 consecutive 10-bit conversions and averages them (`adc_sum / 4`) to suppress supply ripple. Integer scaling `((uint32_t)adc_value * 340) / 1023` converts the raw ADC code directly into hundredths of a volt (`0..340`) without pulling bulky `float` libraries into the `8 KB` Flash memory.

---

## ➕ Hardware Expansion: Dual NPN445 Display Mode (6-Digit Readout)

An optional 6-digit firmware variant (`firmware/dual_display/main_dual_lcd.c`) drives **two NPN445 3-digit glass panels side-by-side** (`1/8` effective time-division multiplex across 16 steps) using only **14 GPIO pins**:

* **Shared Segment Bus (`SEG1..SEG6`):** Pins `1..6` of Display #2 are wired in parallel with Display #1 (`PD3, PA3, PD2, PD4, PD6, PC7`).
* **Dedicated Backplanes (`COM5..COM8`):** Display #2 common pins `10, 9, 8, 7` connect to **`PB5, PB4, PA2, PA1`**.
* **Hardware Note for `PB4` & `PB5`:** Because `PB4` and `PB5` on the `STM8S103F3P6` are true open-drain pins without internal upper P-MOS transistors, add external **`4.7 kΩ` pull-up resistors** from `PB4` and `PB5` to `+3.3 V` so they drive `VCC` cleanly during even multiplex steps.
* **Dual Readout:** Left display shows calibrated voltage (`0.00 V – 3.40 V`), while the right display shows the percentage scale (`000% – 100%`).

---

## 👨‍💻 Author & Platform

* **Author:** AVKrobotics 
* **Location:** Kyiv, Ukraine
* **Microcontroller:** STMicroelectronics **STM8S103F3P6** (`8 KB Flash`, `1 KB RAM`, `16 MHz HSI`)
* **Display:** **NPN445** 10-Pin 3-Digit Multiplexed TN Glass LCD (`1/4 Duty`, `1/2 Bias`, `3.0 V`)
* **IDE & Toolchain:** ST Visual Develop (**STVD**) + **Cosmic CXSTM8** Compiler + **STM8CubeMX**
* **Release Date:** December 20, 2026
