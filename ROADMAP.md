# Roadmap

| Milestone | Scope | State |
|---|---|---|
| M0 Research | upstream pins, toolchain, licenses, capability matrix | done (docs) |
| M1 Baseline firmware | reproduce upstream RG Nano image | build running/finished — see PROJECT_STATUS.md |
| M2 Launcher | PokéUI, library, launch hand-off, themes | done on host + QEMU; needs device test |
| M3 PokéCore Gen III read | RSE/FRLG all languages read | done (synthetic) |
| M4 PICO HOME writes | journaled deposit/withdraw, vault, recovery | done (synthetic); device + real-save verification pending |
| M5 LiveLink | not started | – |
| M6 Gen I/II adapters | read boxes/party/dex | not started |
| M7 PokéStudio | desktop companion around pokecore-cli | not started |
| M8 Regional fan projects | research + lawful patch workflow | not started |
| M9 Release | license choice, device QA, signed images | blocked on D-010 + hardware tests |

## Next concrete steps
1. Finish baseline image, then `firmware/build.sh pokeos`; record sha256.
2. Device test plan (needs the user's RG Nano and their approval to write an SD card): boot, input map, launch/return, battery reading, power-off during transfer.
3. Real-save verification with the user's own saves (never committed): read-only inspect first, then transfers on copies.
4. Japanese font (Droid Sans Fallback subset) so JP names/titles can be displayed; then enable JP writes after text verification.
5. Gen II then Gen I save adapters (read-only first).
6. Vault restore UI.
