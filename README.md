<p align="center">
  <img src="docs/FUD-zuse.jpg" alt="FUD" width="30%">
</p>

# FUD Firmware

**Find Unwelcome Devices.** (And, yes, the other kind of FUD. Both are the
point.)

A wearable surveillance-awareness device. FUD Firmware runs on an M5Stack
StickS3 (with a Pingequa RF Pack S3 or S3-RF924) or an M5Stack Cardputer ADV (with a
Pingequa Hydra RF, 424 or 924), and Zuse (its onboard mascot) watches the airwaves around you
for cameras, trackers, and active wireless attacks. Wear it or clip it to a bag.
Zuse is passive by design: no recording, no cloud, no social features. He will
not replace your primary security devices, but he can give you a clue that it is
time to deploy them.

The RF boards are optional. On a bare StickS3 or Cardputer ADV the WiFi and
Bluetooth scanners still run; Zuse simply switches the sub-GHz and 2.4 GHz
scanners off when no RF board is detected.

## Supported hardware
<p align="center">
  <img src="images/cardputer-and-stick.jpg" alt="StickS3 with the RF Pack S3 and Cardputer ADV with the Hydra RF and a GPS unit, both running FUD" width="80%">
</p>

One firmware image runs on both devices. It recognizes the board at boot and
turns on the matching screen layout, controls, and features.

| | M5Stack StickS3 | M5Stack Cardputer ADV |
|---|---|---|
| Screen | Portrait, two buttons | Landscape, keyboard |
| RF board (optional) | Pingequa RF Pack S3, or S3-RF924 (adds an SD slot) | Pingequa Hydra RF (424 or 924) |
| Sub-GHz waterfall | 433 MHz, plus 915 MHz (902 to 928) | 433 MHz, plus 915 MHz (902 to 928) |
| GPS (optional) | Any NMEA GPS on the Grove port | Any NMEA GPS on the Grove port, or the one in a Pingequa Scout Cap |
| SD card | With the S3-RF924: detection log, and opt-in wardriving | Detection log, and opt-in wardriving |
| IR (TV-B-Gone) | Built in | Built in |

### What each combination can do

FUD finds the RF board, the SD card and the GPS on its own at boot, and shows only
the menus the hardware can use. Nothing to configure. The combinations below were
tested on v0.69b, the Scout Cap on v0.72b.

| Setup | WiFi + Bluetooth detection | Sub-GHz and 2.4 GHz radios | SD log | Wardriving (with a GPS) |
|---|---|---|---|---|
| StickS3 alone | yes | no | no | no (no card slot) |
| StickS3 + RF Pack S3 | yes | yes | no | no (no card slot) |
| StickS3 + S3-RF924 | yes | yes | yes | **yes** |
| Cardputer ADV alone | yes | no | yes (built-in slot) | **yes** |
| Cardputer ADV + Hydra RF 424 or 924 | yes | yes | yes (built-in slot) | **yes** |
| Cardputer ADV + [Scout Cap](https://wiki.pingequa.com/scout-cap) | yes | no | yes (built-in slot) | **yes, 5 GHz too**, GPS included |

Add a GPS and every setup with an SD card wardrives: three of the five, and the Scout Cap brings its own. Any NMEA
GPS on the Grove port should work. Tested with the
[M5Stack Unit GPS](https://docs.m5stack.com/en/unit/Unit_GPS). Status > GPS and
Wardrive appear a few seconds after the GPS starts talking, even if it is plugged
in while FUD runs. A GPS without an SD card still gets the GPS screen.

Known issue: on the Cardputer ADV with the Hydra RF 424 (the 433 MHz version), the
board's own electronics read close to the sub-GHz alert level, so you may see a
SUB entry with nothing nearby. It is a log entry, not an alarm. A calibrated
threshold is planned.

The wearable 3D model for this was recently REMOVED from Printables, and is not 
in this repo. The 
[original model](https://makerworld.com/en/models/2797823-pingequa-rf-pack-s3-enclosure-for-m5stack-sticks3)
is licensed with MakerWorld's "Exclusive License" so hosting derivative works 
anywhere else is a license violation. Please encourage any developer using 
platform-exclusive licensing to use more open licensing.

## RF board additional features

FUD runs on a StickS3 or Cardputer ADV alone, watching WiFi and Bluetooth.
Attach the Pingequa RF Pack S3 or S3-RF924 (StickS3) or the Pingequa Hydra RF
(Cardputer ADV) and Zuse picks up two more radios, and the features that ride on them:

- **Sub-GHz 433 MHz (CC1101):** nearby key fobs, tire sensors, remotes, and
  replay attacks, plus a live 433 MHz waterfall.
- **2.4 GHz sweep (nRF24):** broadband jammer detection, a full 2.4 GHz
  waterfall, and the traffic graph.

Same binary either way. No RF board, these stay off. Board attached, Zuse turns
them on automatically. The waterfall also covers the 902 to 928 MHz band, for
the 915 MHz front end of the Hydra RF and the S3-RF924 (on a 433 MHz board it
is a weaker picture of the same band).

## What FUD is (and is not)

FUD is a first line of defense. A canary in the coal mine. When Zuse trips, that
is your clue to bring out bigger tools or to shut down whatever devices of yours
are under attack. He does not give you a full forensic breakdown of every
alarm, and he is not meant to. Within the limits of a tiny screen, two buttons,
and a small battery, Zuse aims to catch anything alarming he reasonably can, and
to be at least as capable as other small detectors built for this class of
hardware.

When Zuse flags something and you want to dig deeper, tools worth reaching
for include SquachWatch-CYD (a larger-screen surveillance detector), Bruce
firmware (a full pentest toolkit), a Flipper Zero (sub-GHz, NFC, IR), and, for
real WiFi forensics, a laptop running Kismet, Wireshark, or the aircrack-ng
tools. Some things are simply beyond this hardware, and FUD will not pretend
otherwise.

FUD has no offensive features. Period. No spamming, deauth, prank WiFi APs, or
rickrolls. It is for detection and information only. Skids are welcome to use
it all day and learn. If you want attacks, look at Bruce or Nemo or other fine
firmware options.

## Meet Zuse
<p align="center">
  <img src="images/zuse-home.png" alt="Zuse idle home screen" width="30%">
</p>
Zuse (named for Konrad Zuse, and a character played by Michael Sheen in 2010)
is the friendly face watching out for you. He loves to share FUD with you.

## What Zuse looks for

- **Cameras and surveillance:** Flock Safety ALPR, Axon body cameras, Ray-Ban
  Meta and other camera glasses, and camera-vendor gear by hardware address
  (Nest, Arlo, Tesla).
- **Trackers:** Apple AirTag and Find My, Tile, Samsung SmartTag, Google Find
  My Device. Logged silently, with a stuck-with-you timer.
- **Drones:** Remote ID broadcasts (presence).
- **Hacker devices:** Flipper Zero, WiFi Pineapple, and the `pwned` beacon.
- **Active attacks:** WiFi deauthentication floods, evil-twin access points, and
  a 2.4 GHz broadband jammer. Smaller deauth bursts (a few a minute, the way a
  Pwnagotchi works) are logged quietly at low confidence.
- **Sub-GHz:** activity on the 433 MHz band (key fobs, remotes, replays), with
  the RF Pack.

Each match carries a High, Medium, or Low confidence grade (see Alerts). The
signature facts (service UUIDs, company IDs, OUI prefixes) are public registry
data, and the detection categories are shared with the SquachWatch-CYD project.

## How Zuse scans (operating procedure)

FUD is not a radar detector or a just-in-time alarm. Zuse does not try to catch
every packet the instant it appears. Instead he works in a rotation: each radio
mode gets the antenna to itself for a window of several seconds, then he hands
off to the next mode.

A full cycle today is roughly:

1. Bluetooth LE for about 6 seconds
2. WiFi network scan
3. WiFi attack monitor (deauth and disassoc) for about 7 seconds. It visits every
   channel from 1 to 11, then goes back to the channels the nearby networks
   use, busiest first, since that is where attacks on them happen.

With the RF Pack present, two more phases join the rotation:

4. Sub-GHz activity on 433 MHz (CC1101). Flags nearby sub-GHz transmissions:
   key fobs, tire sensors, remotes, and anyone transmitting or replaying on the
   band. Informational, logged.
5. A 2.4 GHz sweep (nRF24) that watches for a broadband jammer lighting up the
   whole band at once, which is treated as an active attack.

This means that while one mode is listening, the others are briefly deaf. A
signal can slip past for a cycle or so before it lands in a window that hears
it. That tradeoff is on purpose. It is much easier on the small battery and
plenty fast for something you carry while traveling. Windows are long enough
to recognize a pattern (a burst of deauth frames, a tracker that keeps
showing up), which matters more than never missing a single frame.

Settings > Radios switches this. **CYCLE** (the default) is the rotation above.
**ALL** runs everything at once: Bluetooth and WiFi share the antenna through
the ESP32's radio coexistence (Bluetooth scans nonstop while the WiFi listener
hops channels, with a network scan every 30 seconds), and the RF board's
sub-GHz and 2.4 GHz radios run alongside on their own. Nothing slips past
between phases, at the cost of more battery. It is still listen-only, and
Silent works the same way in both.

## Controls (StickS3)
<p align="center">
  <img src="docs/buttons.jpg" alt="FUD buttons" width="30%">
</p>
Two buttons give four actions, plus a tap. The rule is the same almost
everywhere: **Front tap = next, Front hold = select, Side tap = back, Side hold
= home** (return to scanning).

- **Home:** Front tap opens the log (or, if an alert is up, opens the alert to
  inspect it). Front hold steps Sound (ON, BTN, MUTE; see Settings). Side tap goes to the Status screen. Side hold
  opens the zoomed, large-text category view.
- **Status screen:** battery, mute, whether the RF Pack is present, and a menu
  (Log, Networks, Wardrive, GPS, Toys, Settings, About; Wardrive and GPS only
  with that hardware). About shows the version, board, battery, which radios
  were found, heap, and uptime. Front tap moves, Front hold opens. Side hold
  here runs Snooze All. (See below for an explanation of that.)
- **Lists and menus:** Front tap scrolls, Front hold opens/confirms, Side tap
  backs out.
- **Detail screens with nothing to select:** Front hold zooms the text large
  and scrolls it; a Front tap returns.
- **Double-tap the body:** acknowledge and clear the current alert.
- **Both buttons held one second:** lock the screen (see Battery and display).
  Any button wakes it.
- **Both buttons held ten seconds:** hard reset. Clears the detection log and
  counters; your saved Ignore list and mute setting are kept.
- **Left Button** ESP32 control. This button is not touched in FUD firmware and
  is reserved for reboots, power, and firmware settings. Check M5Stick S3 docs.

<p align="center">
  <img src="docs/readable-menu.jpg" alt="Status menu" width="30%">
  <img src="docs/zoom-menu.jpg" alt="Zoomed large-text view" width="30%">
</p>

The little letter next to SCAN on the home screen is the radio Zuse has on the
antenna this moment: B for Bluetooth, W for WiFi, S for sub-GHz, N for the
2.4 GHz sweep, and * when Radios is ALL.

Zuse remembers every setting across reboots: brightness, wake sensitivity,
screen off time, theme, Sound, volume, the alert filter, Silent, Radios, and
(with an SD card) SD Log and Bat Test.

## Controls (Cardputer ADV)
<p align="center">
  <img src="images/cardputer-home.jpg" alt="Cardputer ADV home screen: Zuse with camera, hacker, and tracker counts" width="60%">
</p>

The keyboard does the same jobs as the StickS3's buttons, one key each. Press
**H** on any screen to see them all; any key closes the help screen.

| Key | Action |
|---|---|
| Arrows | Move through tiles, lists, and menus |
| Enter | Select, open, confirm |
| Esc | Back. On Home, opens the Status screen |
| Q | Home (return to scanning) |
| M | Step Sound: ON, BTN, MUTE |
| A | Acknowledge the current alert. On the Status screen, Snooze All |
| L | Lock the screen. Any key wakes it |
| H | Help: every key on one screen |

The header shows what is on: TX while Silent is off, a Scout Cap is scanning or a computer has it in companion mode, WD while wardriving, MUTE,
and the radio letter. Screens with special keys, like TV-B-Gone, name them
along the bottom.

Mute and Snooze All are different on purpose.

- On Mute (Sound BTN or MUTE), Zuse ignores everything: he stays silent and calm no matter what is
  around, while still detecting and logging in the background, until you unmute.
- Snooze All baselines where you are right now. Everything already detected is
  marked known and Zuse stops alerting on it, but a genuinely new device still
  gets through. This is for the crowded bus where fifty trackers are already
  along for the ride and you only care about the next one.

## What the faces mean

Zuse is the mascot, and his face reflects what is going on. The faces are vector
art drawn on the fly (no bitmaps), so Zuse can blink, glance, and sweep between
events.

- Smiley: idle, all clear.
- Angry red face on a red screen: a hacking device (like a Flipper) or an active
  attack. These serious threats share the one red alert face, with the threat's
  name underneath and `FRONT=info` to open its detail.
- Sad: low battery.
- Blinks, winks, glances, and yawns in between: idle personality, because Zuse
  likes you.

Cameras and trackers do not take over the face; they are logged quietly and
counted on the home screen (see Alerts).

<p align="center">
  <img src="images/zuse-alert.png" alt="Red ALERT screen: Flipper Zero detected" width="30%">
</p>

## Alerts

Threats are tiered.

- For an active attack (like a deauth flood) Zuse sounds off and throws up the
  hacker screen. He repeats about every 15 seconds until you acknowledge it,
  then goes quiet with only an occasional silent reminder while the attacker is
  still around.
- Cameras and hacking devices (like Flippers) get one beep, then Zuse logs them.
- Trackers (AirTag, Tile, and similar) Zuse logs silently in their own section,
  with a timer for how long one has been near you. A tracker that stays with you
  for a long time is the one worth worrying about.

Right after power on, alarms are listed without sounding off or taking over the
screen, until the first scan round is done and 15 seconds more. A reboot forgets
every acknowledgment, and what Zuse hears first is usually your own gear.

Every detection carries a confidence grade, shown on its detail screen as
`conf H`, `conf M`, or `conf L`: High is a vendor-registered signature, Medium
is a good but shareable one, Low is a generic or easily spoofed match. The
**Alert Filter** in Settings (ALL, MED, or HIGH) is a minimum-confidence gate:
anything below it is still counted and logged, it just does not take over the
screen or make a sound. Set it to HIGH in a noisy place to keep only the solid
hits loud; leave it at ALL to hear everything.

Acknowledged items leave the active log so it stays uncluttered. The log is
held in memory only, so a reset or power cycle clears it.

An item you Ignore is remembered across reboots, so a device you never want to
hear about again stays quiet for good. For WiFi, Ignore works by network name,
so a badly configured access point at home that looks like an evil twin goes
quiet across all of its radios at once, not one at a time.

## Settings

Reached from Status > Settings. Each row changes on Front hold (Enter on the
Cardputer ADV).

- **Brightness:** HIGH, MED, LOW, DIM.
- **Screen off** (shown as Sleep): 15 s (default), 30 s, 1, 5, 10 or 30 minutes,
  or NEVER. How long Home stays lit untouched. Menus and toys stay lit at least
  three minutes. Scanning carries on with the screen off.
- **Theme:** Classic (the yellow FUD look, default), Amber, Inverse (dark on
  amber, like an old FSTN screen), Matrix (green on black), iPod (black on
  white), Neon (cyan on deep blue). In Amber, Inverse and Matrix, Zuse is drawn
  in the theme's color. Alerts stay red, and the waterfall, battery and signal
  meters keep their colors in every theme.
- **Shake:** Lo, Med, Hi. How much movement wakes the screen (or keeps it on).
  Hi wakes on a gentle pick-up. Lo needs a deliberate shake, so walking around
  with it stays dark. Med is the default.
- **Sound:** ON, BTN, MUTE. ON plays everything. BTN keeps the button beeps but
  mutes alerts (the Mute described above). MUTE silences everything, buttons too; detection and
  logging carry on. Front hold on Home (M on the Cardputer) steps through the same
  three.
- **Volume:** MAX, LOUD, MED, LOW, MIN, MUTE. Holding steps down (louder to
  quieter) and wraps from MUTE back to MAX, beeping a preview at each level.
  MED is the default. Remembered across reboots. (This is the loudness of the
  device's own sounds. It is separate from Sound, which picks what may make a
  sound at all.)
- **Alert Filter:** ALL, MED, HIGH. The minimum-confidence gate described above.
- **Silent:** ON by default. WiFi scans stay passive: FUD listens and sends no
  probe requests. Turning it OFF shows a warning first, because active probes let
  nearby receivers log the device, and a red TX stays on screen while it is off.
  It covers FUD's own WiFi. A Scout Cap scans actively while wardriving, see Wardrive below,
  and in companion mode the computer decides.
- **Radios:** CYCLE (default) or ALL. One radio at a time, or all of them at
  once. See "How Zuse scans" above.
- **SD Log** (when a card was found at boot): ON by default. See below.
- **Bat Test** (when a card was found at boot): OFF by default. A battery drain log, see
  below. BT shows on the home screen while it is on.
- **Clear ign:** forgets every device and network you have Ignored (the number is
  how many are saved). Devices in `src/user_ignore.h` stay ignored.
- **Clear Cache:** forgets every detection and resets the counters, then goes
  Home. Your Ignore list and settings are kept.
- **End of Line:** A tribute. Hold again to stop.

## Networks

Status > Networks lists the WiFi networks from Zuse's regular scan, strongest
first, with signal and channel. It costs no extra radio time and never pauses
detection. Open, WEP, and the first WPA networks are weak and show in red, with
a count in the title. Open one for its address, channel, security, and a plain
note on what that security means.

## Toys

Reached from Status > Toys. These are on-demand instruments, not part of the
background scan. Opening one pauses scanning while you use it; Side tap backs out
to the Toys menu.

- **Waterfall:** a live scrolling spectrum. Front tap switches band between the
  2.4 GHz sweep (nRF24), the 433 MHz sub-GHz band and the 915 MHz band
  (CC1101). Needs an RF board. Navy is quiet, then blue, green, yellow
  and red for more signal. On 2.4 GHz the color is how often a channel is busy.
  On sub-GHz it is signal strength above the noise floor.
- **SSID Scan:** the WiFi networks around you, strongest first, with channel,
  signal, and an O for open networks. Refreshes every few seconds.
- **Traffic:** a rolling graph of how busy the 2.4 GHz band is, green to red,
  with a running peak. Needs an RF board.
- **TV-B-Gone:** points the built-in IR at a TV and blasts a set of power codes
  for the common brands (Samsung, LG, Sony, Vizio, TCL, Toshiba, Panasonic,
  Philips). Front fires; Side stops. The one sanctioned transmit in the whole
  device. It is a curated code set, not an exhaustive one, so an odd set may not
  respond.
- **Finder:** walk toward a signal. It lists the recent trackers, cameras, and
  hacker devices seen in the last five minutes; pick one and Front hold to lock
  onto it. The lock screen shows a live signal meter, a distance word (from
  RIGHT HERE down to FAINT), and whether you are getting HOTTER or COLDER as you
  move. Front resets the trend, Side goes back to the list. You can also jump
  straight here from the log: open any trackable entry and choose Find. Note
  that AirTags rotate their Bluetooth address every few minutes, so a locked
  AirTag can drop to "signal lost" and you simply pick it again.
- **Channels:** how busy each WiFi channel (1 to 11, plus 12 and 13 when a
  network uses them) is, in frames per second, from the same listener that
  watches for deauth attacks. Listen-only. With Radios ALL it updates every
  hop, with CYCLE once a round.

## GPS, SD card log and wardriving (Cardputer ADV, StickS3 + S3-RF924)
<p align="center">
  <img src="images/cardputer-hydra-side.jpg" alt="Cardputer ADV on the Hydra RF in a clear case, with the SD slot on the side and the GPS unit behind" width="60%">
</p>
<p align="center">
  <img src="images/stick-wardrive.jpg" alt="StickS3 on a Pingequa S3-RF924 with 915 MHz and 2.4 GHz antennas, wardriving: GPS fix with 5 satellites, 55 WiFi networks and 114 Bluetooth devices saved" width="48%">
  <img src="images/stick-gps.jpg" alt="The back of the same StickS3 wardriving rig: an M5Stack GPS unit on the Grove port, held in a 3D-printed case with a key ring" width="34%">
</p>

Both stay on the card. Nothing is uploaded or sent anywhere. Use a FAT32 card
(most cards up to 32 GB come that way); FUD cannot read exFAT, the usual
format for larger cards. On the StickS3 the Grove GPS runs from the Stick's
5V output, which FUD turns on at boot, so a GPS shortens the battery time.

GPS and Wardrive appear in Status once a GPS answers on the Grove port or in a Scout Cap, a few seconds after power on
(FUD searches the pins and baud rates first). With no GPS plugged in they stay hidden. Waterfall needs
an RF board and Traffic its 2.4 GHz radio, so without one they are not in Toys either.

FUD checks for a card once at boot. With no card (or a pack without a slot), SD
Log, Bat Test and Wardrive are hidden until the next reboot, so put the card in
before powering on.

- **GPS** (Status > GPS, a GPS on the Grove port or in a Scout Cap): fix, satellites, position,
  and the UTC time. FUD only listens to the module and finds its pin and baud
  rate (115200, 9600, or 38400) on its own. The first fix also sets the clock
  used by the SD log.
- **SD Log** writes one line per new detection to `/fud/YYYYMMDD.csv` (time,
  category, label, name, MAC, signal, confidence). Times are UTC once GPS has
  set the clock. Before that the file is `/fud/bootNNNN.csv` and times count
  seconds since power-on. Every listening window that hears a deauth frame also
  gets a "deauth heard" line with the count, channel, reason code, and sender,
  even when it is too few to alert. That is the place to look for something that
  happens every few hours.
- **Wardrive** (Status > Wardrive, needs a GPS and a card) is a mode, not a background setting. It warns
  first, because the file shows where you went, and runs only while its screen
  is open. Every WiFi network and Bluetooth LE device heard is saved, with the GPS
  position at the moment it was heard, and once more each time it is heard
  clearly stronger (8 dB), which helps WiGLE place it. Rows go to `/fud/wigle_YYYYMMDD_HHMMSS.csv` (WiGLE CSV 1.6, one file
  per session). Nothing is saved without a GPS fix.
  - With a **Pingequa Scout Cap** on the Cardputer ADV, the cap's ESP32-C5 scans
    WiFi while the Cardputer listens for Bluetooth, and 5 GHz networks are saved
    too: every allowed channel of both bands, about every 3 seconds. Fitting the cap is
    the switch. It scans the same with Silent ON or OFF, and it sends probe requests
    like any active scan, so nearby receivers can log it; a red TX shows while it
    does. For a wardrive that sends nothing, take the cap off (you then need a
    GPS on the Grove port). The cap starts once there is a GPS position. Channels follow US rules in the Americas and German
    rules elsewhere. The cap keeps its stock firmware (tested with 0.2.0).
  - Left alone, the cap's stock firmware scans on its own and broadcasts what it
    finds over ESP-NOW. FUD stops that within a few seconds of power-on and keeps it
    stopped while it runs, wardriving or not.
  - Bluetooth and WiFi scans run back to back, about one round every five
    seconds. Sub-GHz and the 2.4 GHz sweep pause, in either Radios mode.
    Every fourth round also listens for deauth attacks on every channel, a
    short pass (under two seconds) so the network scan keeps up while you move.
  - Battery: a StickS3 with the S3-RF924 and a Grove GPS lasts about 90 minutes
    of wardriving from full to empty (screen mostly off, GPS on). That is a loop
    around the block or a short drive, not an afternoon. Lock the screen to get
    the most out of it, and use Bat Test to measure your own setup.
  - Detection keeps running. Cameras, ALPR (Flock, Raven), drones, hacker
    devices, and trackers are counted on screen and still alert. A (Cardputer)
    or a double tap (StickS3) acknowledges an alert without leaving the mode.
  - The screen shows the GPS state ("No GPS fix. Not saving." in red), the count
    saved, how many were new in the last minute, and the last name heard. The
    detection counts scroll sideways when they do not fit.
  - L (Cardputer) or both buttons for a second (StickS3) locks the screen and
    wardriving continues. Esc or Side stops it. The StickS3 shows this
    screen, the GPS screen and the warning in landscape, like the waterfall.
  - Uploading to WiGLE is up to you.
- **Bat Test** (Settings) logs the battery to `/fud/battest.csv`: one row a
  minute, and one the moment USB is pulled or plugged in. Turn it on, unplug,
  use FUD as usual (or go wardriving), and let it run flat; the last row is the
  runtime, to the minute. Each row has the battery % and mV, the USB voltage,
  and what was on at the time (screen, mode, radio, wardrive, GPS fix, Grove
  5V). The StickS3 reports no battery current, so `bench/tools/battest.py`
  works out the drain per state from the voltage instead. It reads the file
  off the card, or over USB with `--port`.

## Companion mode

Plugged into a computer that asks for it, FUD can be its radio: it hands over every Wi-Fi network and Bluetooth
device it hears, 5 GHz too with a Scout Cap. It speaks Quartermaster's node protocol, like Pingequa's esp32-c5-companion.
[WindRF](https://github.com/thoughtfix/windrf) wardrives with it. The screen says COMPANION when it starts and FUD AGAIN when it
ends. Nothing is flashed, and no setting changes.

**It transmits meanwhile:** Wi-Fi probe requests, as the computer asks, whatever Silent says. The red TX shows it.
See [docs/companion.md](docs/companion.md).

## PC link

Plug FUD into a computer, and a program there can follow along: detections, raw readings and live waterfalls. It
can also ask what the board is and what it can do (RF board radios, SD card, GPS, IR, keyboard), so one program
can serve every FUD setup and offer only what is there. It works on the StickS3 and the Cardputer ADV. FUD keeps
watching and alarming by itself meanwhile, and charging from a computer changes nothing: the link is off until a
program asks for it, and it ends by itself when the program does. Like the rest of FUD, it only listens.

```
pip install pyserial
python examples/pc-link/fudlink.py          # detections as they come
python examples/pc-link/fudlink.py --find   # every FUD on USB, and what each can do
```

PC shows on the home screen while linked. To build on it, see [docs/pc-link.md](docs/pc-link.md).

## Build and flash

FUD is a PlatformIO project. With the StickS3 or Cardputer ADV connected over
USB-C:

```
pio run            # build
pio run -t upload  # build and flash
pio device monitor # serial log (115200)
```

The target is the `sticks3` environment in `platformio.ini`, and it builds the
one image for both devices. First build pulls M5Unified, NimBLE-Arduino (2.x),
and IRremoteESP8266. The RF boards are optional; the same binary runs on a bare
StickS3 or Cardputer ADV with the sub-GHz and 2.4 GHz scanners disabled.

Without building: each release attaches two images that work on both devices.
`fud-firmware-<version>.factory.bin` goes at offset 0x0 on a new board, or one
coming from other firmware. Browser flashers take it as is.
`fud-firmware-<version>.app.bin` goes at 0x10000 to update a board that already
runs FUD.

On a Cardputer ADV that boots a launcher from its SD card, flashing over USB
replaces the launcher. Reinstall the launcher afterward if you want it back.

Put your own devices in `src/user_ignore.h` so Zuse never alerts on them.

## Battery and display

The home screen shows the battery level, with a plus sign while charging. The
screen runs at normal brightness for fifteen seconds (Settings > Screen off),
then goes dark to save power. Pick it up, rotate it, or press a button to wake it (Settings > Shake
sets how much movement it takes). When a threat appears while the screen is
dark, Zuse lights it for about five seconds to catch your eye, then lets it go
dark again, so he gets your attention without drawing everyone else's.

On the StickS3, the RF board and a Grove GPS draw from the same small cell:
about 90 minutes of wardriving with an S3-RF924 and a GPS.
Radios ALL also costs more than CYCLE.

The screen is the biggest drain on the battery. To keep it dark for long
stretches, lock it: L on the Cardputer ADV, or both buttons for one second on
the StickS3. FUD shows "LOCKING", then the screen stays off. Movement and
double-taps are ignored, and any key or button wakes it. Threat alerts still
light it, unless muted. Every boot starts unlocked.

## Attributions and thanks

This was written heavily inspired by
[SquachWatch-CYD](https://github.com/skizzophrenic/SquachWatch-CYD), who taught
me that it was fun to have a wide-device scanner with a little bit of
personality. That project has more than a little personality. It has personality
dripping out of every pixel. [Pingequa](https://www.pingequa.com/) made the
M5Stick S3 into a more powerful scanning device.
[Bruce Firmware](https://bruce.computer/) and others showed what is capable on a
wee little machine, and as of this writing is the only other firmware tailored to
the Pingequa RF Pack S3. Finally, thanks to
[OUI-SPY](https://github.com/colonelpanichacks/oui-spy) for inspiring wearable
scan and alert devices.

Zuse now renders as flat-color vectors instead of PNGs. The vector face engine is
backported from FUD-Deck (thoughtfix), shared across the FUD family under the same
GPL-3.0 license. The hostile faces without vector art yet still draw from PNG.

A few more that shaped FUD: [m5stick-nemo](https://github.com/n0xa/m5stick-nemo)
for the TV-B-Gone approach on M5Stick hardware,
[Pwnagotchi](https://github.com/evilsocket/pwnagotchi) for the idea of a little
machine with moods, [M5PORKCHOP](https://github.com/0ct0sec/M5PORKCHOP) for
treating activity as personality, and
[Flipper Zero](https://github.com/flipperdevices/flipperzero-firmware) for
setting the bar on what a pocket radio tool can be.

FUD stands on open hardware and open libraries: [M5Stack](https://m5stack.com/)'s
M5Unified and M5GFX, [NimBLE-Arduino](https://github.com/h2zero/NimBLE-Arduino)
by h2zero, [IRremoteESP8266](https://github.com/crankyoldgit/IRremoteESP8266) by
crankyoldgit, and [PlatformIO](https://platformio.org/) with the Espressif
Arduino core.

Two specifics worth naming plainly. While it is not the exclusive source of
unwanted device identifiers, this code contains a subset of Talking Sasquach's
[signature collection](https://github.com/thoughtfix/SquachWatch-CYD/blob/master/src/signatures.cpp)
and confidence grades, and we have adopted his chosen GPLv3 license to uphold
that credit. And the TV-B-Gone toy is a tribute to the original by Mitch Altman
and Cornfield Electronics; the IR power codes are public values sent through
IRremoteESP8266, and the approach on M5Stick hardware follows m5stick-nemo.

The signatures are public facts, not guesses, and were cross-checked against the
bodies that publish them: the
[IEEE Registration Authority](https://standards-oui.ieee.org/) OUI and MA-L
registries, the
[Bluetooth SIG assigned numbers](https://www.bluetooth.com/specifications/assigned-numbers/)
(company IDs and GATT service UUIDs), the
[ASTM F3411 / Open Drone ID](https://github.com/opendroneid/opendroneid-core-c)
Remote ID format, and the [FCC ID database](https://www.fcc.gov/oet/ea/fccid) for
working out what a given radio actually is.

I encourage anyone to send stars to the projects and tools linked above. You can find them here:

- https://github.com/skizzophrenic/SquachWatch-CYD
- https://github.com/BruceDevices/firmware
- https://github.com/colonelpanichacks/oui-spy
- https://github.com/n0xa/m5stick-nemo
- https://github.com/evilsocket/pwnagotchi
- https://github.com/0ct0sec/M5PORKCHOP
- https://github.com/flipperdevices/flipperzero-firmware
- https://github.com/h2zero/NimBLE-Arduino
- https://github.com/crankyoldgit/IRremoteESP8266
- https://github.com/opendroneid/opendroneid-core-c

And ten billion thanks to all the wardrivers and data harvesters, including the
volunteers behind [WiGLE](https://wigle.net/), who collect the OUIs and MAC
addresses and other data used to help power counter-surveillance.

## License

FUD is released under the [GNU General Public License v3.0](LICENSE), the same
license as SquachWatch-CYD, whose signature data this project builds on. In
short: use it, study it, change it, share it, but keep derivatives open under
the same terms.
