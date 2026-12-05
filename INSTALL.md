# Installing HITT

HITT is a drum processor plugin by McEastlandAudio. It works in Ableton Live and most other music apps (VST3), in Logic and GarageBand on Mac (Audio Unit), and as its own app.

This copy of HITT isn't signed by Apple or Microsoft yet, so your computer will warn you once before it installs. The steps below get you past that.

## Mac (macOS 11 or later, Apple Silicon or Intel)

1. Double-click **HITT-0.5.1-mac.pkg**. If you got a .zip, double-click it first to get the .pkg.
2. macOS says it can't check the file for malware. That's because it isn't signed yet. Click **Done** (or **OK**).
3. Open **System Settings > Privacy & Security**. Scroll down to the message about HITT-0.5.1-mac.pkg and click **Open Anyway**. Enter your Mac password, then click **Open Anyway** again.
   - On macOS 14 (Sonoma) or older, you can instead right-click the .pkg, choose **Open**, then click **Open**.
4. Follow the installer. It installs:
   - **VST3:** for Ableton Live and most music apps
   - **Audio Unit:** for Logic and GarageBand
   - **HITT app:** runs on its own, in Applications

## Windows (10 or 11, 64-bit)

1. Double-click **HITT-0.5.1-windows.exe**. If you got a .zip, right-click it, choose **Extract All**, then open the .exe inside.
   - Your web browser may warn about the download first. Choose **Keep** (in Edge, click **...** then **Keep**, then **Show more > Keep anyway**).
2. Windows shows **"Windows protected your PC"**. Click **More info**, then **Run anyway**.
3. Click **Yes** when Windows asks for permission, then follow the installer. The plugin goes to `C:\Program Files\Common Files\VST3`, the folder every music app checks.

## Turn it on in Ableton Live

1. Open Live's settings: **Live > Settings** on Mac, or **Options > Preferences** on Windows. Then go to **Plug-Ins**.
2. Turn on **Use VST3 Plug-in System Folders**, then click **Rescan**.
3. HITT is in the Browser under **Plug-Ins > VST3 > McEastlandAudio**. Drag it onto a drum track, a kick, an 808 or your drum bus.

In Logic or GarageBand, HITT is under **Audio Units > McEastlandAudio**.

## Play it from a controller in Live (like an S49)

Click HITT's title bar in Live so it's the selected device. Your controller's eight knobs then land on INTENSITY, MIX, DENSITY, PUNCH Weight, PUNCH Bite, COMP Squeeze, SATURATE Warmth and AIR Amount.

To put any other HITT knob on your controller, send MIDI straight into HITT and use MIDI Learn:

1. Make a MIDI track and set its **MIDI From** to your controller.
2. Set its **MIDI To** to the track HITT is on, then pick **HITT** in the box under it.
3. Set the MIDI track's **Monitor** to **In**.
4. In HITT, right-click a knob (Ctrl-click on a Mac trackpad), choose **MIDI Learn**, and move a knob or fader on your controller.

What you learn is saved with your Live set. **Forget MIDI** in the same menu clears it. In the standalone app, pick your controller under **Options > Audio/MIDI Settings**. The Audio Unit in Logic stays a plain effect, so use Logic's own controller assignments there.

Click the HITT logo at the top left to see the version and these controller tips. Click anywhere or press Esc to close it.

## Updating

Install the new version the same way. It replaces the old one. If your music app was open, quit and reopen it.

## Uninstalling

- **Mac:** delete `HITT.vst3` from `/Library/Audio/Plug-Ins/VST3`, `HITT.component` from `/Library/Audio/Plug-Ins/Components`, and `HITT.app` from Applications.
- **Windows:** **Settings > Apps > Installed apps > HITT > Uninstall**.

## Why the warnings?

Apple and Microsoft show these warnings for any app that isn't signed by a registered developer. Signing HITT would remove them:

- **Mac:** an Apple Developer Program membership ($99 a year) gives a Developer ID. HITT's installer builder then signs it and has Apple check it ("notarization"), so it opens with a normal double-click.
- **Windows:** a code-signing certificate, bought each year from a certificate authority. Signed installers get a much milder warning, and the warning goes away once enough people have installed that version.
