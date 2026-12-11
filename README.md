# STM32F411E-DISCO (MB1115D) — Real-Time FreeRTOS Audio Recorder & Loopback Node



A multitasking real-time digital audio node and voice recorder built on the **STM32F411E-DISCO (MB1115D)** discovery board. The system captures a digital PDM stream from the onboard **MP45DT02** MEMS microphone, converts it to PCM using the hardware-optimized **ST PDM2PCM** library, outputs live audio to the **CS43L22** DAC (headphone jack), and records standard WAV files onto a **USB Flash Drive (FAT32)** with automatic **RTC** timestamp filenames (`AUD1322.WAV`).

It features on-the-fly bit-depth switching (**16-bit** ↔ **8-bit** for 2× memory footprint reduction) controlled by the onboard blue User button (**PA0**).

---

## 📸 Hardware Setup & Prototype Photos

> *Place photos of your assembled board, ST7735 display, external buttons, and USB OTG flash drive into the `docs/` folder of your repository and uncomment the links below:*
> ```markdown
| assembled board, ST7735 display, external buttons, and USB | 
| :---: |
| ![Hardware Setup](docs/board_setup.png) | 

| Display 1: RECORD | Display 2: STOP |  Display 4: PLAY | 
| :---: | :---: | :---: |
| ![Screen 1](docs/display_ui2.png) |![ Screen 2](docs/display_ui1.png) | ![ Screen 3](docs/display_ui.png) |)
> ```

---

## 🎛 Hardware Connections & Pinout (MB1115D)

### 1. External Control Buttons (Internal Pull-Up to +3.3V, Active Low to GND)

Connect the external pushbuttons between the corresponding **GPIOD** pins and **GND** (internal `Pull-Up` resistors are enabled in software).

| Button | MCU Pin | GPIO Mode | Function & System Action |
| :--- | :--- | :--- | :--- |
| **BTN 1 (REC)** | `PD0` | `Input Pull-Up` | **Start Recording:** Creates a new RTC-named WAV file on the USB drive (`AUDhhmm.WAV`) and starts writing PCM data. |
| **BTN 2 (STOP)** | `PD1` | `Input Pull-Up` | **Stop Recording:** Writes the final 44-byte `RIFF/WAVE` header, flushes cache (`f_sync`), and closes the file. |
| **BTN 3 (PLAY)** | `PD2` | `Input Pull-Up` | **Playback:** Plays back the last recorded WAV file from the USB drive (auto-detects 8-bit and 16-bit PCM). |
| **BTN 4 (BACK)** | `PD3` | `Input Pull-Up` | **Reset / Back:** Aborts active recording or playback and forces the system back into `LIVE MIC` loopback mode. |
| **USER (B1)** | `PA0` | `Input` (Onboard) | **Bit-Depth Toggle (16b ↔ 8b):** Switches audio resolution (empty square `16b` / filled square `8b`). |

---

### 2. Status & Diagnostic LEDs (External Shield + Onboard LEDs)

| LED | MCU Pin | Type | Status Indication |
| :--- | :--- | :--- | :--- |
| **LED 1 (TEST)** | `PB0` | External (`Output PP`) | Lights up during the first 5 seconds after boot (startup 7-note audio scale and VU-meter self-test). |
| **LED 2 (USB OK)** | `PB2` | External (`Output PP`) | Lights up when the USB Mass Storage volume is successfully mounted (`f_mount == FR_OK`). |
| **LED 3 (REC)** | `PE7` | External (`Output PP`) | Stays lit continuously while PCM audio blocks are actively written to the USB drive. |
| **LED 4 (ERR)** | `PE9` | External (`Output PP`) | Error indicator: lights up on FatFS file system errors or if the USB flash drive is disconnected (`FS ERROR`). |
| **LD7 (USB PWR)** | `PC0` | Onboard LED | Indicates **+5V VBUS** power is enabled on the USB Micro-AB connector (`CN5`). |

---

### 3. ST7735 TFT Display Wiring (128×160, SPI4)

| Display Pin | STM32F411 Pin | Peripheral / Function |
| :--- | :--- | :--- |
| **VCC / LED** | `3V3` | 3.3V Logic & Backlight Power |
| **GND** | `GND` | Common Ground |
| **SCK (SCL)** | `PE12` | `SPI4_SCK` (12 Mbit/s, CPOL=High, CPHA=2Edge) |
| **MOSI (SDA)** | `PE14` | `SPI4_MOSI` (SPI4 Data Output) |
| **CS** | `PE11` | `GPIO_Output` (Display Chip Select) |
| **DC (A0)** | `PE13` | `GPIO_Output` (Data / Command Select) |
| **RST** | `PE15` | `GPIO_Output` (Hardware Reset) |

---

### 4. Onboard STM32F411E-DISCO (MB1115D) Peripherals

* **MEMS Microphone (MP45DT02):** `PB10` (`I2S2_CK` — 3.072 MHz clock), `PC3` (`I2S2_SD` — PDM data input).
* **Audio DAC (CS43L22):**
  * Control Bus (I2C1): `PB6` (`SCL`), `PB9` (`SDA`), `PD4` (`Audio_RST`).
  * Audio Bus (I2S3): `PC7` (`MCLK`), `PC10` (`SCLK`), `PC12` (`SDIN`), `PA4` (`LRCK`).
* **USB OTG FS (Host):** `PA11` (`DM`), `PA12` (`DP`), `PC0` (`OTG_FS_PowerSwitchOn`), `PD5` (`OverCurrent`).

---

## ⚙️ STM32CubeMX Configuration (`.ioc`)

1. **System Core → RCC:**
   * High Speed Clock (HSE): `Crystal/Ceramic Resonator` (8 MHz).
   * Low Speed Clock (LSE): `Disable` (uses internal `LSI` 32 kHz oscillator for RTC).
2. **Clock Configuration:**
   * **HCLK:** `96 MHz` (`PLLM = 4`, `PLLN = 192`, `PLLP = /4`, `PLLQ = 8` → `48 MHz` USB clock).
   * **PLLI2S:** `PLLI2SM = 5`, `PLLI2SN = 200`, `PLLI2SR = 2` (`160 MHz`).
   * **RTC Clock Mux:** `LSI`.
3. **Multimedia → I2S2 (MP45DT02 Microphone RX):**
   * Mode: `Half-Duplex Master` (`Mode Master Receive`).
   * Standard: `MSB First (Left Justified)`, Data Format: `16 Bits Data on 16 Bits Frame`.
   * Selected Audio Frequency: **`96 KHz`** (generates a 3.072 MHz microphone clock; after ×64 decimation in `PDM2PCM`, yields an exact **48 kHz** PCM stream).
   * DMA: `DMA1 Stream 3` (`SPI2_RX`), Mode: `Circular`, Data Width: `Half Word`.
4. **Multimedia → I2S3 (CS43L22 Audio DAC TX):**
   * Mode: `Half-Duplex Master` (`Mode Master Transmit`), Master Clock Output: `Enabled`.
   * Standard: `I2S Philips`, Data Format: `16 Bits Data on 16 Bits Frame`, Audio Frequency: **`48 KHz`**.
   * DMA: `DMA1 Stream 5` (`SPI3_TX`), Mode: `Circular`, Data Width: `Half Word`.
5. **Middleware → PDM2PCM:**
   * Enabled (`decimation_factor = 64`, `output_samples_number = 16`, `mic_gain = 24 dB`, 1 mono channel).
6. **Connectivity → USB_OTG_FS & Middleware → USB_HOST:**
   * Mode: `Host_Only`, Class For FS IP: `Mass Storage Host Class (MSC)`.
   * `USBH_PROCESS_STACK_SIZE`: `2048`.
7. **Middleware → FATFS:**
   * Mode: **`USB Disk`**, `_USE_LFN`: `Enable with dynamic working buffer on the HEAP`, `_FS_REENTRANT`: `Disabled` (prevents FreeRTOS mutex deadlocks).
8. **Timers → RTC:**
   * `Activate Clock Source` + `Activate Calendar`, `AsynchPrediv = 127`, `SynchPrediv = 249` (1 Hz tick from 32 kHz LSI).
9. **Middleware → FREERTOS (CMSIS-RTOS v2):**
   * `TOTAL_HEAP_SIZE`: **`32768`** bytes.

---

## 🧠 Software Architecture & FreeRTOS Tasks

The firmware is structured into four priority-scheduled **FreeRTOS** tasks communicating via circular DMA buffers and a thread-safe message queue:

1. **`MicTask` (`osPriorityHigh`, 2 KB Stack) — Real-Time DSP & Audio Loopback (`audio_loopback.c`)**
   * Woken directly by `vTaskNotifyGiveFromISR` from `DMA1_Stream3` (`I2S2_RX`) Half-Transfer and Transfer-Complete interrupts.
   * Processes 1024 PDM half-words per block through **ST `MX_PDM2PCM_Process`** (16 blocks × 64 words), producing 256 clean 16-bit PCM samples at 48 kHz.
   * Depending on the `g_audio_8bit_mode` flag (`PA0`), keeps the sample at 16-bit resolution or quantizes it to 8-bit (`int8_t`), duplicates mono samples to stereo `PcmTxBuffer` (headphones), and packs data into `UsbBufferForFile` (USB storage).
   * Runs software debouncing for all 5 pushbuttons and pushes peak VU-meter levels into `displayQueueHandle`.

2. **`FileTask` (`osPriorityNormal`, 2 KB Stack) — Background USB WAV Recorder (`usb_record_task.c`)**
   * Triggered by `PD0`: reads the current **RTC** time (`HAL_RTC_GetTime` + `HAL_RTC_GetDate`) and builds an 8.3 filename (e.g., `AUD1322.WAV`).
   * Mounts the USB drive via `USBHPath`, reserves 44 bytes for the WAV header, and writes **2048-byte** chunks (16-bit mode) or **1024-byte** chunks (8-bit mode).
   * Triggered by `PD1`: seeks to offset `0`, writes the completed RIFF/WAVE header with exact byte size and bit depth (`8` or `16`), and flushes file system metadata (`f_sync` + `f_close`).

3. **`AudioTask` (`osPriorityAboveNormal`, 4 KB Stack) — USB Host Stack & WAV Player (`audio_task.c` / `freertos.c`)**
   * Drives the USB Host state machine (`MX_USB_HOST_Process`).
   * Triggered by `PD2`: stops live microphone DMA on `I2S3`, plays a 440 Hz reference sine wave, opens the last recorded file (`g_last_wav_filename`), parses `bits_per_sample` from byte 34 of the WAV header, and streams audio via `DMA1_Stream5` (automatically upscaling 8-bit unsigned samples to 16-bit signed stereo for CS43L22).

4. **`DisplayTask` (`osPriorityNormal`, 2 KB Stack) — ST7735 UI & Telemetry (`display_task.c`)**
   * Blocks on `displayQueueHandle` and updates the **128×160 ST7735** TFT display without starving real-time audio interrupts:
     * Top-right bit-depth indicator (`[ ] 16b` / `[■] 8b`).
     * Live RTC clock (`TIME 13:22:05`).
     * Active status (`LIVE`, `RECORD`, `PLAYBACK`, `FS ERROR`), current filename (`FILE:AUD1322.WAV`), and smooth peak VU-meter bar.

---

## 📊 System Data-Flow Diagram (Mermaid)

```mermaid
flowchart TD
    subgraph Hardware ["Hardware Layer (STM32F411E-DISCO)"]
        MIC["MEMS Microphone<br/>MP45DT02 (PDM)"]
        BTN["Pushbuttons<br/>PD0..PD3 + PA0"]
        RTC["Real-Time Clock<br/>RTC (LSI 32 kHz)"]
        DAC["Audio DAC CS43L22<br/>(I2S3 + I2C1)"]
        USB["USB OTG FS<br/>Flash Drive (FAT32)"]
        LCD["ST7735 TFT Display<br/>128x160 (SPI4)"]
        LEDS["Status LEDs<br/>PB0, PB2, PE7, PE9"]
    end

    subgraph DMA ["Direct Memory Access (DMA)"]
        DMA_RX["DMA1 Stream 3<br/>PdmRxBuffer (2048 x 16b)"]
        DMA_TX["DMA1 Stream 5<br/>PcmTxBuffer (1024 x 16b)"]
    end

    subgraph RTOS ["FreeRTOS Tasks (CMSIS-RTOS v2)"]
        T_MIC["MicTask (High)<br/>PDM2PCM + 16b/8b + Debounce"]
        T_FILE["FileTask (Normal)<br/>FatFS WAV Recorder"]
        T_AUDIO["AudioTask (AboveNormal)<br/>USB Host + WAV Player"]
        T_DISP["DisplayTask (Normal)<br/>UI + VU-Meter + Clock"]
        Q_DISP[("displayQueueHandle")]
    end

    MIC -->|"I2S2 RX (96 kHz)"| DMA_RX
    DMA_RX -->|"IRQ Half/Full"| T_MIC
    BTN --> T_MIC
    T_MIC -->|"16b / 8b->16b"| DMA_TX
    DMA_TX -->|"I2S3 TX (48 kHz)"| DAC
    T_MIC -->|"UsbBufferForFile"| T_FILE
    RTC -->|"AUDhhmm.WAV"| T_FILE
    T_FILE <-->|"FatFS (1024/2048 B)"| USB
    T_FILE --> LEDS
    T_AUDIO <-->|"USB MSC / Read WAV"| USB
    T_AUDIO -->|"Playback DMA"| DMA_TX
    T_MIC -->|"DisplayMsg_t"| Q_DISP
    Q_DISP --> T_DISP
    RTC -->|"HH:MM:SS"| T_DISP
    T_DISP --> LCD
```

---

## 📂 Project Structure

```text
├── Core/
│   ├── Inc/
│   │   ├── audio_loopback.h   # Shared audio buffers and g_audio_8bit_mode flag
│   │   ├── audio_task.h       # WAV playback task interface
│   │   ├── display_task.h     # DisplayMsg_t queue structure and UI declarations
│   │   └── usb_record_task.h  # USB WAV recorder task interface
│   └── Src/
│       ├── audio_loopback.c   # PDM capture, ST PDM2PCM filter, button debouncing
│       ├── audio_task.c       # 16-bit & 8-bit WAV file playback from USB drive
│       ├── display_task.c     # ST7735 menu, RTC clock, 16b/8b badge & VU-meter
│       ├── usb_record_task.c  # RTC-timestamped WAV creation and FAT32 streaming
│       ├── st7735_rtos.c      # SPI4 driver for ST7735 128x160 TFT display
│       ├── rtc.c              # RTC initialization (LSI clock source)
│       ├── i2s.c              # I2S2 (96 kHz RX) and I2S3 (48 kHz TX) setup
│       └── freertos.c         # FreeRTOS task definitions and USB_HOST loop
├── PDM2PCM/
│   └── App/
│       └── pdm2pcm.c          # ST PDM_Filter CIC/FIR configuration
└── FATFS/
    └── App/
        └── fatfs.c            # USBH_Driver linking and RTC-backed get_fattime()
```

---

## 🚀 Quick Start & Usage

1. Format a USB flash drive (up to 32 GB) as **FAT32** and connect it via a Micro-USB OTG adapter to port **CN5 (USB Micro-AB)** on the STM32F411E-DISCO board.
2. Power the board through the ST-LINK USB port (**CN1**). The display will boot up and play a 5-second 7-note audio self-test before entering **`MIC IN / LIVE`** loopback mode.
3. Press the blue User button (**`PA0`**) to toggle the recording bit depth:
   * **Empty Square `16b`** — Standard 48 kHz / 16-bit PCM (~96 KB/s).
   * **Filled Square `8b`** — Compressed 48 kHz / 8-bit PCM (~48 KB/s, 50% storage savings).
4. Press **`PD0` (REC)** — LED `PE7` will light up, the display will show the active filename (e.g., `FILE:AUD1322.WAV`), and recording will begin.
5. Press **`PD1` (STOP)** to finalize and save the WAV file, then press **`PD2` (PLAY)** to listen to the recorded audio through headphones.


## 📜 License & Credits

Developed by **AVKROBOTICS** — Kyiv, Ukraine, 2026.
























