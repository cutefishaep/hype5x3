# Axioo HYPE 5 AMD X3 - OpenCore EFI

OpenCore `1.0.8` EFI configuration for **Axioo HYPE 5 AMD X3** (AMD Ryzen 5 3500U / Radeon Vega 8), configured for **macOS Monterey 12 through Tahoe 26** and currently verified on **macOS Tahoe 26.7.1 (`25G241`)**.

[English](#english) • [Bahasa Indonesia](#bahasa-indonesia)

---

## English

### Hardware Specifications

| Component | Details |
| :--- | :--- |
| **Model** | Axioo HYPE 5 AMD X3 |
| **CPU** | AMD Ryzen 5 3500U (Picasso, 4C/8T) |
| **iGPU** | AMD Radeon Vega 8 |
| **Wi-Fi / Bluetooth** | Realtek RTL8822CE/CU (PCI `10ec:c822` / USB BT `0bda:c822`) |
| **Keyboard** | Internal PS/2 (`MSFT0001` / `PNP0303`) |
| **Touchpad** | I2C-HID PixArt (`093a:0255`) |
| **Audio** | AMD HDA (`1022:15e3`) |
| **Bootloader** | OpenCore `1.0.8` (`REL-108`) |
| **SMBIOS** | `MacBookPro16,2` |
| **macOS Compatibility** | Configured for Monterey `12` to Tahoe `26` (verified on Tahoe `26.7.1` `25G241`; full Wi-Fi + [Axioo Panel](https://github.com/cutefishaep/AxiooPanel) from Ventura `13+`) |

---

### Status

#### Working

| Feature | Implementation / Notes |
| :--- | :--- |
| **Graphics Acceleration** | `NootedRed.kext` (`0.9.0`) with `-NRedDisplayFix -NRedVideoFix` |
| **Display Brightness** | `SSDT-PNLF.aml`, `SSDT-ALS0.aml`, `BrightnessKeys.kext` |
| **Wi-Fi (Native)** | `AirPortRTW.kext` (`1.3.0`, `MinKernel 21.0.0`) + OCLP legacy stack (`IOSkywalkFamily`, `IO80211FamilyLegacy`, `AMFIPass`, auto-enabled on `MinKernel 23.0.0` Sonoma 14+); managed directly in macOS Wi-Fi settings |
| **Bluetooth (Internal)** | `RealtekBluetoothFirmware.kext` (`1.0.2`) + custom-patched [`BlueToolFixup.kext`](https://github.com/cutefishaep/BrcmPatchRAM) (`2.7.3`) + NVRAM Bluetooth properties, mapped as Internal (`255`) in `UTBMap.kext` |
| **S3 Sleep & Wake** | `SSDT-GPRW.aml` (`GPRW` → `XPRW`) + `AMDSleepFix.kext` (`2.1.1`) to prevent AMD Picasso `XHC1` / GPE 25 instant wake; wakes cleanly via power button or lid open |
| **Internal Keyboard** | Custom-patched [`VoodooPS2Controller.kext`](https://github.com/cutefishaep/VoodooPS2) (`2.3.8`) + `VoodooPS2Keyboard.kext` (remains functional after S3 sleep/wake) |
| **Touchpad** | `VoodooI2C.kext` (`2.9.1`) + `VoodooI2CHID.kext` (GPIO interrupt mode) |
| **USB Ports** | `USBToolBox.kext` (`1.2.0`) + custom `UTBMap.kext` (`1.1`, Tahoe-compatible): `XHC0` (8 ports) and `XHC1` (3 ports), with internal Bluetooth, webcam hub, and card reader hub set to Internal (`255`) |
| **Battery & CPU Power** | `SMCBatteryManager`, `AMDRyzenCPUPowerManagement`, `SMCAMDProcessor`, `ForgedInvariant`, plus optional [Axioo Panel](https://github.com/cutefishaep/AxiooPanel) menu bar app for OEM power profiles (10 W / 12 W / 15 W / 30 W) |
| **Storage & USB Tethering** | `NVMeFix.kext`, `HoRNDIS.kext` |
| **Internal Audio** | `VoodooHDA.kext` (optional post-install via `tools/Install Audio Driver.tool`) |

#### Limitations / Known Issues

- **AirDrop, Handoff, Continuity:** Not supported (requires an Apple/Broadcom Wi-Fi/BT card).
- **Native Audio (`AppleALC`):** Not supported on this codec/controller; internal audio relies on `VoodooHDA.kext`, or use USB/Bluetooth audio.
- **Hibernation (S4):** Not supported. Use standard S3 sleep instead.
- **Bluetooth after warm reboot from another OS:** If Bluetooth does not appear after restarting from Windows/Linux, perform a full **Shut Down** (~10 seconds) and power on again (cold boot).
- **Occasional I2C touchpad boot timeout:** Rarely, the I2C touchpad may time out during boot; a cold boot restores GPIO mode.

---

### Custom Fixes Included

Source files are provided under [`source/`](./source/) for transparency and rebuilding:

- [`source/ACPI/SSDT-GPRW.dsl`](./source/ACPI/SSDT-GPRW.dsl): Returns `{ 0x6D, Zero }` for `GPRW` on Darwin (paired with the `GPRW` → `XPRW` patch) and adds `_S3W`/`_DSW`/`_PS0`/`_PS3` to `GP17`, `XHC0`, and `XHC1` to clear PCI PME flags and set `\PEWD = 1`.
- [`source/AMDSleepFix/`](./source/AMDSleepFix/): Lightweight IOKit kext (`AMDSleepFix.kext` `2.1.1`) that applies `kPCIPMCSPMEDisableInS3` to `XHC0`/`XHC1`/`GP17`, clears `XHC1` `PME_En`/`PME_Status`, masks AMD FCH `GPE 25` and `GPE 8` before S3 entry, exposes sleep/wake hardware register telemetry in `ioreg`, and provides `AxiooPanelUserClient` for OEM `EC0.LITS` power profiles (paired with [Axioo Panel](https://github.com/cutefishaep/AxiooPanel)). Can disable sleep fix with boot-arg `-amdsleepfixoff`.
- **[`VoodooPS2Controller.kext`](https://github.com/cutefishaep/VoodooPS2) (custom build `2.3.8`)**: Keeps PS/2 keyboard clock/IRQ enabled across S3 sleep, restores command byte + IRQ1 on wake, and enables the 10ms watchdog fallback so the internal keyboard works reliably after S3 wake.
- **[`BlueToolFixup.kext`](https://github.com/cutefishaep/BrcmPatchRAM) (custom build `2.7.3`)**: Adds APFS `_apfs_vnop_verify` integrity rescue (chained via `routeMultipleLong` for compatibility with `NootedRed`) and `_cs_validate_page` revalidation rescue for in-memory patched `/usr/sbin/bluetoothd` pages, preventing `SIGBUS` (`apfs_pagein error 94`) and `SIGKILL` crashes when connecting Bluetooth devices on macOS Tahoe. Can disable APFS hook via `-btlfxnoapfs` and optionally enable A2DP Read Clock bypass via `-btlfxa2dpcheck`.

---

### Setup & Post-Install

1. **Generate your own SMBIOS (`MacBookPro16,2`)** using [GenSMBIOS](https://github.com/corpnewt/GenSMBIOS) and replace the placeholder `MLB`, `ROM`, `SystemSerialNumber`, and `SystemUUID` in `EFI/OC/config.plist`.
2. **BIOS settings:**
   - Enable: `UEFI Boot Mode`, `AHCI` (if present)
   - Disable: `Secure Boot`, `Fast Boot`, `Wake on PCI-E` (if present)
3. **Install Internal Audio (optional):**
   - Run `tools/Install Audio Driver.tool` to install `VoodooHDA.kext` to `/Library/Extensions`, then reboot.
4. **Wi-Fi & Bluetooth:** No extra user-space daemon is required; manage both directly from macOS System Settings.

---

### Repository Structure

```text
.
├── EFI/
│   ├── BOOT/
│   └── OC/
│       ├── ACPI/          # SSDTs (including merged SSDT-GPRW.aml)
│       ├── Drivers/       # OpenCore UEFI drivers
│       ├── Kexts/         # Kernel extensions (including UTBMap, AirPortRTW, AMDSleepFix)
│       ├── Resources/     # OpenCanopy assets
│       ├── OpenCore.efi
│       └── config.plist   # Sanitized OpenCore config (placeholder SMBIOS)
├── source/
│   ├── ACPI/              # SSDT-GPRW.dsl
│   └── AMDSleepFix/       # AMDSleepFix.kext C++ source
├── tools/                 # Optional VoodooHDA installer
└── docs/                  # Reference screenshots
```

---

### References

- [Dortania OpenCore Install Guide (AMD)](https://dortania.github.io/OpenCore-Install-Guide/)
- [NootedRed](https://github.com/ChefKissInc/NootedRed)
- [USBToolBox](https://github.com/USBToolBox/kext)
- [VoodooI2C](https://github.com/VoodooI2C/VoodooI2C)
- [VoodooPS2](https://github.com/acidanthera/VoodooPS2) (fork: [cutefishaep/VoodooPS2](https://github.com/cutefishaep/VoodooPS2))
- [BrcmPatchRAM / BlueToolFixup](https://github.com/acidanthera/BrcmPatchRAM) (fork: [cutefishaep/BrcmPatchRAM](https://github.com/cutefishaep/BrcmPatchRAM))
- [SMCAMDProcessor / AMDRyzenCPUPowerManagement](https://github.com/trulyspinach/SMCAMDProcessor)
- [Axioo Panel](https://github.com/cutefishaep/AxiooPanel) (companion menu bar power profile utility for Axioo HYPE 5 AMD X3)

---

## Bahasa Indonesia

### Spesifikasi Hardware

| Komponen | Detail |
| :--- | :--- |
| **Model** | Axioo HYPE 5 AMD X3 |
| **CPU** | AMD Ryzen 5 3500U (Picasso, 4C/8T) |
| **iGPU** | AMD Radeon Vega 8 |
| **Wi-Fi / Bluetooth** | Realtek RTL8822CE/CU (PCI `10ec:c822` / USB BT `0bda:c822`) |
| **Keyboard** | Internal PS/2 (`MSFT0001` / `PNP0303`) |
| **Touchpad** | I2C-HID PixArt (`093a:0255`) |
| **Audio** | AMD HDA (`1022:15e3`) |
| **Bootloader** | OpenCore `1.0.8` (`REL-108`) |
| **SMBIOS** | `MacBookPro16,2` |
| **macOS Diuji / Didukung** | Dikonfigurasi untuk Monterey `12` s/d Tahoe `26`, diverifikasi di macOS Tahoe `26.7.1` (`25G241`); dukungan penuh + [Axioo Panel](https://github.com/cutefishaep/AxiooPanel) mulai Ventura `13+` |

---

### Status Fitur

#### Berfungsi

| Fitur | Implementasi / Catatan |
| :--- | :--- |
| **Akselerasi Grafis** | `NootedRed.kext` (`0.9.0`) dengan boot-arg `-NRedDisplayFix -NRedVideoFix` |
| **Kecerahan Layar** | `SSDT-PNLF.aml`, `SSDT-ALS0.aml`, `BrightnessKeys.kext` |
| **Wi-Fi (Native)** | `AirPortRTW.kext` (`1.3.0`, `MinKernel 21.0.0`) + stack legacy OCLP (`IOSkywalkFamily`, `IO80211FamilyLegacy`, `AMFIPass`, aktif otomatis mulai `MinKernel 23.0.0` Sonoma 14+); langsung lewat pengaturan Wi-Fi macOS |
| **Bluetooth (Internal)** | `RealtekBluetoothFirmware.kext` (`1.0.2`) + build khusus [`BlueToolFixup.kext`](https://github.com/cutefishaep/BrcmPatchRAM) (`2.7.3`) + properti NVRAM Bluetooth, sudah dipetakan sebagai Internal (`255`) di `UTBMap.kext` |
| **Sleep S3 & Wake** | `SSDT-GPRW.aml` (`GPRW` → `XPRW`) + `AMDSleepFix.kext` (`2.1.1`) untuk mengatasi instant wake AMD Picasso `XHC1` / GPE 25; bangun normal lewat tombol power atau buka lid |
| **Keyboard Internal** | Build khusus [`VoodooPS2Controller.kext`](https://github.com/cutefishaep/VoodooPS2) (`2.3.8`) + `VoodooPS2Keyboard.kext` (tetap berfungsi setelah bangun dari S3 sleep) |
| **Touchpad** | `VoodooI2C.kext` (`2.9.1`) + `VoodooI2CHID.kext` (mode interupsi GPIO) |
| **Pemetaan Port USB** | `USBToolBox.kext` (`1.2.0`) + `UTBMap.kext` custom (`1.1`, kompatibel Tahoe): `XHC0` (8 port) & `XHC1` (3 port), dengan Bluetooth, hub kamera, dan hub card reader diset Internal (`255`) |
| **Baterai & CPU** | `SMCBatteryManager`, `AMDRyzenCPUPowerManagement`, `SMCAMDProcessor`, `ForgedInvariant`, ditambah app menu bar opsional [Axioo Panel](https://github.com/cutefishaep/AxiooPanel) untuk 4 profil daya OEM (10 W / 12 W / 15 W / 30 W) |
| **Storage & Tethering** | `NVMeFix.kext`, `HoRNDIS.kext` (USB tethering Android) |
| **Audio Internal** | `VoodooHDA.kext` (opsional, install lewat `tools/Install Audio Driver.tool`) |

#### Keterbatasan / Catatan Penting

- **AirDrop, Handoff, Continuity:** Tidak berfungsi karena bukan chip Wi-Fi/BT Apple/Broadcom.
- **Audio Native (`AppleALC`):** Belum didukung pada controller audio ini; gunakan `VoodooHDA.kext` atau audio USB/Bluetooth.
- **Hibernasi (S4):** Tidak didukung. Gunakan sleep S3 biasa.
- **Bluetooth setelah warm reboot dari OS lain:** Jika Bluetooth tidak muncul setelah restart dari Windows/Linux, lakukan **Shut Down** sekitar 10 detik lalu nyalakan kembali (cold boot).
- **Touchpad I2C sesekali timeout saat boot:** Jarang terjadi, tetapi jika touchpad tidak merespons setelah restart, cold boot akan memulihkan mode GPIO.

---

### Perbaikan Khusus yang Disertakan

Source code perbaikan disertakan di folder [`source/`](./source/):

- [`source/ACPI/SSDT-GPRW.dsl`](./source/ACPI/SSDT-GPRW.dsl): Mengembalikan `{ 0x6D, Zero }` pada `GPRW` di Darwin (berpasangan dengan patch `GPRW` → `XPRW`) serta menambahkan `_S3W`/`_DSW`/`_PS0`/`_PS3` di `GP17`, `XHC0`, dan `XHC1` untuk mematikan flag PCI PME dan mengatur `\PEWD = 1`.
- [`source/AMDSleepFix/`](./source/AMDSleepFix/): Kext ringan (`AMDSleepFix.kext` `2.1.1`) yang menerapkan `kPCIPMCSPMEDisableInS3` pada `XHC0`/`XHC1`/`GP17`, membersihkan `PME_En`/`PME_Status` pada `XHC1`, mematikan mask `GPE 25` & `GPE 8` pada FCH AMD sebelum masuk S3, serta menyediakan `AxiooPanelUserClient` untuk profil daya OEM `EC0.LITS` (berpasangan dengan [Axioo Panel](https://github.com/cutefishaep/AxiooPanel)). Perbaikan sleep bisa dinonaktifkan lewat boot-arg `-amdsleepfixoff`.
- **[`VoodooPS2Controller.kext`](https://github.com/cutefishaep/VoodooPS2) (build khusus `2.3.8`)**: Mempertahankan clock/IRQ PS/2 saat sleep, memulihkan command byte + IRQ1 saat bangun, dan mengaktifkan watchdog fallback 10ms agar keyboard internal langsung bisa dipakai setelah S3 wake.
- **[`BlueToolFixup.kext`](https://github.com/cutefishaep/BrcmPatchRAM) (build khusus `2.7.3`)**: Menambahkan rescue verifikasi APFS (`_apfs_vnop_verify` lewat `routeMultipleLong` agar kompatibel dengan `NootedRed`) dan rescue revalidasi `_cs_validate_page` untuk halaman `/usr/sbin/bluetoothd` yang di-patch di memori, mengatasi crash `SIGBUS` (`apfs_pagein error 94`) / `SIGKILL` saat menghubungkan perangkat Bluetooth di macOS Tahoe (bisa dinonaktifkan dengan `-btlfxnoapfs`, serta mendukung `-btlfxa2dpcheck` opsional).

---

### Panduan Penggunaan

1. **Generate SMBIOS baru (`MacBookPro16,2`)** menggunakan [GenSMBIOS](https://github.com/corpnewt/GenSMBIOS), lalu ganti placeholder `MLB`, `ROM`, `SystemSerialNumber`, dan `SystemUUID` di `EFI/OC/config.plist`.
2. **Pengaturan BIOS:**
   - Aktifkan: `UEFI Boot Mode`, `AHCI` (jika ada)
   - Nonaktifkan: `Secure Boot`, `Fast Boot`, `Wake on PCI-E` (jika ada)
3. **Audio Internal (opsional):**
   - Jalankan `tools/Install Audio Driver.tool` untuk memasang `VoodooHDA.kext` ke `/Library/Extensions`, lalu restart.
4. **Wi-Fi & Bluetooth:** Sudah langsung berjalan native dari EFI tanpa aplikasi tambahan.

---

### Screenshot

| About / System | Desktop |
| :---: | :---: |
| ![About](./docs/About.png) | ![System](./docs/system-demo.png) |
