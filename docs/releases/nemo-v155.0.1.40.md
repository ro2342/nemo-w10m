Nemo 155.0.1.40 for Windows 10 Mobile, ARM. Engine: gecko-w10m v155.0.1.186. Install steps are in `INSTALL.txt`.

**Requirements:** Windows 10 Mobile 1703 (15063) or newer, interop unlock, `Nemo.cer` trusted once (Local Machine → Trusted People).

**Changes since 155.0.1.36**

Settings
- Settings → Search engine no longer opens a blank page. If the list cannot be read it says "No search engine available" and shows the real error, so it can be reported.

Languages
- The interface is now also in Turkish (English, Portuguese, Spanish, Russian, Indonesian, German and Turkish in total), picked from the phone's first language.
- The download page (https://ro2342.github.io/nemo-w10m/) has the same 7 languages.

Tabs and memory
- Nemo discards background tabs: at most 3 tabs stay loaded (the open one and the 2 most recent), and each low-memory notice from the phone discards one more. Discarded tabs stay in the tab tray and reload when opened. This is meant to stop the app closing after a few news pages in new tabs. Sound-playing tabs and sites pinned to Start are never discarded. `nemo.tabs.maxLoaded` in about:config changes the number (0 turns it off).

Video
- YouTube and other video: ceiling of 720p at 30 fps on every phone (it was only applied to phones with 1.5 GB or less), and the H.264 decoder runs without low-latency mode. Both aim at the flicker and shaking of video on Lumias; the cause is in the engine, so this is a mitigation and may not remove it completely.

Known issues
- Search suggestions from the search engine do not appear in the address bar yet.
