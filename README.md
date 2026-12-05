# HITT

HITT is a drum FX processor for drums and 808s by McEastlandAudio. It runs as a VST3 plugin in Ableton Live (and other DAWs), as an Audio Unit on Mac, and as a standalone app.

HITT opens in **SIMPLE** mode: five big knobs (PUNCH, BODY, CRUNCH, SHINE and SPACE) that each move several modules at once, the whole-plugin MIX, and a MORPH slider that blends between two snapshots. Tap **FULL** for every module.

Nine modules run in a chain you can reorder: **PITCH, PUNCH, COMP, SATURATE, SUB, AIR, CLIP, BITE and VERB**. Every module has FOCUS, so it can work on just the hits or just the tails. MOVE makes any knob move with your groove or with a tempo-synced LFO. A MASTER strip after the chain has a big whole-plugin MIX, DENSITY (stackable 1x, 2x or 4x) and a vintage EQ. Global tools help you get a good sound fast: presets (including a Lo-Fi set), four snapshots, UNDO and REDO, INTENSITY, Auto-Cal, MAGIC, ROLL, two phase modes, a spectrum analyser with three looks (HEAT, PRISM and WATERFALL), block meters, and plain-language tooltips on every control.

![HITT](docs/hitt-screen.png)

Version 0.5.1. See [What has been tested](#what-has-been-tested) before you rely on a build.

---

## Install without GitHub (build on your own computer)

These two scripts build HITT on your own computer and install it. The first run takes about 10 to 20 minutes. They download JUCE (the free toolkit HITT is built with) and nothing else. To share HITT with friends, use the ready-made installers instead (see [INSTALL.md](INSTALL.md)).

### Mac
1. **Install Apple's Command Line Tools** (free, one time). Open **Terminal** (in Applications > Utilities), paste `xcode-select --install`, press Return, and click **Install** in the window that appears. Wait for it to finish. If Terminal says they're already installed, that's fine.
2. **Install CMake** (free, one time). Go to cmake.org/download, download the **macOS Universal .dmg**, open it and drag **CMake** into Applications.
3. **Unzip HITT.** Double-click `HITT-0.5.1-source.zip` in your Downloads. You get a folder called `drum-plugin`.
4. **Run the installer script.** In the `drum-plugin` folder, double-click **Install HITT - Mac.command**. Terminal opens and builds HITT. The first run takes about 10 to 20 minutes. It ends with "HITT 0.5.1 is installed".
   - The first time you open a newly downloaded copy, macOS may say it can't verify the file. Right-click it and choose **Open**, then **Open** again. On macOS 15 (Sequoia) or later, click **Done**, open **System Settings > Privacy & Security**, scroll down and click **Open Anyway** next to the message about the file, then confirm.
   - If double-clicking doesn't work, use Terminal instead: type `bash ` (with a space after it), drag the file into the Terminal window and press Return.
5. **Turn it on in Live.** Open **Live > Settings > Plug-Ins**, turn on **Use VST3 Plug-in System Folders** (and **Use Audio Units** if you like), then click **Rescan**. HITT shows up under **Plug-Ins > VST3 > McEastlandAudio**.

**Updating:** unzip the new version and run **Install HITT - Mac.command** again. The script keeps its build in `~/Library/Application Support/HITT`, so it rebuilds only what changed and doesn't download JUCE again. Quit Live first, or restart it afterwards, so it loads the new version.

Because HITT is built on your own Mac, macOS doesn't ask you to approve the plugin itself. The script installs it for your user account only, so it doesn't ask for your password either. To uninstall, delete `HITT.vst3` from `~/Library/Audio/Plug-Ins/VST3`, `HITT.component` from `~/Library/Audio/Plug-Ins/Components`, `HITT.app` from `~/Applications`, and the `HITT` folder in `~/Library/Application Support`.

### Windows
1. Unzip `HITT-0.5.1-source.zip`. Right-click it and choose **Extract All**, because the script can't run from inside the zip.
2. Install **Visual Studio Community** (free) from visualstudio.microsoft.com. During setup, tick the **Desktop development with C++** workload.
3. In the `drum-plugin` folder, double-click **Install HITT - Windows.bat**. If Windows warns about it, choose **More info > Run anyway**. Then allow administrator access, which it needs to put the plugin in `C:\Program Files\Common Files\VST3`.
4. If it says git is missing, install Git for Windows from git-scm.com and run the script again.
5. When it says HITT is installed, open Live and rescan.

---

## Install from the ready-made installers

The short version for friends is in [INSTALL.md](INSTALL.md).

### Mac (macOS 11 or later, Apple Silicon and Intel)
These steps are for the .pkg installer that GitHub builds (see [Automatic builds](#automatic-builds-github-actions)).

1. Open `HITT-0.5.1-mac.pkg` and follow the installer. You can choose any of the three parts:
   - **VST3** goes to `/Library/Audio/Plug-Ins/VST3/HITT.vst3`
   - **Audio Unit** goes to `/Library/Audio/Plug-Ins/Components/HITT.component`
   - **Standalone app** goes to `/Applications/HITT.app`
2. If the installer was built without an Apple Developer ID, macOS will block it. Right-click the .pkg, choose **Open**, then confirm. On macOS 15 or later, use **System Settings > Privacy & Security > Open Anyway** instead. A signed and notarized installer opens normally (see [Signing](#signing-and-notarization)).
3. If you also installed HITT with the build script, you now have two copies (one in your user Library, one in the main Library). Delete the ones in `~/Library/Audio/Plug-Ins` so Live only sees one.

### Windows (10 or 11, 64-bit)
These steps are for the installer that GitHub builds.

1. Run `HITT-0.5.1-windows.exe`.
2. The VST3 goes to `C:\Program Files\Common Files\VST3\HITT.vst3`, which is the folder every DAW scans. The standalone app goes to `C:\Program Files\McEastlandAudio\HITT\HITT.exe`.
3. If the installer isn't code-signed, Windows SmartScreen may warn you. Choose **More info > Run anyway**.

### Turn it on in Ableton Live
1. Open **Settings** (Windows: Options > Preferences; Mac: Live > Settings) and go to **Plug-Ins**.
2. Turn on **Use VST3 Plug-in System Folders**.
3. Click **Rescan**. On Mac, also turn on **Use Audio Units** if you want the AU version.
4. HITT appears in the Browser under **Plug-Ins > VST3 > McEastlandAudio**. Drag it onto a drum bus, a drum rack, a kick or an 808 track.

To uninstall on Mac, delete the three files listed above. On Windows, use **Settings > Apps > HITT > Uninstall**.

---

## Using HITT

### The screen
- **Top bar:** the phase mode (ZERO LATENCY / LINEAR PHASE), AUTO CAL, MAGIC, and the global INTENSITY, Input and Output knobs.
- **Preset bar:** the preset name (click it to browse), previous and next, SAVE, ROLL, snapshots A to D with COPY, and UNDO and REDO.
- **Analyser:** your drums across the frequency range, lows on the left and highs on the right. Pick a look with the switch at its top left, and HITT remembers it with your session:
  - **HEAT:** glowing block bars that heat up from deep red to white-gold, with falling peak caps.
  - **PRISM:** a colour-filled curve of the sound after HITT, with a grey line showing the sound before HITT, so you can see what it changed.
  - **WATERFALL:** the last 4 seconds scrolling past, with kicks low down and hats at the top.
- **Meters:** IN and OUT block meters for both channels with peak hold, then one meter per module showing how hard it's working.
- **Chain strip:** one tile per module, in processing order. **Drag a tile left or right to reorder the chain.** Click a tile to open that module. The power button on each tile turns the module on or off. The padlock locks a module, so presets, ROLL and MAGIC leave it exactly as it is.
  A faint trace behind each tile shows what that module has been doing over the last few seconds. COMP's trace hangs down from the top, because it shows gain reduction.
- **Module panel:** the selected module's CHARACTER modes, its own Input and Mix knobs, and its main knobs. The same trace runs large and faint behind the open module. COMP and CLIP have a block gain-reduction meter that lights from the top down, and COMP also shows how much each of its three bands is turned down. BITE and VERB have a level meter.
- **MASTER strip:** on the right, after the whole chain. See [MASTER](#master-after-the-chain).
- **Info bar:** at the bottom of the window. Hover over any control and it explains in plain words what the control does. Hover tooltips show the same text.

The window can be resized from the corner, from 60% to 200%. Double-click any knob to reset it.

### SIMPLE mode
HITT opens in SIMPLE mode. The **SIMPLE** and **FULL** buttons sit side by side under the analyser in both views, so you can switch either way any time. Nothing is lost when you switch: the big knobs sit on top of whatever the modules are set to.
- **PUNCH:** snap and attack. Drives PUNCH, COMP and CLIP.
- **BODY:** weight and low end. Drives SUB, SATURATE, PUNCH and the low EQ.
- **CRUNCH:** grit and drive. Drives SATURATE, CLIP, BITE and DENSITY.
- **SHINE:** top end and sparkle. Drives AIR, BITE and the high EQ.
- **SPACE:** room and tails. Drives VERB and COMP, aimed at the tails.
- A big knob switches on any module it needs that is off. At 0% each knob does nothing.
- **MIX** is the same whole-plugin MIX as in the MASTER strip. INTENSITY and Output stay at the top right.
- **Meters:** in SIMPLE mode the six meters match the five big knobs and the master, in the same colours.
- **MORPH:** the slim strip next to SIMPLE and FULL, in both views. It slides from the snapshot you are on (0%) to the snapshot shown on the right (100%). Click the letter on the right to pick A, B, C or D. Ride it live or record it as automation in Live; it is one parameter, called Morph. Double-click for 0%, right-click to MIDI learn it. It needs a target snapshot that holds settings, so fill one first (click B, change something, click back to A). The phase mode never morphs, so the latency doesn't jump mid-song.

Sets saved with HITT 0.4 or earlier open in the FULL view and sound exactly as before.

### Every module has
- **Power:** turns the module off. Switching is a short crossfade, so there are no clicks.
- **Input:** how hard the module is driven. For SATURATE and CLIP it's drive into the effect. For COMP it's how hard the signal pushes into the compressor. For SUB it's the trigger level the kick detector sees.
- **Mix:** blends the processed sound with the dry sound for parallel processing. The dry sound is kept time-aligned, so blending never smears the transients.
- **CHARACTER:** three to eight modes that change how the module reacts.
- **FOCUS:** the slider under the knobs. In the middle the module works on the whole sound. Slide left toward **HITS** and it works only on the front of each hit. Slide right toward **TAILS** and it works only on what rings out between hits. For example, SATURATE on the tails only adds grit to the room without touching the snap.

### MOVE: make any knob move
Next to FOCUS are two chips, **GROOVE** and **LFO**. Drag either one onto any knob (up to eight knobs at once):
- **GROOVE** follows your drums: the knob rises with every hit and falls back in between. Right-click the chip for Tight, Medium or Smooth.
- **LFO** moves the knob in time with your song, from 1/32 note up to 4 bars. Pick the speed and the shape (Sine, Triangle, Ramp Up, Ramp Down, Square or Random) next to the chip.
- A moving knob gets a coloured ring (green for GROOVE, blue for LFO) showing how far it moves, and a dot showing where it is right now.
- **Right-click a moving knob** to set how far it moves (including negative, so it moves the other way), switch it to the other source, or take MOVE off. UNDO, snapshots, your presets and your Live set all remember MOVE.

### PITCH: tune your drums
Tunes the drums up or down while each hit keeps its attack: when a hit arrives, PITCH starts reading it fresh, so the front stays sharp and the body moves to the new pitch. It's off by default and runs first in the chain.
- **Pitch:** up to 12 semitones either way. **Fine:** cents, to land exactly on your song's key.
- **Body:** right for more chest and weight, left for thinner and lighter.
- **Drift:** a little random detune on every hit, like a real drummer's slightly different tuning.
- **Glide:** how quickly the pitch moves when you turn Pitch. In Glide mode, how long each hit takes to slide to the new pitch.
- Modes: **Clean, Tape** (warmth and gentle wow), **Varispeed** (longer, smoother slides), **Octave Down, Octave Up, Glide** (each hit slides from its own pitch to the new one, like an 808 pitch drop).
- In Zero Latency mode, tuning down keeps every attack exactly on time. Tuning up moves the attack about 12 ms late, so for tuning up use Linear Phase, which lines everything up with 20 ms of latency that Live compensates for.

### PUNCH: transient shaper
Splits the sound at 160 Hz so the kick and 808 are shaped separately from the snare, claps and hats.
- **Weight:** attack of the low end. Up for a harder kick hit.
- **Bite:** attack of the upper drums. Up for more snare crack.
- **Bloom:** sustain of the low end. Up for longer boom, down for a tighter low end.
- **Ring:** sustain of the upper drums. Up for more room and tails, down to dry them up.
- Modes: **Natural, Smooth, Sharp, Heavy.**

### COMP: three-band compressor with auto gain match
Compresses lows, mids and highs separately (crossovers at 120 Hz and 2.5 kHz). It measures loudness before and after, and keeps the output at the same loudness. That way you hear the change in density, not just a louder signal.
- **Squeeze:** how much compression.
- **Speed:** how fast it grabs. Slow lets the front of each hit through.
- **Breathe:** how slowly it lets go. Higher values give a pumping groove.
- **Tilt:** left squeezes the low end more, right squeezes the top more.
- **Lift:** raises the quiet detail between hits, like ghost notes and room. It works in the Upward and Up + Down characters.
- Meter: gain reduction. The band meters show each band turned down in orange, or lifted in green. Modes: **Clean, Opto, FET, Glue, Upward** (only lifts the quiet parts), **Up + Down** (lifts the quiet parts and squeezes the loud ones).

### SATURATE: harmonic saturation with loudness compensation
Five distortion characters. The output is matched in loudness to the input, so turning up the drive changes the tone rather than the volume.
- **Edge:** hardness of the distortion.
- **Warmth:** thick even harmonics for a rounder tone.
- **Low Guard:** keeps the deep lows clean so the kick and 808 keep their weight.
- **Age:** rolls off the top like worn gear.
- **Flutter:** a subtle, wobbling movement in the distortion for a living, vintage texture.
- Modes: **Clean, Tube, Hot Tube, Tape, Transistor.**

### SUB: kick-triggered sub generator
Listens for kicks and adds a tuned sub tone under each one. It's off by default. Turn it on when a kick needs more low end.
- **Tune:** pitch of the sub, 30 to 120 Hz. Match it to your song's key or your kick's fundamental.
- **Length:** how long the sub rings, from short to 808-length tails.
- **Color:** harmonics so the sub is audible on phones and small speakers.
- **Lo Cut:** removes rumble below the sub.
- **Duck:** dips the sub for a moment while the kick's own hit plays, so they don't fight.
- **Level:** volume of the sub.
- **Sensitivity:** how easily a kick triggers it. Raise it if hits are missed, lower it if snares or other sounds trigger it.
- Meter: flashes on each detected kick. Modes: **Sine, Warm, Drop** (Drop adds a short pitch fall like an 808), **Growl** (a distorted, gritty 808 that cuts through on small speakers).

### AIR: dynamic high-end and stereo width
- **Amount:** how much high-end lift and sheen.
- **Focus:** where the lift sits, from 2 to 16 kHz.
- **Smooth:** tames harsh, spiky highs as they happen.
- **Width:** widens the top end only. The low end stays centred and mono-safe.
- Modes: **Silk, Crisp, Glass, Vintage, Wide.**

### CLIP: peak clipper
Usually last in the chain. It catches peaks so the drums can be louder without going over the ceiling, and it runs oversampled to keep the clipping clean.
- **Ceiling:** the highest level peaks can reach. -0.3 dB is a safe default at the end of a chain.
- **Softness:** tight and punchy at low settings, smooth at high settings.
- **Grit:** crunchy distortion on the clipped peaks.
- **Sheen:** tone of the clipping, from dark and smooth to bright and crisp.
- Meter: gain reduction. Modes: **Hard, Soft, Analog, Warm, Crisp.**

### BITE: a burst on every hit
Listens for snares, claps and hats and layers a short burst on each one, for crack, grit or lo-fi hiss. Kicks are left alone. It's off by default.
- **Amount:** how loud the burst is compared with each hit.
- **Length:** how long each burst rings, from 5 ms to half a second.
- **Tone:** left is darker, right is brighter and thinner.
- **Trigger:** how hard a hit must be to fire the burst. Higher keeps ghost notes and hat spill clean.
- **Width:** stereo width of the burst. 0% is mono.
- **Your Sample:** click **LOAD YOUR SAMPLE** to use your own WAV, AIFF or FLAC (up to 2 seconds). The file is remembered with your session, so keep it where it is.
- Meter: level of the bursts. Sources: **White, Pink, Tape Hiss, Vinyl, Clap, Shaker, Crunch, Your Sample.** Tape Hiss and Vinyl also add a quiet bed of noise that rides with your drums and goes silent when they stop.

### VERB: reverb for drums
A room or reverb that ducks under the hits and keeps the low end clean. It's off by default. Its Input is the send into the reverb, and its Mix is how loud the reverb is (30% to start).
- **Size:** how big the space is.
- **Decay:** how long the tail lasts, from 0.2 to 8 seconds.
- **Pre-Delay:** a short gap before the reverb starts, so the hit stays upfront.
- **Tone:** darker to the left, brighter to the right.
- **Duck:** turns the reverb down while the drums hit and lets it bloom in the gaps.
- **Width:** stereo width of the reverb.
- Meter: reverb level. Spaces: **Booth, Studio, Big Room, Hall, Plate, Spring, Gated** (the 80s cut-off tail) and **Reverse** (swells up after each hit, then cuts off).

### MASTER: after the chain
- **MIX:** the big knob. Blends the whole of HITT with your untouched drums, from 0% (dry) to 100%. The dry sound is kept in time with the processed sound in both phase modes.
- **DENSITY:** thickens and glues the whole beat with gentle saturation and a limiter that keeps peaks under 0 dB.
- **STAGES (1x, 2x, 4x):** stacks DENSITY in two or four gentler stages in a row, for a thicker, more glued sound than one stage pushed hard.
- **EQ (vintage):** LO CUT (off to 300 Hz), LOW and HIGH shelves (plus or minus 12 dB) and HI CUT (off down to 2 kHz). LO CUT all the way left and HI CUT all the way right are off.
- The global Output knob only changes the processed sound, so MIX at 0% always gives back your drums at their own level.

### Presets, snapshots and undo
- **Presets:** click the preset name to open the browser. Search by name, filter by style (Punchy, Clean, Dirty, Roomy, Lo-Fi, Huge) and by category (Kick, Snare, Drum Bus, 808, Lo-Fi, Big Rooms, Yours), and click the star to keep a preset in **Favourites**. Click a preset to hear it; the browser stays open so you can try several. The **<** and **>** buttons step through presets.
- **Lo-Fi presets:** start with **Lo-Fi Tape** (tape saturation with wobble, tape hiss from BITE, a softer COMP and a rolled-off top). Basement Tape, Dusty Breaks, Cassette Kit, Old Sampler and Bedroom Beats go further.
- **SAVE:** names and saves your settings as one of your presets. They show up under **Yours**. On Mac they're saved in `~/Library/Audio/Presets/McEastlandAudio/HITT`. On Windows they're in your AppData folder under `McEastlandAudio\HITT\Presets`.
- **ROLL:** picks a random preset and nudges its knobs a little, for a fresh idea.
- **Locks:** the padlock on a module tile keeps that module as it is while you change presets, ROLL or press MAGIC.
- **Snapshots A to D:** four sets of settings to flip between while the beat plays. An empty snapshot starts as a copy of what you have. **COPY**, then a letter, pastes your current settings into that snapshot. A small dot marks the ones that hold settings.
- **UNDO and REDO:** step back and forward through your changes: knobs, presets, ROLL, MAGIC and snapshots.

### Global tools
- **INTENSITY:** one knob that turns the whole effect up or down, from 0% to 200%. It scales how hard every module works (punch, squeeze, drive, sub level, air, burst, reverb and density) without touching your settings.
- **AUTO CAL:** press it, then play your loop. HITT listens for 5 seconds. It then sets the Input so the drums hit the modules at a healthy level, and sets the Output so the processed sound matches your original loudness, with a safety margin on peaks. If no audio arrives, it waits and tells you.
- **MAGIC:** creates a fresh starting point from what it heard: more than 50 settings across every module, the modes and the chain order. It listens to the balance of low end and top end, how busy the pattern is and how loud it is. For example, a busy hat-heavy loop gets different settings from a sparse 808. Each press gives a new variation. Locked modules stay as they are. **UNDO** returns to exactly where you were before MAGIC. Play audio first, or run AUTO CAL, so MAGIC has something to analyse.
- **ZERO LATENCY:** no delay at all. Best while recording or playing live.
- **LINEAR PHASE:** the band splits and oversampling keep the phase intact, for the cleanest sound when mixing. It adds about 35 ms of delay (1658 samples at 48 kHz), which HITT reports to Live so Live keeps everything in time. Bypassed modules still count toward the delay, so the timing never jumps while you work.
- **Input / Output:** global trim before and after the whole chain.

### Controllers and MIDI learn
- **Eight knobs ready to go:** the first eight controls are INTENSITY, MIX, DENSITY, PUNCH Weight, PUNCH Bite, COMP Squeeze, SATURATE Warmth and AIR Amount. A controller that follows the selected device in Live, like an S49's eight knobs, lands on those first.
- **MIDI learn:** right-click (Ctrl-click on a Mac trackpad) any knob, choose **MIDI Learn**, then move a knob or fader on your controller. **Forget MIDI** in the same menu clears it. What you learn is saved with your Live set, not in presets. To send your controller's MIDI into HITT in Live, see INSTALL.md.
- MIDI learn works in the VST3 and the standalone app. The Audio Unit stays a plain effect, so in Logic use Logic's own controller assignments.

Your module order, settings, snapshots, locks, BITE sample, window size and selected module are saved with your Live set and in Live presets. Sets saved with HITT 0.1 or 0.2 open with their chain order kept, and BITE and VERB added (and off).

---

## Build it yourself

You need CMake 3.22 or later and a C++20 compiler. JUCE 8.0.10 is downloaded automatically unless you point `JUCE_SOURCE_DIR` at a local checkout.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

- **Mac:** Xcode command line tools. For a universal build, add `-DCMAKE_OSX_ARCHITECTURES="arm64;x86_64"`. Then run `installer/mac/build_pkg.sh build 0.5.1` to make the .pkg.
- **Windows:** Visual Studio 2022 with the C++ workload. Use `-G "Visual Studio 17 2022" -A x64`. Then run Inno Setup 6: `iscc /DMyVersion=0.5.1 /DBuildDir=%CD%\build installer\windows\HITT.iss`.
- **Linux:** the JUCE Linux packages (ALSA, X11, Freetype and fontconfig development headers).

Builds land in `build/HITT_artefacts/Release/` (VST3, AU, Standalone).

### Tests
- `build/HittDspTests_artefacts/Release/HittDspTests` runs 177 sound checks. They cover silence, timing alignment in both phase modes, dry/wet blending, each module changing the sound, COMP and SATURATE loudness matching, CLIP never passing the ceiling, SUB adding energy only when kicks are present, BITE firing on snares but not on a clean kick, every VERB space, the reverb's decay time, MASTER MIX at 0% giving back the input, DENSITY holding peaks under 0 dB, the EQ, INTENSITY, the COMP band meters, mono, odd block sizes, live reordering, opening old sessions, CPU use and MAGIC.
- `build/HittHostTest_artefacts/Release/HittHostTest build/HITT_artefacts/Release/VST3/HITT.vst3` loads the VST3 the way a DAW does, then checks:
  - scanning and instantiation at 44.1, 48 and 96 kHz
  - processing with random automation
  - latency reporting
  - saving and restoring every setting
  - opening the editor
  - the eight controller knobs coming first, a session from HITT 0.4.2 loading with every value, and MIDI learn being saved with the set
- `build/HittMidiTest_artefacts/Release/HittMidiTest` (Linux) checks MIDI learn itself: a learned CC moves its knob, on its own channel only, can be learned again or forgotten, and comes back with the set.

### Automatic builds (GitHub Actions)
`.github/workflows/build.yml` builds HITT on GitHub's computers:
- **Linux** (every push to `main`): builds HITT and runs both test programs. When you start a run by hand you can also tick [pluginval](https://github.com/Tracktion/pluginval) (a free plugin validator by Tracktion).
- **macOS:** builds a universal VST3, AU and app, runs the sound tests, checks the AU with Apple's `auval`, and produces `HITT-<version>-mac.pkg`.
- **Windows:** builds the VST3 and app, runs the sound tests, and produces `HITT-<version>-windows.exe` with Inno Setup.

The Mac and Windows installers are built only when you ask, because they use up the free minutes fastest. A private repository on a free GitHub account gets 2,000 minutes a month, and macOS minutes count ten times. One Mac and Windows build uses roughly 300 to 400 of them, so you can make several a month for free. If you run out, builds simply stop until the next month (GitHub doesn't charge unless you set a spending limit above $0).

**To make installers:**
- **Any time:** on GitHub, open the repository's **Actions** tab, choose **Build HITT**, click **Run workflow**, then **Run workflow** again. When it finishes (about half an hour), open the run and download **HITT-mac** and **HITT-windows** under **Artifacts**. Each download is a .zip holding the installer. Artifacts are kept for 30 days.
- **For a release:** bump the version in `CMakeLists.txt`, then push a tag such as `v0.5.1`. The workflow builds both installers and attaches them to a **Release** with that version number. Releases are kept until you delete them.

In a private repository, only you (and anyone you add) can see the Actions runs and Releases. To share HITT, download the installers and send the files to your friends, along with [INSTALL.md](INSTALL.md).

Without signing secrets, the installers are unsigned. The Mac build is still "ad hoc" signed so Apple Silicon Macs will load it, but each person has to approve the installer once (see INSTALL.md).

### Signing and notarization
Unsigned builds work but trigger security warnings on other people's computers. To ship to customers:

**Mac** (needs an Apple Developer Program membership):
1. Create a **Developer ID Application** and a **Developer ID Installer** certificate.
2. Export both into one .p12 file, base64 it, and add these repository secrets:
   - `MAC_CERTS_P12` (the base64 .p12)
   - `MAC_CERTS_PASSWORD`
   - `MAC_APP_SIGN_ID` (for example `Developer ID Application: Name (TEAMID)`)
   - `MAC_INSTALLER_SIGN_ID`
3. For notarization, add these secrets:
   - `APPLE_ID`
   - `APPLE_APP_PASSWORD` (an app-specific password from your Apple account)
   - `APPLE_TEAM_ID`

   The workflow then signs the VST3, AU and app with the hardened runtime, signs the .pkg, submits it to Apple's notary service and staples the ticket.

**Windows** (needs a code-signing certificate from a certificate authority):
1. Add these secrets:
   - `WIN_CERT_PFX` (a base64 .pfx)
   - `WIN_CERT_PASSWORD`
2. The workflow signs the plugin, the app and the installer.

Many certificate authorities now issue certificates only on hardware tokens or through cloud signing services. If yours does, the signing step will need to change to that provider's tool.

### Licences to check before selling HITT
- **JUCE 8** is free under its Starter licence up to a revenue limit, or under the AGPLv3 if you open-source HITT. Paid Indie and Pro tiers cover higher revenue. When this was written, JUCE's tier table listed the Starter limit as $20,000 a year. Read the current [JUCE licence](https://juce.com/get-juce/) before you release.
- **VST 3 SDK:** since version 3.8, Steinberg licenses it under MIT, with no fee or signed agreement. Using the VST name or logo follows Steinberg's trademark rules.

---

## What has been tested
- **Switch and MORPH strip (0.5.1):** SIMPLE and FULL under the analyser and the slim MORPH were checked on Linux in both views, with the taller window. Not yet seen on a Mac or Windows.
- **SIMPLE mode and MORPH (0.5.0):** checked on Linux with a drum loop playing through it: the five big knobs, MIX, the six matching meters, switching between SIMPLE and FULL, and MORPH blending toward snapshot B. Sound checks confirm the big knobs and MORPH at 0% change nothing, so older sets sound the same, and a session saved by HITT 0.4.2 loads with every value and opens in FULL. Not yet tried in Live on a Mac or Windows, recording MORPH as automation in Live, or with an S49.
- **About splash (0.4.4):** clicking the HITT logo at the top left opens a card with the version and how to use HITT with a MIDI controller. Opening and closing it is checked on Linux; it has not been seen on a Mac or a Windows PC yet.
- **Tested on Linux (version 0.4.0):** the full build, all 213 sound checks (including PITCH landing on the new pitch in every mode, attacks staying within 1 ms when tuning down, FOCUS on hits and on tails, COMP Upward and Up + Down lifting the tails, SUB Growl, DENSITY 1x, 2x and 4x, and the GROOVE follower), and all host checks against the built VST3. The plugin screen was checked with a drum loop playing through it (`HittUiPreview`): the nine tiles and their panels, PITCH, FOCUS, dragging GROOVE and LFO onto knobs, the right-click MOVE menu, UNDO taking a MOVE back off, the COMP band meters lifting in green, and the DENSITY stages.
- **Controller setup (0.4.3):** the eight controller knobs come first and MIDI learn is checked in a test host on Linux. A session saved by HITT 0.4.2 loads with every value. It has not been tried with an S49 in Live yet.
- **McEastlandAudio name (0.4.2):** the maker's logo at the bottom of HITT is now McEastlandAudio (McEastland in bold gold, Audio light, with gold level bars). In Live, HITT now shows under McEastlandAudio, so rescan plug-ins after updating. Your saved projects still load HITT, because its plug-in ID didn't change. Your own presets are copied to the new McEastlandAudio folder the first time HITT opens.
- **App icon (0.4.1):** the HITT logo is now the icon of the standalone app on Mac and Windows, and of the Windows installer. It was checked in the built Linux app; it has not been seen on a Mac or a Windows PC yet.
- **Tested earlier on Linux (version 0.3.0):** the preset browser, loading Lo-Fi Tape, ROLL and snapshots.
- **Tested by Kenny in Ableton Live on a Mac:** the 0.3.0 installer, at about 3% CPU.
- **Tested on Mac by Kenny:** the build-and-install script (version 0.1.0) built and installed HITT.
- **Not yet tested:**
  - the Windows build-and-install script
  - SAVE and LOAD YOUR SAMPLE (they open a dialog, which the Linux test screen can't drive)
  - the 0.5.1 installers on a Mac or a Windows PC (GitHub builds them)
  - PITCH and MOVE inside Live, including the LFO locking to Live's tempo while the song plays
  - the Audio Unit
  - code signing and notarization
  - CPU use on Mac and Windows. On Linux, all nine modules on at 48 kHz used about 5% of one CPU core in Zero Latency mode and about 11% in Linear Phase mode.

## Project layout
```
CMakeLists.txt            build for VST3, AU, Standalone and tests
Source/dsp/               the sound engine, the eight modules and the MASTER stage
Source/Magic.h            the MAGIC preset generator
Source/ParamDefs.h        every parameter, its range and its tooltip
Source/Presets.h          the factory presets
Source/PluginProcessor.*  host connection, state, Auto-Cal
Source/PluginEditor.*     the plugin window
Source/gui/               knobs, chain strip, analyser and meters, preset bar and browser, MASTER strip, look and feel
Resources/fonts/          the Inter typeface (SIL Open Font License, see OFL.txt)
Tests/                    sound tests, the DAW-style host test, and HittUiPreview (plays a drum loop through HITT in a window)
installer/mac/            .pkg builder
installer/windows/        Inno Setup script and the build-and-install script
Install HITT - Mac.command   build and install on a Mac
Install HITT - Windows.bat   build and install on Windows
INSTALL.md                install steps to send to friends with the installers
.github/workflows/        automatic Mac, Windows and Linux builds
```
