# 🦆 Pico Ducky v2: Dual-Mode HID Injector & Flash Storage Platform

Pico Ducky v2 is an advanced, siber-security focused embedded platform developed for the **Raspberry Pi Pico (RP2040)**. Utilizing the standard open-source **TinyUSB stack**, this project configures the microcontroller as a unified **Composite USB Device**, emulating both a high-speed Human Interface Device (HID Keyboard) and a Mass Storage Class (MSC USB Drive) concurrently.

The system features a custom script interpreter tailored for keystroke injection attacks (BadUSB), complete with native Turkish-Q keyboard descriptor mapping, an atomic flash memory filesystem backend, and a hidden siber-defense mechanism toggled via physical host-to-device keyboard LED status synchronization.

---

## 🏗️ Technical Architecture

The firmware splits its operations into two dynamic runtime profiles managed through standard USB Endpoint pooling:


```

```
              +-----------------------------------+
              |      RP2040 Embedded Firmware     |
              +-----------------------------------+
                                |
        +-----------------------+-----------------------+
        |                                               |
        v                                               v

```

+-----------------------+                       +-----------------------+
|  Mass Storage (MSC)   |                       | Human Interface (HID) |
+-----------------------+                       +-----------------------+
| - 1.5MB On-Board Flash|                       | - TR-Q Scancode Mapper|
| - Safely Erases 4KB   |                       | - Script Parser Core  |
| - Toggled via Host    |                       | - 5ms Stable Press Delay
|   Lock Event Sequence |                       |   (Anti-Ghosting)     |
+-----------------------+                       +-----------------------+

```

1. **Keystroke Injection Engine (`main.cpp`):** Parses scripts retrieved directly from specific XIP memory blocks, executing automated keystrokes with deterministic anti-ghosting delays (`WRITE_SPEED`).
2. **Direct Flash Filesystem Controller (`msc_disk.cpp`):** Reserves a hard-allocated `1.5 MB` boundary at the end of the Pico’s onboard flash storage, translating low-level SCSI commands directly into safe hardware page modifications.

---

## 🚀 Key Engineering Features

### 1. Hardcore Turkish-Q HID Layout Scancode Mapping
Standard keystroke injection tools assume a US-English host mapping, which causes failure on target systems with localized keyboard configurations. 
* **Scancode Translation:** Pico Ducky v2 solves this by manually overriding the translation table (`charToHid`). Characters like `ç`, `ğ`, `ı`, `ş`, `ü`, `ö`, and symbols (`"`, `\`, `|`) are cross-mapped directly into the host machine's hardware input scan register indices.
* **Numpad Fallback Alignment:** Operational math operators (`+`, `-`, `*`, `/`) are systematically forced onto virtual **Numpad Scancodes** to prevent layout mutation and ensure syntax integrity in target terminal environments.

### 2. Interrupt-Safe Atomic Flash Sector Programming
Writing data blocks into raw NOR Flash storage over memory-mapped interfaces (XIP) requires absolute atomic stability.
* **4KB Buffer Isolation:**NOR flash cannot overwrite bits without prior clearing. The MSC controller isolates target sectors via a temporary 4KB block buffer (`FLASH_SECTOR_SIZE`), fetches existing configurations, injects incoming block buffers, and commits operations safely.
* **Interrupt Masking:** To prevent execution panics during hardware programming cycles, the firmware masks and disables peripheral hardware interrupts (`save_and_disable_interrupts`) explicitly before executing `flash_range_erase` and `flash_range_program`.

### 3. Stealth Siber Defense Mechanism (Host-to-Device Toggling)
To maintain an undetectable footprint, the virtual USB drive hosting your weaponized injection payload must remain hidden under normal operating conditions.
* **Output Report Tracking:** The device listens to asymmetric host output reports (`tud_hid_set_report_cb`) tracking status modification flags (`KEYBOARD_LED_NUMLOCK`).
* **Dynamic Maintenance Lock:** Rapidly hitting the NumLock/ScrollLock key 5 times within a 1-second timeout envelope switches the runtime variable state (`maintenance_mode`). Once triggered, the unit signals `tud_msc_test_unit_ready_cb` to safely mount or completely unmount the on-board file systems block devices on the host OS on-the-fly.

---

## 📝 Supported Ducky Script Commands

The customized lightweight tokenizer interprets standard Ducky Script lines stored inside the local flash boundaries:

| Command | Action Description |
| :--- | :--- |
| `REM` | Comments out lines; completely bypassed by the compiler pipeline. |
| `DELAY [ms]` | Temporarily pauses execution strings to match host thread responses. |
| `STRING [...]` | Injects raw text lines passing them natively into the TR-Q modifier mapper. |
| `ENTER` | Fires a physical hardware carriage return (`HID_KEY_ENTER`). |
| `GUI` / `WINDOWS` | Emulates the left OS system Super/Meta key. Supports combos (e.g. `GUI r` launches Run). |

---

## 🛠️ Compilation & Deployment Instructions

### Prerequisites
Ensure you have the official Raspberry Pi Pico SDK installed and properly linked inside your environment parameters:

```bash
export PICO_SDK_PATH=/path/to/pico-sdk

```

### Build Pipeline

1. Clone the repository stack:
```bash
git clone [https://github.com/your-username/pico-ducky-v2.git](https://github.com/your-username/pico-ducky-v2.git)
cd pico-ducky-v2

```


2. Setup the build tree structures via CMake:
```bash
mkdir build
cd build
cmake ..
make -j4

```


3. Flash the compiled output `pico_ducky_v2.uf2` file onto your RP2040 unit in Bootloader mode.

---

## 🔒 Security & Educational Disclaimer

This project is an engineering portfolio item designed purely for research, hardware interaction studies, white-hat penetration testing, and academic infrastructure evaluation. Unsanctioned utilization of BadUSB emulation frameworks against un-authorized computing infrastructure constitutes a direct legal violation. The authors assume absolute zero liability for negative systemic execution footprints or damages.
