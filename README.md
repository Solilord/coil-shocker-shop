# Coil Shocker Shop

**Buy the Coil Shocker (stun gun) natively in GTA VI's own gun shop menu, like any other weapon.** No trainer and no extra mod menu.

The weapon is already in the game, but the shops do not offer it. This mod adds it to the original shop menu in offline story mode. The game itself handles the purchase, the money and the inventory.

> **Beta 0.9.0.** Unofficial fan project, not affiliated with or endorsed by Rockstar Games or Take-Two. Contains no game files. Back up your saves first.

## Features

- **Native purchase:** uses the game's own shop menu, with its weapon picture, stats, price and check mark
- Coil Shocker in the pistol section of the gun shop, $450
- Check mark once you own the weapon or have it equipped
- A new Coil Shocker comes with 12 rounds
- Ammo in the shop: 4 rounds for $20
- Carry up to 36 rounds (12 in the magazine, 24 in reserve) instead of 12
- Prices, pack size and carry limit can be changed in two `.ini` files

## Screenshots

| Gun shop | Weapon stats |
|---|---|
| ![Coil Shocker in the gun shop for $450](docs/images/shop.png) | ![Damage, accuracy, handling and range of the Coil Shocker](docs/images/stats.png) |

| Weapon wheel, 12 + 24 rounds | Shop tile | Already owned |
|---|---|---|
| ![Coil Shocker in the weapon wheel with 12 rounds loaded and 24 in reserve](docs/images/weapon-wheel.webp) | ![Coil Shocker tile in the shop menu](docs/images/icon.png) | ![Coil Shocker tile with a check mark once you own it](docs/images/owned.png) |

The screenshots show the German version of the game.

## Requirements

- GTA VI **1.0.2.1** on PC, offline. On any other game build the plugins switch themselves off.
- [VISE](https://github.com/letilav0/VISE) on Windows. Tested with VISE **0.9.10** on Larp More Better 0.6.3 and Anachronic 1.0.3. Newer VISE versions and other runners are untested.

## Install

1. Close the game.
2. Copy everything from the `plugins` folder of the ZIP into VISE's `plugins` folder, next to your runner's `.exe`.
3. Start the game and visit a gun shop.

All four `.asi` files belong together:

| File | Purpose |
|---|---|
| `coil-shocker-native.asi` | puts the weapon into the shop and sets its price |
| `coil-shocker-root.asi` | lets the shop sell it instead of showing "sold out" |
| `coil-shocker-owned.asi` | shows the check mark once you own it |
| `coil-shocker-ammo.asi` | sells ammo and raises the carry limit |

## Settings

`coil-shocker-native.ini`: `price`, the weapon's price.

`coil-shocker-ammo.ini`: `pack` (rounds per pack, 1-12; a new weapon comes with three packs), `price` (per pack), `max` (most rounds you can carry, 12-999), `name` (shop name of the ammo, used only if the game has none).

Restart the game after a change.

## Known limits

- The Coil Shocker cannot be customized. The game has no parts for it, so the customization menu stays closed.
- Not every gun shop has been tested.
- A short stutter can occur while the game loads.
- Put away the Coil Shocker and the shop may offer it again. Do not pay twice.

## Uninstall

Close the game and delete the `coil-shocker-*` files from the `plugins` folder. The mod does not edit save files itself. The game does save the weapon and ammo you bought; how a save with them behaves without the mod is untested.

## Problems

Look for lines with `[Coil` in `vise.log` and include them in your report, along with your VISE version and runner. Check the log for personal paths before you post it.

## Build

Run `build.cmd` with Visual Studio 2022 (C++ x64 tools). The result is in `build\`.
`tests/run.sh` runs offline tests on Linux or WSL with g++. The native shop plugin has no offline test.
The released `coil-shocker-root.asi` was built with MinGW-w64, the other three with Visual Studio 2022.

## License

[MIT](LICENSE). `sdk/vise.h` comes from [VISE](https://github.com/letilav0/VISE) by letilav0, also [MIT](sdk/LICENSE-VISE.txt).
