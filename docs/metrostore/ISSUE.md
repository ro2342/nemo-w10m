Title: App request: Nemo, a Gecko (Firefox 155) browser for Windows 10 Mobile

Hi! I'd like to ask you to add **Nemo** to MetroStore.

<p align="center"><img src="https://raw.githubusercontent.com/ro2342/nemo-w10m/master/docs/metrostore/icon-150.png" width="100"></p>

**Nemo** is a web browser for Windows 10 Mobile. It runs the Gecko engine from Firefox 155 with the JIT enabled, with
a Firefox for Android–style interface: address bar at the bottom, tab grid, extensions from addons.mozilla.org,
light/dark theme, and an interface in English, Portuguese, Spanish, Russian, Indonesian and German.

- **Package (ARM32):** https://github.com/ro2342/nemo-w10m/releases/latest/download/Nemo_ARM.appx
- **Certificate:** https://github.com/ro2342/nemo-w10m/releases/latest/download/Nemo.cer (Local Machine → Trusted People)
- **Source:** https://github.com/ro2342/nemo-w10m
- **Requirements:** developer mode and interop unlock. The app declares the restricted capability `codeGeneration`,
  which the JIT needs, so it suits MetroStore's users, who already have interop unlock.
- **Tested on:** Lumia 950 XL (155.0.1.31).
- **Known issue:** the search engine's own suggestions don't show in the address editor yet (history and
  bookmark suggestions do, and searching works).

Screenshots:

<p>
<img src="https://raw.githubusercontent.com/ro2342/nemo-w10m/master/docs/screenshots/store.jpg" width="240">
<img src="https://raw.githubusercontent.com/ro2342/nemo-w10m/master/docs/screenshots/instagram.jpg" width="240">
</p>

The download links always point to the latest release, so you can mirror whichever version you prefer. Thanks for
keeping Windows 10 Mobile alive!
