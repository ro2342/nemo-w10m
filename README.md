<p align="center"><img src="nemo/nemo-logo.png" width="160" alt="Nemo"></p>

# Nemo

**Nemo** is a web browser for **Windows 10 Mobile** (Lumia, ARM32). It runs the **Gecko engine from Firefox 155.0.1**
with the JIT enabled, and its interface is a native XAML rebuild of Firefox for Android (Fenix).

> **Built on [Computershik73's gecko-w10m](https://github.com/Computershik73/gecko-w10m).** Porting Gecko to UWP and
> Windows 10 Mobile, with the JIT, is Computershik73's work, and Nemo runs that engine build unchanged. The original port keeps the
> desktop Firefox interface adapted for phones by postmarketOS; Nemo is a variant that swaps it for a native
> Fenix-style interface. If you prefer the original, use [gecko-w10m](https://github.com/Computershik73/gecko-w10m).

Found a bug or want something? [Open an issue](https://github.com/ro2342/nemo-w10m/issues/new/choose).

<p align="center">
  <img src="docs/screenshots/store.jpg" width="300" alt="Nemo showing a store website on a Lumia 950 XL">
  &nbsp;
  <img src="docs/screenshots/instagram.jpg" width="300" alt="Nemo showing an Instagram profile on a Lumia 950 XL">
</p>

> Nemo is not affiliated with Mozilla. "Firefox" is a trademark of the Mozilla Foundation.

## Download

**https://ro2342.github.io/nemo-w10m/**

The page links the certificate (`Nemo.cer`) and the package (`Nemo_ARM.appx`). Every version is also listed under
[Releases](https://github.com/ro2342/nemo-w10m/releases).

### Requirements
- Windows 10 Mobile with **Developer mode** and **interop unlock**. The app declares restricted capabilities
  (`codeGeneration`, which the JIT needs).
- An ARM32 phone. Tested on a Lumia 950 XL.

### Install
1. Install `Nemo.cer` (store location *Local Machine → Trusted People*).
2. Install `Nemo_ARM.appx`.
3. Nemo has its own identity (`Nemo` / `CN=ro2342`), so it installs **next to** the original Gecko app instead of
   replacing it.

### "Access is denied" when updating
Windows can't replace Nemo's files while Nemo is still running, or while the installer was opened from inside Nemo.
1. Close Nemo: hold the Back key, then swipe Nemo's card down (or tap its ×).
2. Open the new `Nemo_ARM.appx` from the **Files** app (`Downloads\Nemo`), not from Nemo's downloads list.
3. If it still fails, restart the phone and install again.

## Features

| Area | What it does |
|---|---|
| **Toolbar** | Address bar at the bottom, like Fenix: lock icon, tab counter, ⋮ menu. Hidden in fullscreen. |
| **Address editor** | Suggestions from history and bookmarks as you type; searches with the default engine. |
| **Home page** | Top sites and recently visited, with icons. |
| **Tabs** | Grid with thumbnails, new tab, close. |
| **⋮ menu** | Back, forward, reload, bookmark, new tab, bookmarks, history, downloads, extensions, find in page, desktop site, settings. |
| **Settings** | Search engine, tracking protection (standard/strict), font size, always use private browsing, clear data, theme (system/light/dark). |
| **Extensions** | Search and install from addons.mozilla.org (API v5), review permissions before installing, enable/disable, remove, open options and the extension's button. |
| **Theme** | Follows the phone's light/dark setting, with Fenix's Acorn colors. |
| **Lightweight** | Pocket, telemetry, Normandy, ML, shopping and activity-stream turned off. Default font Segoe UI 18px. |

## Known issues

- **Search suggestions from the engine don't show yet.** The address editor suggests sites from your history and
  bookmarks, but not the search engine's own suggestions (e.g. "recipe for b" → "recipe for banana bread"). The
  request goes through Firefox's `SearchSuggestionController`, and on the phone nothing comes back yet. Searching
  itself works.

## Languages

| Part | Languages |
|---|---|
| **Nemo's own interface** (toolbar, menu, tabs, settings, extensions screens) | **English, Portuguese, Spanish, Russian, Indonesian, German and Turkish**, picked from the phone's first language. Any other language falls back to English. |
| **Firefox's internal pages and dialogs** (about: pages, downloads, prompts) | Follows the phone's first language. Nemo installs the matching Firefox language pack from addons.mozilla.org on first run. |
| **Websites** | Receive the phone's language list (`Accept-Language`). |

To add a language: one more column in `app/GeckoW10m/client/NemoStrings.h` and in the `TOASTS` table of
`nemo/chrome/nemo-ui.js`.

## How it works

```
┌──────────────── Gecko.exe (UWP shell, C++/WinRT) ─────────────────┐
│  FenixUi.cpp  →  XAML interface (toolbar, menu, tabs, screens)    │
│        │  "nemo.*" JSON                ▲                           │
│        ▼  observer gecko-w10m-bridge-reply   observer gecko-w10m-bridge
│  ┌──────────────────── Gecko engine (xul.dll) ────────────────┐   │
│  │  nemo-ui.js (chrome)  ↔  gBrowser, Places, Search, Add-ons  │   │
│  │  browser.xhtml hidden ([nemo-native]), content area only    │   │
│  └─────────────────────────────────────────────────────────────┘   │
└───────────────────────────────────────────────────────────────────┘
```

- **Native interface:** `app/GeckoW10m/client/FenixUi.cpp`. Acorn icons (MPL-2.0) live in `client/AcornIcons.h`.
- **Bridge:** Nemo reuses the JSON bridge that upstream already had (`DrmBridge`). `nemo.*` messages go to
  `nemo/chrome/nemo-ui.js`, which runs in Gecko's chrome. The protocol is documented at the top of that file.
- **`browser.xhtml` is still loaded,** because tabs and WebExtensions depend on it, but it is hidden
  (`nemo/chrome/fenix.css`).
- **Prefs:** `nemo/prefs/*.js` are joined into `browser/defaults/preferences/0-nemo.js`.

### Layout
```
app/GeckoW10m/        UWP shell (C++/WinRT): MainPage, client/FenixUi, engine/gecko_bootstrap
  └─ engine/gecko_abi.h   Gecko ABI declared by hand (builds the shell without the engine headers)
nemo/                 Nemo's own files: chrome (nemo-ui.js, fenix.css), prefs, logo, INSTALL.txt
vendor/               mobile-config-firefox (postmarketOS theme + autoconfig)
tools/ci-build-shell.sh   the CI build
docs/, mozconfig/, patches/, engine/   inherited from upstream (the engine port)
```

## Build

### On GitHub Actions (how Nemo is built)
The CI **does not compile the engine**. It:
1. Downloads upstream's `v155.0.1.186` appx, which already contains the compiled engine (`xul.dll`, `omni.ja`).
2. Compiles only the shell, with MSVC ARM32 and clang-cl.
3. Adds Nemo's files.
4. Generates `resources.pri`, packs and signs.

Every push to `master` publishes a release (`v155.0.1.<run>`). `dev/**` branches build without publishing.
A build takes about 6 minutes.

Required secrets: `NEMO_PFX_BASE64` and `NEMO_PFX_PASSWORD` (signing certificate `CN=ro2342`).

### Full engine (local)
To change the engine's C++, follow upstream's process: VS 2022 17.14 with the ARM32 tools, SDK 10.0.22621, LLVM,
MozillaBuild, Rust nightly, then `bash tools/build-all.sh`. Details are in the
[gecko-w10m README](https://github.com/Computershik73/gecko-w10m#build) and in [`docs/PORTING-W10M.md`](docs/PORTING-W10M.md).

## Credits and license

- **Gecko engine port to UWP / Windows 10 Mobile (JIT included): [Computershik73](https://github.com/Computershik73), [gecko-w10m](https://github.com/Computershik73/gecko-w10m).** Nemo uses that engine build (`Gecko_155.0.1.186_ARM.appx`) as is.
- Theme and autoconfig: [mobile-config-firefox](https://gitlab.postmarketos.org/postmarketOS/mobile-config-firefox) (postmarketOS).
- Acorn icons: Mozilla, MPL-2.0.

Shell code: GPL-3.0. Gecko modifications (`patches/`, the engine branch): MPL-2.0.
