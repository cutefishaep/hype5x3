# tools/

Installer opsional pasca-instalasi untuk **Axioo HYPE 5 AMD X3**.

> **Catatan Wi-Fi:** Wi-Fi Realtek (`10ec:c822`) sekarang sudah berjalan secara native melalui `AirPortRTW.kext` di dalam `EFI/OC/Kexts`, sehingga installer Feixiao/Starskiff (`rtw88ctl`) tidak diperlukan lagi.

## Struktur

```text
tools/
├── Install Audio Driver.tool   # Installer VoodooHDA.kext ke /Library/Extensions
└── bin/
    └── VoodooHDA.kext
```

## Cara Install Audio (Opsional)

1. Buka folder `tools/` di Finder.
2. Double-click **`Install Audio Driver.tool`**.
3. Masukkan password `sudo` saat diminta.
4. **Restart** macOS setelah selesai.
