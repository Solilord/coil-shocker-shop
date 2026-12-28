<a href="https://github.com/Solilord/special-weapons-buyable"><img src="docs/images/successor.svg" alt="This mod has been replaced by Special Weapons Buyable. Get the new version." width="100%"></a>

> [!CAUTION]
> ## Do not install this version anymore
> **Use [Special Weapons Buyable](https://github.com/Solilord/special-weapons-buyable) instead.** New versions appear only there.
>
> - Sells the Coil Shocker **and the Flare Gun**
> - Fixes **ammo being lost** after a full restart of the game
>
> **Switching?** Delete `coil-shocker.asi` and `coil-shocker.ini` first, then install the new mod.
>
> ### [➡️ Download Special Weapons Buyable](https://github.com/Solilord/special-weapons-buyable/releases/latest)

---

<img src="docs/icons/logo.svg" alt="" width="80">

# Coil Shocker Shop

**Buy the Coil Shocker (stun gun) natively in GTA VI's own gun shop menu, like any other weapon.** No trainer and no extra mod menu.

The weapon is already in the game, but the shops do not offer it. This mod adds it to the original shop menu in offline story mode. The game itself handles the purchase, the money and the inventory.

> **⚠️ Requires [VISE](https://github.com/letilav0/VISE) (VI Script Extender).** Install VISE first. Without it this mod does nothing.

> **Beta 0.9.0.** Unofficial fan project, not affiliated with or endorsed by Rockstar Games or Take-Two. Contains no game files. Back up your saves first.

## <img src="docs/icons/features.svg" alt="" width="22"> Features

- **Native purchase:** uses the game's own shop menu, with its weapon picture, stats, price and check mark
- Coil Shocker in the pistol section of the gun shop, $450
- Check mark once you own the weapon or have it equipped
- Ammo for it in the shop's ammo section
- One plugin file, one settings file

### Ammo

| | |
|---|---|
| With a new Coil Shocker | 12 rounds, one full magazine |
| In the shop | 4 rounds for $20 |
| Carry limit | 36 rounds: 12 in the magazine, 24 in reserve (the game allows only 12) |

All of this can be changed, see [Settings](#-settings).

## <img src="docs/icons/screenshots.svg" alt="" width="22"> Screenshots

| Gun shop | Weapon stats |
|---|---|
| ![Coil Shocker in the gun shop for $450](docs/images/shop.png) | ![Damage, accuracy, handling and range of the Coil Shocker](docs/images/stats.png) |

| Weapon wheel, 12 + 24 rounds | Shop tile | Already owned |
|---|---|---|
| ![Coil Shocker in the weapon wheel with 12 rounds loaded and 24 in reserve](docs/images/weapon-wheel.webp) | ![Coil Shocker tile in the shop menu](docs/images/icon.png) | ![Coil Shocker tile with a check mark once you own it](docs/images/owned.png) |

The screenshots show the German version of the game.

## <img src="docs/icons/requirements.svg" alt="" width="22"> Requirements

- GTA VI **1.0.2.1** on PC, offline. On any other game build the plugin switches itself off.
- **[VISE](https://github.com/letilav0/VISE) on Windows, required.** It loads the mod and has to work before you install it. Some runners already include it. Tested with VISE **0.9.10** on Anachronic 1.0.3. Newer VISE versions and other runners are untested.

## <img src="docs/icons/install.svg" alt="" width="22"> Install

1. Install [VISE](https://github.com/letilav0/VISE) if your runner does not include it. Start the game once: a `vise.log` next to your runner's `.exe` shows that it works.
2. Close the game.
3. Open the ZIP and copy `coil-shocker.asi` and `coil-shocker.ini` into VISE's **`plugins`** folder.
4. Start the game and visit a gun shop.

**`plugins`, not `mods`.** The right folder sits next to your runner's `.exe` and already contains files such as `vise-menu.asi`. With Larp More Better and Anachronic it is `bin\plugins`:

```
bin\
  larp.exe
  vise.ini
  plugins\
    vise-menu.asi
    coil-shocker.asi   <- here
    coil-shocker.ini   <- here
```

The `mods` folder belongs to other loaders. VISE does not load plugins from there.

To check it, open `vise.log` next to the `.exe` after the game has started. It should say `loaded plugin 'coil-shocker.asi'`.

## <img src="docs/icons/settings.svg" alt="" width="22"> Settings

Open `coil-shocker.ini` with a text editor and restart the game after a change.

| Section | Setting | Default | Meaning |
|---|---|---|---|
| `[shop]` | `price` | 450 | price of the Coil Shocker |
| `[ammo]` | `pack` | 4 | rounds per pack, 1-12. A new Coil Shocker comes with three packs |
| `[ammo]` | `price` | 20 | price per pack |
| `[ammo]` | `max` | 36 | most rounds you can carry, magazine included, 12-999 |
| `[ammo]` | `name` | Coil Shocker Cartridges | name of the ammo in the shop, used only if the game has none |

## <img src="docs/icons/limits.svg" alt="" width="22"> Known limits

- The Coil Shocker cannot be customized. The game has no parts for it, so the customization menu stays closed.
- Not every gun shop has been tested.
- A short stutter can occur while the game loads.
- Put away the Coil Shocker and the shop may offer it again. Do not pay twice.

## <img src="docs/icons/uninstall.svg" alt="" width="22"> Uninstall

Close the game and delete `coil-shocker.asi` and `coil-shocker.ini` from the `plugins` folder. The mod does not edit save files itself. The game does save the weapon and ammo you bought; how a save with them behaves without the mod is untested.

## <img src="docs/icons/problems.svg" alt="" width="22"> Problems

Look for lines with `[Coil` in `vise.log` and include them in your report, along with your VISE version and runner. Check the log for personal paths before you post it.

## <img src="docs/icons/build.svg" alt="" width="22"> Build

Run `build.cmd` with Visual Studio 2022 (C++ x64 tools). The result is in `build\`. `build.cmd test` also builds and runs the Windows test of the finished plugin.

`src/coil_shocker.cpp` joins the four parts into one plugin:

| Part | Purpose |
|---|---|
| `coil_shocker_native.cpp` | puts the weapon into the shop and sets its price |
| `coil_shocker_root.cpp` | lets the shop sell it instead of showing "sold out" |
| `coil_shocker_owned.cpp` | shows the check mark once you own it |
| `coil_shocker_ammo.cpp` | sells ammo and raises the carry limit |

`tests/run.sh` runs offline tests of root, owned and ammo on Linux or WSL with g++. The native part has no detailed offline test.

## <img src="docs/icons/support.svg" alt="" width="22"> Support

The mod is free. If you like it, you can buy me a coffee:

[![Support me on Ko-fi](docs/icons/ko-fi.svg)](https://ko-fi.com/solilord)

## License

[MIT](LICENSE). `sdk/vise.h` comes from [VISE](https://github.com/letilav0/VISE) by letilav0, also [MIT](sdk/LICENSE-VISE.txt).
