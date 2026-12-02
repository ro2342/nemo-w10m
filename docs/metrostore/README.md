# Nemo on MetroStore: listing kit

Everything MetroStore needs to list Nemo, in one place. MetroStore
([metrostore.github.io](https://metrostore.github.io)) is curated by hand by its maintainer
(`janex-sagu`), who uploads each app to [`janex-sagu/metro-store-files`](https://github.com/janex-sagu/metro-store-files).
There is no submission form: the request goes as an issue on
[`janex-sagu/MetroStore`](https://github.com/janex-sagu/MetroStore/issues). The text to post is in [`ISSUE.md`](ISSUE.md).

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
- [x] Rod approved posting (2026-12-02)

## Where it was posted
There is no other channel: the MetroStore repo has no issue template, no README and no contributing guide, and
`metro-store-files` only holds the store's own update file. The request went as an issue on `janex-sagu/MetroStore`.
