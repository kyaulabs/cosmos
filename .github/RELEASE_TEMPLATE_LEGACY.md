<h1 align="center">
  <picture>
    <source media="(prefers-color-scheme: light)" srcset="https://raw.githubusercontent.com/kyaulabs/cosmos/{{LIGHT_REF}}/.github/media/COSMOS-light.svg">
    <img src="https://raw.githubusercontent.com/kyaulabs/cosmos/v{{VERSION}}/prototypes/native/art/COSMOS.svg" width="473" alt="COSMOS">
  </picture>
</h1>

## ✨ Highlights

{{HIGHLIGHTS}}

## 🚀 Features

{{FEATURES}}

## 📦 Downloads

| Platform | Channel | File |
| --- | --- | --- |
| Windows x64 | {{CHANNEL}} | [`COSMOS.exe`](https://github.com/kyaulabs/cosmos/releases/download/v{{VERSION}}/COSMOS.exe){{LINUX_ROW}} |

{{PACKAGING}}

## 🛠️ Installation and upgrade

{{UPGRADE}}

On Windows, download the executable and run the following command in PowerShell from the download folder. Compare the result with the SHA-256 below before opening COSMOS.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\COSMOS.exe
```

```text
{{SHA256}}
```

{{LINUX_SETUP}}## 📚 Documentation

- [Setup, controls and tray badges](https://github.com/kyaulabs/cosmos/blob/v{{VERSION}}/prototypes/native/README.md)
- [Monitoring behavior and project plan](https://github.com/kyaulabs/cosmos/blob/v{{VERSION}}/docs/plan.md)

## ⚠️ Compatibility and known limitations

{{SSH}} Select **fish** (default) or **bash** in Settings. Arch repository checks require `checkupdates` from `pacman-contrib` on the monitored server. A YubiKey that requires a touch for each login may interrupt unattended checks.

## 🔒 Security and privacy

COSMOS leaves private keys and PINs with your SSH setup. The signed Git tag identifies the source revision. The Windows executable has no Authenticode signature.

## ✅ Validation

The [release workflow]({{CHECKS}}) checks the signed tag, {{VALIDATION}}

## 📜 Changelog

### [💾](https://github.com/kyaulabs/cosmos/releases/tag/v{{VERSION}}) [{{VERSION}}]({{CHANGES_URL}})

{{COMMITS}}
