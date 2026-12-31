# PC link

Any program on a computer, a phone with USB, or a single-board computer can follow what FUD hears over USB:
detections, raw readings and waterfall rows. It can also ask FUD what board it runs on and what that board can do,
so one program can work with a bare StickS3, a Cardputer ADV with a Hydra RF, or anything in between, and offer
only what is there.

Some things to build with it: a desktop or phone alarm, a logger, a bigger screen and a map for detections, a home
automation trigger, or one view of several FUD devices at once. It works the same on the StickS3 and the Cardputer
ADV. Nothing changes until a program asks, so charging is only charging. The link listens. No command transmits.

## Try it

[examples/pc-link/fudlink.py](../examples/pc-link/fudlink.py) is a demo and a small Python library in one file:

    pip install pyserial
    python examples/pc-link/fudlink.py                  # detections as they come
    python examples/pc-link/fudlink.py --find           # every FUD on USB, and what each can do
    python examples/pc-link/fudlink.py --raw            # the readings behind them too
    python examples/pc-link/fudlink.py --waterfall 24   # or 433, 915
    python examples/pc-link/fudlink.py --json           # for other programs

Or by hand, in any serial monitor at 115200: type `link on` and lines start to come. They stop 10 seconds later.

## Starting and stopping

Open the serial port (115200) and send `link on` and a newline. FUD answers with `$H`. Send `link on`, or any other
link command, again at least every 10 seconds. After 10 silent seconds, or `link off`, FUD goes back to what it was
doing. Saved settings never change. While linked, FUD keeps detecting, showing and sounding alarms as usual.

| Command | Does |
|---|---|
| `link on` | starts, or keeps it going. Answers with `H` every time |
| `link off` | stops |
| `link wf 24`, `link wf 433`, `link wf 915` | streams a waterfall. Detection pauses, as it does for the one on the device |
| `link wf off` | back to detecting |
| `link radios all`, `link radios cycle` | both at once or one at a time, until the link ends |

Someone holding the device goes first: while its own Waterfall, Traffic, SSID Scan, Finder or Wardrive is open, a
waterfall asked for by the computer waits.

Opening the port can restart the board, depending on how the computer sets DTR and RTS. Keep RTS off.

An example, as sent:

    > link on
    < $H,fud,v0.70b,1,StickS3,1,1,wifi+ble+cc1101+433+915+nrf24+ir+screen*3b
    < $D,aabbccddeeff,B,HAK,H,-61,1,0,466c6970706572,466c697070657220426f62*5b

That is FUD v0.70b, protocol 1, on a StickS3 with an RF pack that has both radios, and an IR LED. Then a Flipper
named "Flipper Bob", heard over Bluetooth at -61 dBm, high confidence, worth an alarm.

## What the board can do

The last field of `H` lists what FUD found, joined by `+`. A Scout Cap or a GPS can join it a little after boot. Offer what is listed and leave out the rest:
a waterfall needs `cc1101` or `nrf24`, and a map of detections needs a `gps`, on the device or on the computer.

| Name | Means |
|---|---|
| `wifi` | 2.4 GHz Wi-Fi: networks, deauth and disassociation counts |
| `wifi5` | 5 GHz Wi-Fi too. Not on the ESP32-S3 boards: kept for boards that have it |
| `ble` | Bluetooth LE |
| `cc1101` | a CC1101 on the RF board: sub-GHz readings and waterfalls |
| `433`, `915` | the sub-GHz bands it can watch, `link wf 433` and `link wf 915` |
| `nrf24` | an nRF24 on the RF board: 2.4 GHz busy channels, jamming, `link wf 24` |
| `sd` | an SD card that answered: FUD keeps its own log there |
| `ir` | an IR LED (TV-B-Gone, fired by hand on the device only) |
| `gps` | a GPS has answered since boot |
| `keyboard` | a keyboard, as on the Cardputer ADV |
| `screen` | a screen of its own |
| `companion` | [companion mode](companion.md): it can also be a plain radio for the computer, networks and all. That one transmits |
| `scout` | a Pingequa Scout Cap answers: 5 GHz networks in companion mode, and its GPS |

A Cardputer ADV with no RF board and an SD card, for example:

    < $H,fud,v0.70b,1,CardputerADV,0,0,wifi+ble+sd+keyboard+screen*42

New names may be added. Skip the ones you do not know.

## Finding FUD on USB

ESP32-S3 boards with built-in USB all look alike to the computer (vendor 0x303A) apart from the serial number,
which is the board's MAC address. To tell which ones run FUD, open each one you mean to ask, send `link on`, and
wait up to 3 seconds for an `H` line. If it comes, send `link off`: FUD goes back to what it was doing at once.

- **Send `link on` again every second until `H` comes.** Before v0.80b the first answer to a port just opened could be
  lost
- **Only ask ports you mean to.** A board that runs other firmware may read the line as a command of its own
- **Remember the MAC, not the port name.** Port names change when boards are plugged in again. On Linux,
  `/dev/serial/by-id/` names each port by its MAC

## Lines

Each is `$`, a letter, fields split by commas, `*`, and two hex digits: the XOR of every character between `$` and `*`.
Drop a line that fails it. Lines without `$` are FUD's ordinary log: ignore them. Names travel as hex because they
come from strangers.

| Line | Fields |
|---|---|
| `H` | `fud`, version, protocol (1), board, has a CC1101, has an nRF24, abilities (see above) |
| `S` | every 5 s: seconds up, free memory, lowest free memory, lines lost, `all` or `cycle`, battery %, waterfall running (0 is 2.4 GHz, 1 is 433, 2 is 915, -1 is none) |
| `D` | a detection: key, heard by (`B` Bluetooth, `W` Wi-Fi, `R` the RF board), category, confidence, dBm, alarming kind, is a network name, label (hex), name (hex). At most once a second for each |
| `F` | one round of Wi-Fi listening: channel of the last deauth, deauths, disassociations, any to everyone, reason, sender, dBm |
| `J` | 2.4 GHz channels busy, out of how many. FUD calls it jamming at 40 or more twice running |
| `P` | once a second when it has a GPS: 1 and then latitude, longitude, altitude in m, accuracy in m, satellites used, and the time (seconds since 1970, empty until known). Without a position: 0, and only the satellites |
| `G` | 433 MHz: strongest and weakest dBm, and how many samples were strong |
| `W` | a waterfall row: `24`, `433` or `915`, first and last kHz, then a digit from 0 to 8 for each step |
| `K` | a command was taken. `off` gives the reason: `asked` or `silence` |
| `E` | a command was not understood, or its radio is missing. The command, in hex |

Categories: `TRK` tracker, `CAM` camera, `DRN` drone, `SUB` sub-GHz, `HAK` hacker device, `ATK` attack. A key is an
address, or a fixed number for things that have none.

## Versions

The protocol number goes up only if old programs would misread something. New kinds of lines and fields are added
at the end instead, so skip what you do not know.

| FUD | Protocol | Changes |
|---|---|---|
| v0.70b | 1 | the PC link, with the abilities field in `H` |
| v0.80b | 1 | the `P` line, and the `companion` and `scout` abilities. The first answers after opening the port are no longer lost |

A program that also meets FUD builds without the abilities field can still judge the board by the `H` fields before
it: `cc1101` means `433` and `915`, `nrf24` means `nrf24`, and every FUD has `wifi` and `ble`.

## Good to know

- **Bluetooth addresses** read in their usual order on the link. FUD's own screens, SD log and `state` command show
  them back to front
- **A missing line is normal.** If the computer reads too slowly, FUD drops lines instead of waiting. `S` counts them
- **Detections repeat** for as long as FUD hears the device. Combine them by key
- **Wi-Fi networks** are looked for about every 30 seconds, so a new one can take that long to show up
- **Alarming** means the kind of thing FUD raises an alarm for. The device also weighs its settings, such as Alert Filt

## The link in other FUD builds

Any FUD build can offer the same link, so programs written for it work with every FUD device. What a build needs:

1. **Off until asked.** Nothing is sent until `link on`. After 10 seconds without a link command, or `link off`, it
   stops by itself and sends `K,off,silence` or `K,off,asked`
2. **The same lines**, with the same checksum and fields. Leave out kinds the board cannot make: a board without an
   RF board never sends `J`, `G` or `W`, and answers `link wf` with `E`
3. **An honest `H`.** Its own board name, protocol 1, and only the abilities its hardware showed at boot
4. **Never wait for the computer.** If the USB buffer has no room, drop the line and count it in `S`. Detection and
   alarms on the device come first
5. **Listen only.** No link command may make the device transmit
6. **Say how to open the port without a restart.** On chips whose USB resets them on some DTR and RTS states, as on
   the ESP32-S3 (keep RTS off), say so in the build's own docs
7. **The person holding it goes first.** A waterfall the computer asks for waits while the device's own screens use
   the radios
