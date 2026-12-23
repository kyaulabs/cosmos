<p align="center"><img src="https://raw.githubusercontent.com/kyaulabs/cosmos/v{{VERSION}}/prototypes/native/art/COSMOS.svg" width="473" alt="COSMOS"></p>

# 🚀 COSMOS {{VERSION}}

## ✨ Highlights

{{HIGHLIGHTS}}

## 🚀 Features

{{FEATURES}}

## 📦 Downloads

| Platform | Channel | File |
| --- | --- | --- |
| Windows x64 | {{CHANNEL}} | [`COSMOS.exe`](https://github.com/kyaulabs/cosmos/releases/download/v{{VERSION}}/COSMOS.exe) |

The executable includes the artwork and C++ libraries. You can explore Demo without installing anything else.

## 🛠️ Installation and upgrade

{{UPGRADE}}

Download the executable and run the following command in PowerShell from the download folder. Compare the result with the SHA-256 below before opening COSMOS.

```powershell
Get-FileHash -Algorithm SHA256 -LiteralPath .\COSMOS.exe
```

```text
{{SHA256}}
```

## 📚 Documentation

- [Setup, controls and tray badges](https://github.com/kyaulabs/cosmos/blob/v{{VERSION}}/prototypes/native/README.md)
- [Monitoring behavior and project plan](https://github.com/kyaulabs/cosmos/blob/v{{VERSION}}/docs/plan.md)

## ⚠️ Compatibility and known limitations

Live SSH uses your MSYS2 installation and existing SSH agent. Select **fish** (default) or **bash** in Settings. Arch repository checks require `checkupdates` from `pacman-contrib` on the monitored server. A YubiKey that requires a touch for each login may interrupt unattended checks.

## 🔒 Security and privacy

COSMOS leaves private keys and PINs with your SSH setup. The signed Git tag identifies the source revision. The Windows executable has no Authenticode signature.

## ✅ Validation

The [release workflow]({{CHECKS}}) checks the signed tag, runs the Windows tests, renders offline previews and verifies the downloaded draft executable against the build's SHA-256 before publication.

## 📜 Changelog

### [💾](https://github.com/kyaulabs/cosmos/releases/tag/v{{VERSION}}) [{{VERSION}}]({{CHANGES_URL}})

{{COMMITS}}
