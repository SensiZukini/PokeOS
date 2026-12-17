# Recovery

## Interrupted transfer (power loss, crash)
Open PICO HOME. Recovery runs automatically: it compares the save's hash
with the journal and finishes or rolls back the transfer. A toast reports
"Recovered N interrupted transfer(s)". If recovery cannot decide, PICO HOME
shows *Storage problem*; nothing is deleted. Files to send for help:
`/mnt/PokeOS/journal/`, `/mnt/PokeOS/pokeos.log`, `diagnostics.txt`.

## Restoring a save backup
Every transfer first copies the save to
`/mnt/PokeOS/vault/<game id>/<YYYYmmdd-HHMMSS>-<sha8>.sav` (newest 30 kept).
Restore by copying a snapshot over the game's `.sav` with the game closed,
or on a PC: `pokecore-cli vault-list /mnt/PokeOS <label>`.
Note: emulator *save states* are separate from `.sav`; loading an older
save state and then saving in-game can undo a transfer.

## Getting back to the stock launcher
`frontend set retrofe` (or `gmenu2x`) from a shell, or delete
`/mnt/FunKey/.frontend` and edit it to `retrofe`.
The recovery partition from upstream FunKey-OS is unchanged.

## Corrupt HOME layout
`boxes.bin` is rebuilt from `records/` automatically; the damaged file is
kept as `boxes.bin.corrupt-<time>`.
