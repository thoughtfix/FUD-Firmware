# Companion mode

FUD can lend its radios to a computer. Plug a StickS3 or Cardputer ADV into a host that speaks Quartermaster's node
protocol, and it works like one of its ESP32 nodes: the host gets every Wi-Fi network and Bluetooth device, and
does the rest. Unplug it, and it is a FUD again. Nothing is flashed and no setting changes.

It is the same protocol that [esp32-c5-companion](https://github.com/pingequalab/esp32-c5-companion) speaks, so a host
can read a FUD device, a Scout Cap or a bare C5 board the same way. [WindRF](https://github.com/thoughtfix/windrf)
wardrives with it.

**It transmits.** FUD by itself listens, and Silent decides what it may send. A companion does what the host's plan says,
and that includes Wi-Fi probe requests, whatever Silent says. The red TX shows the whole time.

## What it does

| Board | Networks from | Also there, over the [PC link](pc-link.md) |
|---|---|---|
| StickS3 or Cardputer ADV | 2.4 GHz Wi-Fi and Bluetooth LE, at the same time | FUD's own detections |
| with an RF pack or a Hydra RF | the same | 433 and 915 MHz and 2.4 GHz waterfalls |
| with a GPS | the same | where it is, once a second |
| Cardputer ADV with a Scout Cap | the same, and 5 GHz from the cap | where it is, once a second |

The protocol has no lines for sub-GHz, nRF24 or a position, so those stay on the PC link. Both work on the same port
at the same time: lines that start with `@` are the companion's, with `$` the PC link's.

## Starting and stopping

The host sends lines that start with `#`, at 115200. A `*` and two hex digits, the XOR of what is between, may follow.

| Command | Does |
|---|---|
| `#HELLO,1` | answers with `@H`. FUD stays a FUD |
| `#PLAN,version,country,2.4 GHz channels,5 GHz channels,shortest,longest,passive ms,Bluetooth` | what to scan. Channels are bitmaps in hex, 0 for all that are allowed |
| `#START` | starts. The screen says COMPANION |
| `#STOP` | stops. The screen says FUD AGAIN |
| `#CLOCK,session,token` | what time the board has, so the host can place what was heard |
| `#IDENT,seconds` | wakes the screen: this one |
| `#REBOOT` | restarts it |

After 30 seconds without a line from the host it stops by itself.

`#BOOTLOADER` is refused, and `@H` carries `compat` and `noled`: a host is not meant to put its own firmware on it.

**The person holding it goes first.** While its own Wardrive, Finder, Waterfall, Traffic or SSID Scan is open, `#START`
is answered with `busy`. Opening one of them ends companion mode.

## What it says

`@H` names the board `fud-s3`, and lists what was found at boot, joined by `+`:

| Name | Means |
|---|---|
| `wifi24`, `ble` | always |
| `wifi5` | a Scout Cap answers |
| `obsclock1` | it can say when a network was heard, on a clock the host can follow |
| `fud` | this is FUD: ask it `link on` for the rest |
| `cc1101`, `nrf24`, `gps` | they are there, over the PC link |

A network or device is told when it is new, when it is stronger or weaker than before, and again after 30 seconds.
Networks the Scout Cap hears come with their age only, not with clock times: its firmware does not say exactly when.

The lines themselves are described in Quartermaster's `firmware/PROTOCOL.md` and in esp32-c5-companion's `docs`. FUD's
part is its own code, in [src/node.h](../src/node.h) and [src/noderun.h](../src/noderun.h).
