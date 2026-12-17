# Roadmap

| Milestone | Scope | State |
|---|---|---|
| M0 Research | upstream pins, toolchain, licenses, capability matrix | done (docs) |
| M1 Baseline firmware | reproduce upstream RG Nano image | done (image built, sha256 recorded); PokéOS image also built; device boot pending |
| M2 Launcher | PokéUI, library, launch hand-off, themes | done on host + QEMU; needs device test |
| M3 PokéCore Gen III read | RSE/FRLG all languages read | done (synthetic) |
| M4 PICO HOME writes | journaled deposit/withdraw, vault, recovery | done (synthetic); device + real-save verification pending |
| M5 LiveLink | not started | – |
| M6 Gen I/II adapters | read boxes/party/dex | Gen II intl read-only done (synthetic); Gen I not started |
| M7 PokéStudio | desktop companion around pokecore-cli | not started |
| M8 Regional fan projects | research + lawful patch workflow | not started |
| M9 Release | license choice, device QA, signed images | blocked on D-010 + hardware tests |

## Next concrete steps
1. Device test plan (needs the user's RG Nano; the user writes the SD card): boot, input map, launch/return, battery reading, power-off during transfer, Gen II browsing.
2. Real-save verification with the user's own saves (never committed): read-only inspect first (Gen II and Gen III), then Gen III transfers on copies.
3. Gen I save adapter (read-only first), from pret/pokered + pokeyellow symbol tables.
4. Enable JP Gen III writes after text verification; Japanese Gen II layout.
