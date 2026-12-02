# Nemo on MetroStore: listing kit

Everything MetroStore needs to list Nemo, in one place.

## How MetroStore works (checked 2026-12-02)

- **The store is the MetroStoreUWP app** by jan.exe (`janex-sagu` on GitHub). Landing page: [metrostore.github.io](https://metrostore.github.io).
- **The catalog is a Blogger blog**, `metrostorewp.blogspot.com` (also `metrostore.my.id`). The app reads its JSON feed
  and labels (Apps, Games, Astoria). Each app is a post that the developer writes by hand.
- **New apps are announced** on the Telegram channel [@MetroStoreUWP](https://t.me/MetroStoreUWP), in this format:
  name, publisher, version, size, description. Community ports and homebrew apps get listed too.
- **No submission form, issue tracker or guide exists.** The app's About page has two buttons: "Telegram Channel"
  (`t.me/MetroStoreUWP`) and "My Telegram" (`t.me/lord_janex`, the developer).
- **So the request is a Telegram message to [@lord_janex](https://t.me/lord_janex).** The text is in [`MESSAGE.md`](MESSAGE.md).
  Rod sends it from his own Telegram.

Found by reading the MetroStoreUWP 1.6.0.0 appx (URLs in `MetroStoreUWP.dll`) and the channel's public page.
An issue opened by mistake on `janex-sagu/MetroStore` (#1) was closed: that repo is only the landing page.

## Listing

| Field | Value |
|---|---|
| Name | Nemo |
| Publisher | ro2342 (`CN=ro2342`) |
| Category | Internet / Browsers |
| Package | `Nemo_ARM.appx` (ARM32, ~105 MB) + `Nemo.cer` |
| Download (always the latest) | https://github.com/ro2342/nemo-w10m/releases/latest/download/Nemo_ARM.appx |
| Certificate | https://github.com/ro2342/nemo-w10m/releases/latest/download/Nemo.cer |
| Version | see [Releases](https://github.com/ro2342/nemo-w10m/releases/latest) (`155.0.1.x`) |
| Minimum OS | Windows 10 Mobile 1511 (10.0.10586) |
| Requirements | Developer mode, interop unlock (restricted capability `codeGeneration` for the JIT) |
| Languages | English, Portuguese, Spanish, Russian, Indonesian, German |
| Source | https://github.com/ro2342/nemo-w10m (GPL-3.0 shell, MPL-2.0 engine changes) |
| Icon | [`icon-300.png`](icon-300.png), [`icon-150.png`](icon-150.png) (transparent) |
| Screenshots | [`../screenshots/store.jpg`](../screenshots/store.jpg), [`../screenshots/instagram.jpg`](../screenshots/instagram.jpg) (720×1280) |

## Short description
A modern web browser for Windows 10 Mobile: Firefox's Gecko 155 engine with a Firefox for Android–style interface.

## Long description
Nemo brings today's web back to Windows 10 Mobile. It runs the Gecko engine from Firefox 155 with the JIT enabled,
so modern sites that Edge can no longer open load again.

- Address bar at the bottom, tab grid with thumbnails, ⋮ menu, home page with your top sites
- Install extensions from addons.mozilla.org (uBlock Origin and others)
- Search engine of your choice, tracking protection, private browsing, clear data
- Light and dark theme that follow the phone
- Interface in English, Portuguese, Spanish, Russian, Indonesian and German

Requires developer mode and interop unlock. Install `Nemo.cer` first (Local Machine → Trusted People), then the appx.
Nemo is not affiliated with Mozilla.

## Before posting
- [x] Rod confirmed the latest release installs and opens on the Lumia 950 XL (155.0.1.31)
- [x] Search and address entry work from Nemo's bar (fixed in 155.0.1.28)
- [x] Known issue listed in the main README: engine search suggestions don't show yet
- [ ] Rod sends [`MESSAGE.md`](MESSAGE.md) to @lord_janex on Telegram, attaching `icon-300.png` and the two screenshots
