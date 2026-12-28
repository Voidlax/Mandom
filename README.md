# Mandom

Time rewind mod for GTA 6 based on Ringo Roadagain from Steel Ball Run. You put on his watch, turn it, and you're back where you were 6 seconds ago.

![Mandom](https://raw.githubusercontent.com/Voidlax/Mandom/main/docs/stand.png)

Everything around you rewinds too, so people, cars, explosions, bullets, even the sound. You can move the camera while it happens and you keep playing from there.

Made by Voidlax on top of [Tenet-VI](https://github.com/Wilnox23/Tenet-VI) by Wilnox23. The rewind itself is mostly their work, go check it out.

Story mode only.

## What's in it

- Ringo's Watch, in Jason's wardrobe with the other watches. You have it from the start. Only works while you're wearing it
- the hand on the watch actually ticks back
- Mandom shows up on your shoulder
- 6 seconds back, then you wait 6 seconds before the next one
- Ringo's voice in Japanese with English captions. 32 lines, and he stays quiet sometimes so it doesn't get annoying
- people remember what you undid. If you rob a shop and rewind, the clerk still knows your face and you keep your stars (can be turned off)
- getting shot in the watch sets it off, like in the manga

## What you need

- GTA VI `1.0.2.1` in Vodka. Made and tested with Vodka Continued 1.1.3
- [VISE](https://github.com/0x000NULL/vicehook/releases) 1.1.0, with its plugin `vise-textures.asi` in `plugins`. Without it the watch has the wrong texture

If your game is another version the mod tells you and doesn't turn on.

## Install

1. Close the game and back up your saves.
2. Open the zip and copy the folders `plugins` and `mods` into your Vodka folder, the one with `plugins` and `mods` already in it.
3. Start the game and load your story.
4. Go to Jason's wardrobe, open the watches and put on **Ringo's Watch**.

If it's not there, look in `vise.log` for `Mandom: loaded` and `Mandom: Ringo's Watch is in the wardrobe`.

Give it a few seconds after the first start before you use it, it's still loading stuff.

## Buttons

| | DualSense | Xbox | Keyboard |
|---|---|---|---|
| Turn the watch | **L1 + R1** together, 0.4 s | **LB + RB** together, 0.4 s | **Page Down** |

DualSense works over Bluetooth too. If you only hear a dull click, there's less than a second to go back to.

You can change all of them in the settings.

## Settings

They're in `plugins\Mandom.ini`, which shows up after the first start. You can edit it while the game is running. Delete it to reset everything.

| | | Default |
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

## What gets rewound

- You, people, animals and vehicles: where they were, how fast, what they were doing, clothes, wheels, dents, wounds and deaths
- Traffic the game had already taken away, with its drivers
- Explosions, fire, smoke, burns, grenades, rockets, bullets and your ammo
- Signs, fences and other things you ran over
- Doors of buildings, and things you picked up, put down, dropped or ate
- The sound, played backwards

## What doesn't

- Stars, on purpose. Set `memory = off` if you want them to go away
- Your criminal profile, and how characters feel about you
- Trains, I haven't tried them
- An open parachute goes invisible during the rewind
- Now and then a car the game had taken away doesn't come back
- Cutscenes and character switches, it doesn't work during those
- Lucia doesn't have the watch yet

## Known problems

- Fps drops during the rewind, more if you were driving fast.
- With other animation mods like Kerosene people slide around instead of moving properly (`vise.log` says `Bones OFF`). VI-Emotes is fine.
- I haven't tried loading a save with the watch still on after removing the mod, so take it off and save first.
- Page Down also does things in some menus, change `key` if it bothers you.
- It can still crash sometimes. I fixed one crash that came from Tenet-VI, there might be more.

If it crashes open an issue with your `vise.log`. Copy it before you start the game again because it gets overwritten, and take your Windows username out of it.

## Remove

Close the game and delete `plugins\Mandom.asi`, `plugins\Mandom.ini`, `plugins\Mandom-watch.txt`, `mods\stream\mandom` and `mods\textures\mandom`. Take the watch off and save before you do.

## Build it

Visual Studio 2022 (MSVC x64) and CMake 3.21 or newer. In Git Bash, `./b.sh` builds and runs the tests, `./pack.sh` makes the zip.

`src/plugin.cpp` is the main loop, `src/mandom.cpp` the timing of a turn, `src/watch.cpp` the wardrobe, `src/lines.cpp` what he says and when, `src/effect.cpp` the picture and the settings. The rest is mostly Tenet-VI. `assets/make` has the scripts for the model, texture and sounds, but not the files they need.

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
