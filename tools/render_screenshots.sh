#!/bin/sh
# Renders documentation screenshots with the headless backend using a fully
# synthetic demo environment (header-only ROM stubs, generated saves).
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="${1:-$ROOT/docs/screenshots}"
DEMO="$(mktemp -d)"
trap 'rm -rf "$DEMO"' EXIT
"$ROOT/build/host/pokecore-cli" demo "$DEMO" >/dev/null
mkdir -p "$OUT"
# Two synthetic journal sessions for the Journal screenshot.
mkdir -p "$DEMO/data"
cat > "$DEMO/data/journal.txt" <<'JRNL'
S 1797500000 0 Pokémon Emerald
E 1 72 0 0
E 3 252 253 0
E 4 253 12 16
E 2 263 4 0
E 2 280 5 0
S 1797590000 0 Pokémon Crystal
E 1 45 0 0
E 5 1 3 0
E 2 215 23 0
E 4 157 38 40
JRNL
run() {
    POKEOS_DATA="$DEMO/data" POKEOS_ROMS="$DEMO/roms" HOME="$DEMO/home" POKEOS_SHOTDIR="$OUT" \
    POKEOS_FAKE_BATTERY=76 POKEOS_HIDE_CLOCK=1 POKEOS_SCRIPT="$1" "$ROOT/build/host/pokeos-headless"
}
# Pokémon Buddy first, so the Home screenshots show it.
run "right a shot:46-buddy-choose a"
run "right a shot:47-buddy a shot:48-buddy-feed b right a shot:49-buddy-play left shot:50-buddy-play-result"
run "shot:01-home down shot:02-home-focus a shot:03-adventures x shot:04-game-details"
run "down right a shot:05-pico-home y shot:29-pico-red a shot:30-gen1-summary-info right shot:31-gen1-summary-stats right shot:32-gen1-summary-moves right shot:40-gen1-summary-inspect"
run "down right a y y shot:24-pico-crystal a shot:25-gen2-summary-info right shot:26-gen2-summary-stats right shot:27-gen2-summary-moves right shot:41-gen2-summary-inspect"
run "down right a y y y shot:06-pico-emerald right a shot:07-summary-info right shot:08-summary-stats right shot:09-summary-moves right shot:39-summary-inspect"
run "down down a shot:10-pokedex down down down a shot:11-dex-entry b y shot:44-living-dex x shot:45-living-dex-next"
run "down down right a shot:33-trainer-red right shot:28-trainer-crystal right shot:12-trainer"
run "down down down a shot:13-settings down shot:14-settings-writes a shot:15-enable-writes-dialog"
# Japanese names (setting persists in config.ini between runs), then back off.
run "down down down a down down a b"
run "down right a y y y right a shot:19-summary-japanese"
run "down down a down down down shot:20-pokedex-japanese"
run "down down down a down down a b"
# Full deposit then withdraw on the synthetic saves (writes enabled first).
run "down down down a down a a b up up right a y y y x shot:16-deposit-confirm a shot:17-deposit-done y y y shot:18-home-after-deposit"
# Gen I -> HOME -> Gen II (Time Capsule conversion); START picks the destination.
run "down right a y x shot:34-gen1-deposit-confirm a y start right shot:35-home-gen1-record x shot:36-withdraw-converted a shot:37-withdraw-converted-done"
run "down down down right a shot:38-journal"
run "down a down down y shot:42-events-emerald"
run "down a down y shot:43-events-crystal"
run "down down down a down down down down a shot:21-save-backups down down a shot:22-backup-list a shot:23-restore-confirm"
# The firmware PNG writer stores uncompressed deflate blocks (no zlib on
# device); recompress for the repository when Pillow is available.
python3 -I -c 'import sys,glob
from PIL import Image
for f in glob.glob(sys.argv[1]+"/*.png"): Image.open(f).save(f, optimize=True)' "$OUT" 2>/dev/null || true
echo "screenshots written to $OUT"
