# POKÉ WAR — Pokémon FireRed Battle Draw

A real-time Pokémon FireRed sandbox battle simulator inspired by [neal.fun/battle-draw](https://neal.fun/battle-draw/), written in **[Blood](https://github.com/anomalyco/blood) + raylib 5.5** and compiled to both **native macOS** and **WebAssembly** (Blood LLVM IR → Emscripten + `libraylib.a`).

## Features
- **56 Iconic Kanto & Baby Pokémon (FireRed / Gen III)** across 7 tabs (**Starters**, **Route 1**, **Early**, **Babies**, **Kanto**, **Special**, **Legend**) using authentic GBA sprites.
- **XP-Driven FireRed Moves**: Every Pokémon gains XP in combat, levels up (earning veteran star badges & stat boosts), and occasionally unleashes stronger FireRed attacks as its XP grows (`Scratch → Ember → Flamethrower → Fire Blast`, `Quick Attack → Thunder Shock → Thunderbolt → Thunder`, `Vine Whip → Razor Leaf → Solar Beam`, `Ditto Transform`, `Mew Metronome`, `Electrode Explosion`, and more).
- **Authentic Gen-III 17-Type Element Chart**: Full dual-type effectiveness (`0x` Immune, `0.25x`, `0.5x`, `1x`, `2x`, `4x`), `1.5x` STAB, status effects (Burn, Freeze, Paralyze, Poison), and an interactive in-game `2×` Type Chart viewer (`T`).
- **Interactive FireRed Terrain & Emergent Reactions**:
  - **Water**: Boosts Water types, hurts Fire types, conducts **Electric chain lightning** across ponds!
  - **Ice**: Low-friction sliding; Fire moves melt Ice into Water; Ice moves freeze Water into Ice!
  - **Lava**: Boosts Fire types, scorches others; Water cools Lava into basalt!
  - **Tall Grass**: Heals Grass types; Fire moves ignite spreading wildfire!
  - **Kanto Trees**: Oak & pine cover; Flying types glide over; Fire burns trees down to charred skeletons!
  - **Berry Bushes**: Injured Pokémon detour to eat Oran/Sitrus berries for HP + XP!
  - **Boulders & Voltorb Mines**: Smashable rock cover and chain-detonating Pokéball traps!
- **Team Battle Mode & Victory Stats**: Split-arena Red Team vs Blue Team mode with a live stepped `UNITS STANDING` chart and species breakdown Victory Modal.
- **Heckswarm-Scale Non-Deterministic Engine (up to 16,384 simultaneous Pokémon):**
  - Compact swap-remove unit pool + O(1) linked-list Spatial Hash (`grid_head` / `grid_next`, zero bucket caps) + Causal Macro Sectors (`SECTOR_FLOW` vs `SECTOR_ACTIVE` combat escalation) + O(N) linear counting-bucket Y-sort + multi-core native stepping (`pthreads`).
  - **Domino Bowling Knockback Physics (`STATE_LAUNCHED`):** Heavy FireRed attacks & explosions launch Pokémon tumbling backward into crowds behind them, transferring velocity and dealing chain domino crush damage!
  - **Expanded `3072×1920` Battlefield with Tactical Zoom (`Z`) & `+1,000` Swarm Surge (`H`).**
- **Procedural GBA Chiptune SFX**: Synthesized retro sound effects with zero external audio files.

## Controls
| Input | Action |
|---|---|
| **Left-click / drag** | Paint Pokémon or terrain |
| **Right-click / drag** (or `E`) | Erase |
| **Scroll wheel** (or `[` / `]`) | Resize brush (`Alt + Scroll` to zoom) |
| **Tap Space** | Play / Pause (or Start Team Battle) |
| **Hold Space + Move** | Pan camera smoothly across the `3072×1920` battlefield |
| **Z** (or `Z` button) | Toggle Tactical Satellite Zoom (`100% ↔ 48%`) |
| **H** | Unleash **+1,000 Pokémon Swarm Surge** |
| **WASD / Arrows / Middle-drag** | Pan camera (`0` resets view) |
| **C** | Clear battlefield |
| **T** | Open / close Gen-III Type Chart |
| **M** | Mute / unmute audio |
| **Tab** | Hide / show UI |

## Build Locally
```bash
# Typecheck & run Blood unit tests
make check && make test

# Native macOS (Blood + raylib 5.5)
make native && ./build/poke_war

# WebAssembly (Blood wasm32 IR + Emscripten + raylib 5.5)
make web
python3 -m http.server 8000 --directory web
```
