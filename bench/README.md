# Bench

Test code for the bench. None of it ships: no release or CI build reads this folder
(CI builds `env:sticks3`, whose sources are `src/` only). Each test is its own PlatformIO
environment that builds one file from here, using the board profiles in `src/board.h`.

| Env | File | What it does |
|---|---|---|
| `cardputer-hwtest` | `hwtest_cardputer.cpp` | Cardputer ADV + Hydra RF bring-up: both radios, SD, GPS, keyboard, IMU, battery, speaker, display. IR fires only on the serial `ir` command. Halts on any other board. |
| `cardputer-hwtest-qspi` | same | Quad memory fallback for the PSRAM-less FN8. |
| `scout-hwtest` | `hwtest_scout.cpp` | Cardputer ADV + Pingequa Scout Cap: header pin levels and activity, GNSS on G15, a line to the cap's ESP32-C5 (G5/G6), and `sniff`, which counts what the cap itself transmits. Never drives G4, saves nothing on the cap. |
| `sticks3-hwtest` | `hwtest_sticks3.cpp` | StickS3 + Pingequa S3-RF924: CC1101 and nRF24 IDs, SD (mount and list, or a raw sector-0 read to name the format), Grove GPS pin and baud, Grove 5V on/off. Read only: nothing is written to the card or sent to the GPS. |

## tools

Python 3 with pyserial. Each script prints its usage at the top of the file.

- `serread.py`: read a port and send commands
- `duo.py`: two units at once, timed commands to each
- `stab.py`: uptime and heap sampling for stability runs
- `shots.py`, `shot2png.py`: screenshots via the bench `go` and `shot` commands
- `battest.py`: battery test report from `/fud/battest.csv` (Settings > Bat Test),
  from the file or pulled over USB: runtime per run and drain split by state
