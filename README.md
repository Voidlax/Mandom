# Mandom

Ringo Roadagain's Stand from *Steel Ball Run*, in GTA VI. Put on his watch, turn it, and the last **6 seconds** never happened. No more, no less.

![Mandom](https://raw.githubusercontent.com/Voidlax/Mandom/main/docs/stand.png)

It is not a video. The world really runs backwards: you, the people, the traffic, explosions, bullets, sound. You can look around while it does, and you play on from there.

By Voidlax. Built on [Tenet-VI](https://github.com/Wilnox23/Tenet-VI) by Wilnox23, which does the hard part.

> Offline story mode only.

## What you get

- **Ringo's Watch** in Jason's wardrobe, with the other watches, from the first start. Own model, and the hand really ticks back when you turn it. With the watch on you have the power. Take it off and nothing happens.
- Everything stands still, the hand jumps back, the world follows. Then 6 seconds before you can do it again.
- **Mandom** itself on your shoulder.
- Ringo's voice in Japanese with English captions: 32 lines, picked by what is going on. He doesn't talk every time.
- People remember. Rob a shop, turn it back, and the clerk still knows your face. Your stars stay too.
- A bullet that hits the watch turns it as well.

## What you need

- GTA VI `1.0.2.1` in Vodka. Made and tested with Vodka Continued 1.1.3
- [VISE](https://github.com/0x000NULL/vicehook/releases) 1.1.0, with its plugin `vise-textures.asi` in `plugins`. Without that one the watch has the wrong picture on it

On any other version of the game it says so on the screen and stays off.

## Install

1. Close the game and back up your saves.
2. Open the zip and copy the folders `plugins` and `mods` into your Vodka folder, the one with `plugins` and `mods` already in it.
3. Start the game and load your story.
4. Go to Jason's wardrobe, open the watches and put on **Ringo's Watch**.

It worked when `vise.log` has a line `Mandom: loaded` and another `Mandom: Ringo's Watch is in the wardrobe`.

The first start takes a few seconds longer in the background, so give it a moment before the first turn.

## Buttons

| | DualSense | Xbox | Keyboard |
|---|---|---|---|
| Turn the watch | **L1 + R1** together, 0.4 s | **LB + RB** together, 0.4 s | **Page Down** |

A DualSense works over Bluetooth too. With less than a second to go back to you only hear a dull click.

Any other button or key can be set, see below. One button alone still does what it always does in the game when you only tap it.

## Settings

`Mandom.ini` appears in `plugins` after the first start. Change it, save it, and the game takes it over within two seconds. Delete it to get the normal one back.

| | | Normally |
|---|---|---|
| `pad` | one button or two pressed together: `L1 R1 L2 R2 L3 R3 Cross Circle Square Triangle Up Down Left Right`, or `LB RB LT RT LS RS A B X Y`, or `none` | `L1 + R1` |
| `press` | seconds they are held for | `0.4` |
| `key` | a letter, a number, `F1` to `F24`, `PageUp`, `Home`, `End`, `Insert`, `Delete`, `Numpad0` to `Numpad9`, or `none` | `PageDown` |
| `mode` | `tap`: one press goes all the way back. `hold`: only as long as you hold it | `tap` |
| `seconds` | how far back, 1 to 15 | `6` |
| `wait` | seconds before it can be turned again, `0` for none | `6` |
| `freeze` | seconds everything stands still first | `0.6` |
| `speed` | seconds of the past for each second, 0.5 to 3 | `1.5` |
| `needs_watch` | `off`: works without the watch on | `on` |
| `memory` | `off`: everybody forgets, and the stars go back too | `on` |
| `shot` | a bullet that hits the watch turns it. Not with `mode = hold` | `on` |
| `sound` | 0 to 100 | `70` |
| `voice` | what Ringo says | `on` |
| `captions` | `english`, `japanese` or `off` | `english` |
| `words` | what is written on the screen, and the longer first stop for it | `on` |
| `rumble` | | `on` |
| `effect` | `sandevistan`: the drawn world. `basic`: only a blue tint, for a slow computer. `none` | `sandevistan` |
| `watch`, `stand`, `gesture` | the big dial, Mandom, the hand going to the watch | `on` |
| `background_strength` | 0 is the normal world, 100 is all drawn | `100` |

## What goes back

- You, people, animals and vehicles: where they were, how fast, what they were doing, clothes, wheels, dents, wounds and deaths
- Traffic the game had already taken away, with its drivers
- Explosions, fire, smoke, burns, grenades, rockets, bullets and your ammo
- Signs, fences and other things you ran over
- Doors of buildings, and things you picked up, put down, dropped or ate
- The sound, played backwards

## What doesn't

- **Stars** stay on purpose. `memory = off` gives them back
- Your criminal profile, and how characters feel about you
- Trains: never tried
- An open parachute is there but can't be seen while time runs back
- Now and then a car the game had taken away doesn't come back
- It does nothing in cutscenes and while you change character
- Only Jason has the watch for now

## Known problems

- The frame rate drops while time runs back, most of all after driving fast.
- VI-Emotes is fine. Other mods that change animations, like Kerosene, use the same place in the game: time still goes back but people slide. `vise.log` then says `Bones OFF`.
- Not tried yet: opening a save made with the watch on after the mod is gone. Take it off and save first.
- Page Down also moves in some menus. Change `key` if that is in your way.
- Tenet-VI crashed a few times in testing without a known cause. One cause was found and fixed here, there may be more.

If it crashes, send me `vise.log`, copied **before** you start the game again. Take your Windows user name out of it first.

## Remove

Close the game and delete `plugins\Mandom.asi`, `plugins\Mandom.ini`, `plugins\Mandom-watch.txt`, `mods\stream\mandom` and `mods\textures\mandom`. Take the watch off and save before you do.

## Build it

Visual Studio 2022 (MSVC x64) and CMake 3.21 or newer. In Git Bash, `./b.sh` builds and runs the tests, `./pack.sh` makes the zip.

`src/plugin.cpp` is the main loop, `src/mandom.cpp` the timing of a turn, `src/watch.cpp` the wardrobe, `src/lines.cpp` what he says and when, `src/effect.cpp` the picture and the settings. The rest is mostly Tenet-VI. The scripts in `assets/make` made the model, the picture and the sounds; what they were made from is not in here.

## Credits

- [Tenet-VI](https://github.com/Wilnox23/Tenet-VI) by **Wilnox23**, GPL-3.0. Mandom is GPL-3.0 too ([LICENSE](./LICENSE))
- **VISE / ViceHook** SDK by Ethan Aldrich, [MIT](./SDK/LICENSE-vicehook)
- **GTA VI NativeDB**, [CC BY 4.0](./SDK/LICENSE-nativedb)
- **Kerosene**, [MIT](./licenses/Kerosene-MIT.txt): police records (Gamen0ut), putting clothes on (nvianin, arcalone)
- **MinHook** by Tsuda Kageyu, [BSD-2-Clause](./licenses/MinHook-BSD.txt)
- **Clairikus** for the wardrobe natives, **Leonida Outfitters** for how a watch gets on the right wrist, **Modmee** for the clothing writer the model was saved with (GPL-3.0)
- *JoJo's Bizarre Adventure: Steel Ball Run* by **Hirohiko Araki** (Shueisha): the lettering, the bubbles, the dial and the Stand
- *JoJo: Eyes of Heaven* and *All-Star Battle R* by **CyberConnect2** (Bandai Namco): the time stop, the ticking and the voice
- [Clock wind sounds](https://opengameart.org/content/clock-wind-sounds) by Brian MacIntosh, CC0
- The bubbles are set in Shippori Antique and Zen Kaku Gothic, both OFL

Not affiliated with Rockstar Games, Take-Two Interactive or any of the above.
