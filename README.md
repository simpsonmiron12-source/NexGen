# NexGen by OCR Audio (v2.1.3)

PCM sound module for dark trap, drill and boom bap. JUCE 9 / C++17.
Formats: **VST3 + Standalone** (Windows & Mac), **AU** (Mac). Local builds carry the sound bank inside the plugin; the shipped installers carry the **plugins only** and the bank is a separate download (`NexGen-SoundBank-x.x.x.ngbank`) installed from inside NexGen with **BANK > Install bank file**.

![NexGen](docs/screenshot.png)

---

## Quick start (Windows)

1. Unzip this project somewhere simple, e.g. `C:\Dev\NexGen`.
2. Double-click **`NexGen-Builder.bat`**. The NexGen Builder window opens.
3. **Check tools**: you need CMake, Git and Visual Studio Build Tools (C++). Inno Setup 6 is only for the installer.
4. **SOUND BANKS > Add bank folder(s)...**: pick each of your sound pack folders. Each one becomes a bank (**A**, **B**, **C** ...) and its subfolders (Bells, Keys, Bass ...) become the categories. Picking a folder that holds several packs adds them all at once.
5. **Build DEV** > **Install into Windows** > open your DAW and load **NexGen** (Instrument, by OCR Audio).

The first build downloads JUCE and takes 5–15 minutes. After that, builds are quick.

## Quick start (Mac)

Right-click **`NexGen-Builder.command`** > Open (first time only), then pick **1 Check tools**, **2 Add bank folder(s)**,
**4 Build DEV**, **6 Install**. Or build Macs from Windows with the cloud buttons, so you don't need to be on the Mac.

---

## The Builder

| Button | What it does |
|---|---|
| **Build DEV** | Unlocked developer build: no trial, no license, never expires. Use it while you work. |
| **Build RELEASE** | What you give people: 30-day full trial, then the free OCR Audio key (OCRA-XXXX-XXXX-XXXX). |
| **Install into Windows** | Installs the last build: VST3 to `Common Files\VST3`, app to `Program Files\OCR Audio\NexGen`. |
| **Build Windows installer** | `dist\Installers\NexGen-x.x.x-Windows-Setup.exe` (from the RELEASE build). |
| **SOUND BANKS > Add bank folder(s)** | Copies each pack into `BankSource\A`, `B`, `C` ... Every build compiles them into the plugin. Re-adding the same folder updates its letter. **Remove all banks** starts over. |
| **Compile bank now** | Packs the bank immediately and lists every sound with its category and root note. Handy for checking a new bank. |
| **Export sound bank (.ngbank) to ship** | Compiles the bank and writes `dist\SoundBank\NexGen-SoundBank-<version>.ngbank` plus `HOW TO INSTALL THE SOUND BANK.txt`. Ship these next to the installers. One file works on Mac and Windows. |
| **MAC (CLOUD)** | GitHub builds a **universal** Mac version (Apple Silicon + Intel, macOS 10.13+: VST3 + AU + app + .pkg), plus Windows and Linux. Pick RELEASE or DEV. See *Mac builds from Windows* below. |
| **LICENSE SETUP** | The OCR Audio / Base44 license: the same key and site as CompMan. **IMPORT SETTINGS FROM COMPMAN** + **APPLY TO NEXGEN** and you're done. |
| **BUILD EVERYTHING** | RELEASE Windows build + installer + Mac cloud build, all collected in `dist\Release\NexGen-x.x.x\`. |

---

## Mac builds from Windows (GitHub cloud)

GitHub's own Macs build NexGen for you, as one **universal** version for Apple Silicon and Intel. You need **Git** and the **GitHub CLI** (https://cli.github.com) installed, plus a GitHub account (free works).

1. **1. Connect GitHub (log in / switch account)** opens its own window, like in CompMan:
   - **B** logs in with the browser: sign in to the account you want, enter the code shown and approve. Or **T** pastes a token (it opens the token page for you; tick **repo**, **workflow** and **read:org**).
   - If you're already logged in, it shows the account, and you can **K**eep it or switch to another account.
   - It creates the private repo **`<you>/NexGen`** and uploads the code. Your sounds never go to GitHub.
   - Run it again any time, for example to switch accounts. The builder shows which account is connected.
2. **2. Send to cloud and build** (RELEASE or DEV). It uploads changes and starts the build, which takes about 15-25 minutes. The finished installers are published to the repo's `build-release` / `build-dev` release.
3. **3. Check cloud status**, then **4. Download builds + installers**. The cloud publishes the finished installers to the repo's **`build-release`** (or **`build-dev`**) release, not as Actions artifacts, because free private repos only get 500 MB of artifact storage. Step 4 downloads `NexGen-x.x.x-macOS.pkg`, `NexGen-x.x.x-Windows-Setup.exe` and the install guides into `dist\Cloud`.

The installers carry the **plugins only** (small and quick to download). Ship the sound bank next to them: **Export sound bank** makes `NexGen-SoundBank-<version>.ngbank`. On the Mac (or PC), install NexGen, open it, and click **BANK > Install bank file (.ngbank)...**. It copies the bank to `~/Library/Application Support/OCR Audio/NexGen` (Mac) or `%APPDATA%\OCR Audio\NexGen` (Windows) with a progress bar, and the sounds load straight away for every format. With no bank installed, the BANK panel opens by itself. The same panel has **Add one-shots folder...** for your own sounds. Local builds (Build DEV/RELEASE) still put the bank inside the plugin, so they work straight from the build folder.

Every Mac build is checked: if any binary isn't both `arm64` and `x86_64`, the build fails instead of shipping a broken file.

Steps 2-4 never wait for input in a hidden window. If GitHub isn't connected, they stop with a message telling you to click **1**.

GitHub's free plan includes 2,000 build minutes a month for private repos. Mac minutes count 10x, so that's roughly 8-10 full Mac builds a month. A public repo builds for free.

---

## Sound bank

- Any folder works: the cleaned **NexGen_Bank** (uses `Bank/bank.json` for names, root notes and tuning), or raw sample packs.
  For raw packs, **subfolders become categories** (`BRASS [11+10]/Accents` becomes "Brass Accents"). Root notes come from the file name
  (`_C4`, `(F#)`) or from pitch detection. Loops, arps, runs and accents play at their original pitch, and perc/foley become kit hits.
- The bank is packed **lossless** (FLAC) into `NexGen.ngbank`: 315 sounds went from 355 MB to 176 MB.
- It's placed inside every plugin: `NexGen.vst3/Contents/Resources`, `NexGen.component/Contents/Resources`,
  `NexGen.app/Contents/Resources`, and next to `NexGen.exe`. Nothing else to install.
- To add sounds: drop WAVs into your pack folder and **Add bank folder(s)** again (it keeps its letter), or add a new pack as the next letter, then build.
- In the plugin: **BANK** (A, B, C ...) > **CATEGORY** (the pack's subfolders) > **SOUND**.
- Your two packs are already known to the factory presets: whatever letters they get, all 40 presets find their sounds. **Compile banks now** prints `Presets: all 57 preset sounds found` when everything matches.

## Licensing

- DEV builds are always unlocked.
- RELEASE builds use the shared OCR Audio license (`Source/ocr_licensing`, the same module as CompMan): 30-day trial, then the free OCRA key.
  One activation unlocks **every OCR Audio plugin** on that computer.
- If LICENSE SETUP hasn't been applied, RELEASE builds run unlocked too (the badge says DEVELOPER BUILD).
- Details: [LICENSING.md](LICENSING.md)

---

## What's in the plugin

**Sounds**
- **Banks A, B, C ...**: each sound pack folder you add in the builder, with its subfolders as categories. Pick them with **BANK > CATEGORY > SOUND**.
- **Bank U**: drag WAV/AIFF/FLAC files or whole folders onto NexGen. They're copied to `<AppData>/OCR Audio/NexGen/User Samples` and show up straight away. Folders become categories, and a note in a file name (`C4`, `F#2`, `(C#)`) sets the root.
- **Browser** (the BROWSER key): search, bank/category/type filters, favourites (the star), click to load and hear, arrow keys to step through. It has a Sounds tab and a Presets tab.

**Two sample layers**: level, pan, tune, fine, start (drag it on the waveform), ADSR, key tracking, **Reverse** and **Loop** (crossfaded loop point).
- **Layer modes**: Stack, **Velocity split** (soft = A, hard = B), **Key split** (low = A, high = B), **Alternate** (round robin).

**MAIN page**
- **DUST / ROM / COLD** machine character, **Filter** (LP/BP/HP) with its own envelope and key tracking
- **Poly / Mono / Legato + Glide** (808 slides), **Scale lock**, pitch bend, sustain pedal
- **Macros:** Darkness, Slowdown, Crate - **FX:** drive, chorus, tempo-synced delay, reverb, soft-clip output

**MOD / LFO page**
- **2 LFOs**: sine/triangle/saw/square/S&H, free (Hz) or **tempo-synced** (1/1 to 1/32 T), retrigger, fade-in
- **Mod matrix**, 4 slots. Sources: LFO 1/2, mod wheel, velocity, aftertouch, filter env, random per note, key. Destinations: pitch, cutoff, resonance, volume, level A, level B, pan, A/B mix.
- **Pitch envelope** (+/-24 st, for 808 drops and risers)

**ARP / CHORDS page**
- **Chord memory**: 14 chord types (minor, maj7, min9, min11, dark m b9 ...), 4 voicings (close, open, drop 2, spread), inversions, **strum**
- **Arpeggiator**: up, down, up/down, random, as played, chord; 1/4 to 1/32 T; 1 to 4 octaves; gate, **swing**, **latch**. Locked to the host grid when playing, free at host tempo otherwise.

**VOICE / SEQ page**
- **Unison**: 1 to 7 voices with detune and stereo spread. It works in poly and in mono/legato, so you can stack an 808 and still slide it.
- **Filter drive** (pre-filter saturation). The MAIN filter now has **LP 12, BP, HP, LP 24, Notch**.
- **Mod envelope**: a third ADSR, as a mod-matrix source
- **16-step sequencer**: draw the steps, choose rate, length and smooth, then route **Step Seq** to anything in the mod matrix (cutoff, pitch, pan, volume, start ...)
- **Mix bus**: 3-band EQ (110 Hz / 1 kHz / 7.5 kHz) and a one-knob **glue compressor** with a gain-reduction meter

**Mod matrix**: also offers **Mod Env** and **Step Seq** as sources and **Start** (sample start per note) and **Drive** as destinations.

**MIDI learn**: right-click any knob > *MIDI learn* and move a controller. A small **CC** tag appears on the knob. Mappings are saved with your DAW project.

**CHARACTER FX page**
- **Tape wobble**, **vinyl** (hiss, crackle, rumble), **bitcrush**, **stereo width**, **pump** (sidechain-style, 1/1 to 1/8) and a tempo-synced **gate** with 6 patterns

**Presets**: **66 factory presets** compiled in. Banks A and B are the originals. **Bank C** shows off the new engine: drill arps, chord stabs, strummed guitar, 808 drops and wobbles, pumping and gated pads, velocity and key splits, round robin, S&H keys. User presets go to `<AppData>/OCR Audio/NexGen/Presets/User`.

**GUI**: 3D hardware look: knobs with brushed-aluminium caps, knurled grips, side walls and contact shadows, dot-matrix LCD with a live level graph, data wheel, waveform screen with playheads, LED meters, playable keyboard. Resizable from 55 to 200%.

## Project layout

```
NexGen-Builder.bat / .command   the builders (Windows window / Mac menu)
CMakeLists.txt                  NEXGEN_DEVELOPER_BUILD, NEXGEN_BANK_DIR options
Source/
  PluginProcessor.*  PluginEditor.*  Parameters.*
  engine/            SampleBank (.ngbank reader), Voice, NexGenSynth, Machine, FXRack, BankFormat.h
  presets/           PresetManager (factory presets compiled in, user presets on disk)
  ocr_licensing/     shared OCR Audio licensing (same as CompMan)
  gui/               look-and-feel, LCD + pixel font, knobs, waveform, meters, theme + embedded font
Bank/
  bank.json          names / root notes / tuning for the NexGen bank
  Presets/Factory/   factory presets (edit with tools/make_factory_presets.py)
BankSource/A, B ...  your banks (added by the builder) - compiled into the plugin; banks.json = their names
tools/               builder scripts, bank compiler, license setup, cloud build, installers
installer/           Inno Setup (Windows) + pkg (Mac)
website/             Base44 license kit templates (used by LICENSE SETUP)
assets/              crown, icon, Barlow Semi Condensed font (SIL Open Font License)
tests/RenderTest.cpp offline test: plays every preset to WAV + GUI screenshot
```

## Before you sell it

- **JUCE licence:** free Starter tier up to $20k/year revenue, then Indie/Pro (JUCE 9 terms = JUCE 8).
- **Mac:** sign + notarize with an Apple Developer ID. The cloud build does this once the secrets are added (see `.github/workflows/build.yml`).
- **Windows:** code-signing certificate so SmartScreen doesn't warn users. The cloud build signs if `WIN_CERT_PFX` is set.
- **Sounds:** `bank.json` marks every "Jay Cactus pack" sound. Get written redistribution permission, or replace those sounds.
