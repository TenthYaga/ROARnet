# ROARnet — Meshtastic + goBILDA Prism LED Beacon for FIRST FTC & FRC

ROARnet is a lightweight add-on module for [meshtastic/firmware](https://github.com/meshtastic/firmware) that drives a 12-LED strip through a **goBILDA Prism RGB LED Driver** over I2C in response to incoming Meshtastic text messages (both **direct messages** and **broadcasts on any channel**).

Designed for **FIRST FTC and FRC** events, each pit and lunch table gets a Seeed Studio Wio-SX1262 + XIAO ESP32S3 node connected to a goBILDA Prism + 12-LED strip so volunteers can visually cue teams for queuing, matches, breaks, and hardware returns without relying on Wi-Fi or cell service.

---

## Hardware & Wiring

* **Radio / MCU:** [Seeed Studio Wio-SX1262 with XIAO ESP32S3](https://www.seeedstudio.com/Wio-SX1262-with-XIAO-ESP32S3-p-5982.html) (`seeed-xiao-s3` target)
* **LED Driver:** [goBILDA Prism RGB LED Driver](https://www.gobilda.com/prism-rgb-led-driver-6-30v-input-i2c-pwm-control/) (I2C address `0x38`, 3.3V logic)
* **LED Strip:** 12-LED WS2812-compatible strip connected to the Prism output

| XIAO ESP32S3 | goBILDA Prism |
| :--- | :--- |
| **D4** (`GPIO 5` / `I2C_SDA`) | **SDA** |
| **D5** (`GPIO 6` / `I2C_SCL`) | **SCL** |
| **GND** | **GND** (I2C logic ground) |
| *(external 6–30V supply)* | **Power Input** *(do not power the strip from XIAO 3.3V)* |

---

## Quick Start (Integrate into Latest Meshtastic Firmware)

### Prerequisites
* [Git](https://git-scm.com/downloads)
* [VS Code](https://code.visualstudio.com/) with the **PlatformIO IDE** extension
* **Windows users:** Enable Windows Long Paths (required for ESP32-S3 Arduino 3.x libraries) in an **Administrator PowerShell**:
  ```powershell
  New-ItemProperty -Path "HKLM:\SYSTEM\CurrentControlSet\Control\FileSystem" -Name "LongPathsEnabled" -Value 1 -PropertyType DWORD -Force
  ```

### 1. Clone ROARnet and the Latest Meshtastic Firmware
```powershell
git clone https://github.com/TenthYaga/ROARnet.git
cd ROARnet

git clone --recurse-submodules https://github.com/meshtastic/firmware.git
```

### 2. Apply ROARnet to Meshtastic Firmware
Run the included PowerShell script (safe to re-run after updating Meshtastic):
```powershell
.\scripts\install.ps1
```
*(To target a firmware checkout in a different path: `.\scripts\install.ps1 -FirmwareDir "C:\path\to\firmware"`.)*

<details>
<summary><strong>Manual integration steps (macOS / Linux or if you prefer manual edits)</strong></summary>

1. Copy `src/modules/ROARnet/` into `firmware/src/modules/ROARnet/`.
2. In `firmware/src/modules/Modules.cpp`:
   * Near the other module `#include` lines (e.g., after `ReplyBotModule.h`), add:
     ```cpp
     #ifdef ENABLE_PRISM_LED_MODULE
     #include "modules/ROARnet/PrismLEDModule.h"
     #endif
     ```
   * Inside `setupModules()` (e.g., near `// new ReplyModule();`), add:
     ```cpp
     #ifdef ENABLE_PRISM_LED_MODULE
         prismLEDModule = new PrismLEDModule();
     #endif
     ```
3. In `firmware/variants/esp32s3/seeed_xiao_s3/platformio.ini`:
   * Under `build_flags`, add `-D ENABLE_PRISM_LED_MODULE`.
   * Add `lib_deps`:
     ```ini
     lib_deps =
       ${esp32s3_base.lib_deps}
       https://github.com/goBILDA-Official/goBILDA-Prism-Arduino-Library.git
     ```

</details>

### 3. Build & Flash in VS Code
1. Open the **`firmware`** folder in VS Code (**File → Open Folder...**).
2. Open the **PlatformIO** sidebar (ant icon).
3. Under **PROJECT TASKS → `seeed-xiao-s3` → General**, click **Build** (first build takes several minutes to compile ESP-IDF libs; subsequent builds take seconds).
4. Plug in the XIAO ESP32S3 via USB-C and click **Upload and Monitor**.

---

## Default Keyword Commands

Edit [src/modules/ROARnet/PrismLEDKeywords.h](src/modules/ROARnet/PrismLEDKeywords.h) to customize keywords, colors, animations, brightness, or timeouts (`0` = stay on until the next keyword).

| Command | Typical Scope | Color & Animation | Timeout | Meaning |
| :--- | :--- | :--- | :--- | :--- |
| `!soon` | DM (team) | Yellow — Pulse | `0` | Get ready, queuing soon |
| `!queue` | DM (team) | Red — Solid | `0` | Start making your way to the queue |
| `!now` / `!urgent` | DM (team) | **Last color — Fast Blink** | `0` | Need you in queue line NOW |
| `!match` | DM (team) | Alternating Red/Blue 2-LED pairs (1s opposite blink) | `300s` | Competing in a match now |
| `!lunch` | Broadcast | Cyan — Pulse | `0` | Break: lunch time |
| `!playoffs` | Broadcast | Purple — Sparkle | `0` | Break: setting up for playoffs |
| `!return` | DM / Broadcast | Magenta — Blink | `0` | Please return Meshtastic hardware |
| `!judge` | DM | Gold — Pulse | `0` | Judges visiting / report to judging |
| `!inspect` | DM | Orange — DroidScan | `0` | Robot or field inspection needed |
| `!alliance` | Broadcast / DM | Gold — Sparkle | `0` | Send rep for Alliance Selection |
| `!meeting` | Broadcast | Blue — Pulse | `0` | Drivers' meeting / opening ceremonies |
| `!delay` | Broadcast | Amber — Blink | `0` | Field reset / match hold |
| `!award` | Broadcast | Rainbow | `0` | Awards / closing ceremonies |
| `!test` | Broadcast | Rainbow | `10s` | Morning radio & LED check |
| `!standby` | DM / Broadcast | Dim Green (10% brightness) | `0` | Unit powered & online indicator |
| `!clear` / `!off` | DM / Broadcast | Off | `0` | Turn LEDs off |
