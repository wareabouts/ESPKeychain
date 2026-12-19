# Wireless updates

**Install once over USB.** A keychain running a build without the Update tile needs the [complete sketch](../README.md#build-the-oled-version), including the public key and paired [partition table](../firmware/ESPKeychain/partitions.csv). Match the switch wiring in [PowerConfig.h](../firmware/ESPKeychain/PowerConfig.h), enable USB CDC on boot and keep **Erase All Flash Before Sketch Upload** disabled. Check for **1,920 KiB** in Settings → Space. The published channel supports the square OLED with switched battery sensing and a D7 piezo. Use USB for other wiring or displays.

## Update from the keychain

1. Finish any run you want to score. A successful installation restarts the console. Saved records, Swarm unlocks and settings live outside the game slots.
2. Hold the button for the menu. Choose **Wi-Fi → Join**. Tap a saved name or enter a [2.4 GHz network](../README.md#connections) with internet access. For a new connection, choose **Save** or **Skip**. A saved network shows **Done**. Hosting a hotspot cannot fetch an update.
3. Tap **Update**. Read the running build number and signed release notes. **Up to date** means you can double-tap back and choose **Stop** to turn off Wi-Fi. **Update ready** shows both build numbers, download size and what changed.
4. Keep the slide ON. Hold the button for 0.7 seconds on **Hold to install**. The keychain downloads the image into its spare slot. Double-tap to cancel before **Restarting**. Give a stalled request time to close.
5. Wait for Flow to appear. Open **Wi-Fi → Update** to check the installed number even when offline. Wi-Fi turns off on restart. Tap a saved name next time you want to check.

![Simulated Wi-Fi check, confirmation and install screens](../firmware/Update-preview.png)

The keychain checks for builds only when you request it. A code change on GitHub does not trigger a download. Only a newer signed build for your wiring can be installed. A GitHub Pages deployment or cache refresh can take several minutes.

## If something goes wrong

| What you see | What to do |
|---|---|
| Stop host / Join Wi-Fi | Tap to stop hosting, then tap to join your router. If the link drops, join again. |
| Charge first / Connect USB to PC | Charge the pack and try again at 3.75 V or above. Without a valid meter reading, connect to a USB data host. A wall adapter may be undetectable. |
| GitHub unreachable / Release not found | Use a network without a sign-in page. Check internet access. If the publisher just released an update, wait and tap Retry. |
| Untrusted release / Wrong image size / Bad download | The image cannot be trusted. Retry once. If this persists, ask the publisher to check both files against their signing key. Keep the current build. |
| Wrong flash layout / Custom wiring | Use the full USB sketch for the correct wiring. Check the partition table. |
| Low memory / Flash error | Restart, rejoin and try again. For recurring failures use the USB recovery procedure below. |
| Previous build returns | The new image did not complete startup. Check the OLED and sensor connections. Wait for a corrected release or recover over USB. |

**USB recovery.** Use the [BOOT + RESET procedure](hardware.md#troubleshooting) with a data cable. Upload the complete sketch to restore the first boot slot and its boot selection record. Keep full-chip erase disabled. Writing an application alone to `0x10000` can leave the other slot selected. A change to the bootloader, flash layout or trusted public key may need a full USB installation.

## How a release works

The [updater](../firmware/ESPKeychain/Update.cpp) uses HTTPS to read a small signed manifest from this project's GitHub Pages site. The official `switched` build targets the 128 × 128 OLED, D1 HIGH in ON, D0 divider and D7 piezo. Other wiring combinations use USB. A download replaces the entire app collection, including any custom apps you added locally. Publish your own channel for a fork.

- The signature covers the device family, profile, increasing build number, exact byte length, SHA-256 digest and every line of the release notes. The device verifies it with the public P-256 key in the sketch. The URL is constructed locally and redirects are refused. The SDK's certificate date checks are disabled, which makes independent release authentication particularly important. See the [dependency review](../DEPENDENCY-AUDIT.md#signed-wireless-updates).
- The updater streams the application through a 2 KiB buffer. It checks the digest and uses ESP-IDF image validation before selecting a boot slot. A failed download can leave a partial image in the inactive slot. The running slot remains selected.
- On the first boot, the sketch waits for a motion sample and a successful OLED frame transfer before confirming the trial. A reset before confirmation lets the bootloader roll back. On a live startup failure, the sketch requests rollback after 12 seconds. [Espressif explains the trial states](https://docs.espressif.com/projects/esp-idf/en/v5.5.5/esp32c6/api-reference/system/ota.html#app-rollback). A successful startup cannot detect a later bug in an individual game.
- Verification is enforced by this application. The design does not burn eFuses, enable hardware Secure Boot or prevent someone with USB access from replacing the sketch.

## Publish a build

These steps are for the release maintainer on macOS with the [reviewed toolchain](../DEPENDENCY-AUDIT.md). Players only need the menu. Keep the signing Mac and an independent encrypted backup of its private key secure. Anyone with that key and publishing access can distribute firmware.

The signing tool reads `~/.config/espkeychain/release.p256`. Never commit that file. The public `UpdateKey.h` is safe to include in source and ZIPs. For a **new independent channel only**, set your Pages origin in `Release.h`, remove the old public header from your fork and run the compiled signing tool with `init` once on a Mac without an existing signing key at that path. It refuses to overwrite either key. Losing the private key requires provisioning a new trusted key over USB.

1. Increase `KEYCHAIN_BUILD` in [Update.h](../firmware/ESPKeychain/Update.h) to the next unused positive integer. Preserve the flash layout and save formats. Write one to four lines in [release-notes.txt](../design/release-notes.txt). Each can use up to 19 characters from uppercase A–Z, digits, internal spaces and `.:/-+!<>%`. The release tool identifies a line that needs editing. Use the root of the checkout for these commands.
2. Run the tests and compile the square OLED build. The build helper copies the sketch into a new temporary directory and removes local path prefixes from compiler diagnostics embedded in the image.

```sh
python3 -B tests/run.py --preview
python3 -B design/build.py
release_dir=$(mktemp -d /private/tmp/espkeychain-release.XXXXXXXX)
swiftc design/release.swift -o "$release_dir/release"
python3 -I -B design/build_release.py "$release_dir/images"
```

3. Test the target build over USB. Use the complete sketch when moving between partition schemes. Once ready, put the new build number in the command below. The tool checks for the expected chip, wiring, build string, public key, size, notes and existing filenames. It signs only the application image and release metadata. Never sign a combined flash image.

```sh
build=$(awk '/^#define KEYCHAIN_BUILD / {print $3}' firmware/ESPKeychain/Update.h)
"$release_dir/release" prepare "$build" \
  "$release_dir/images/switched/ESPKeychain.ino.bin"
"$release_dir/release" verify "$build"
```

4. Review and publish the versioned image (for example `updates/switched-1.bin`), `updates/switched.txt`, source and refreshed sketch ZIP together. Keep old binary names immutable. Verify the files served at `https://wareabouts.github.io/ESPKeychain/updates/` against the local release. Keep device storage, credentials and backups outside this checkout.
5. On a test keychain running the previous build, try an interrupted transfer and a successful install. Check both the new build number and an existing high score. For a bad release, publish a corrected build with a higher number. The device rejects downgrades.
