# HyperViper Menu

A Gorilla Tag mod menu for rooted Quest headsets, with its own launcher app: 21 categories, 485 mods
and settings (505 in the Steam version), saved settings, an on-screen list of enabled mods, and 10 themes. The main theme,
**HyperViper**, fades from purple to black and back. **ii Orange** and the others are in Menu Settings. The magnifying glass opens
a search with a keyboard, and the menu floats in front of you.

By default, mods run only outside a lobby or in private/modded lobbies. Public and unknown lobbies
lock mods until the lobby state is safe. Mods change only your own player, what you see and the rules of a lobby you host. The only
ones that act on other players are in the **Tag Mods** tab. They tag and untag, and work only on players
who agreed, or in a private lobby with the code HYPERVIPER. Never in a public lobby. Without being its host you can only tag, and the menu takes you to the player for it. Modding can still get your account banned.

The lobby restriction has an explicit CMake override:
`-DHV_FORCE_ALLOW_ALL_LOBBIES=ON`. It is off by default.

## HyperViper Launcher

An app for the headset that gets the newest menu, runs the commands and starts the game.

- **Launch**: a green light and "Rooted! Ready To Launch" means the button works. With a red light and
  "Not Rooted", turn root on and press Check Again.
- **Updates**: the installed build, and a button to get the newest one.
- **Console**: what the commands printed. Copy this if something goes wrong.
- **Settings**: when to update, whether to always restart the game, the update address, the root command.

**[Download the launcher](https://github.com/skiddotlol/HyperViper-Menu/raw/updates/HyperViper-Launcher.apk)** on the headset,
then install it from a root shell:

    cp /sdcard/Download/HyperViper-Launcher.apk /data/local/tmp/ && pm install -r /data/local/tmp/HyperViper-Launcher.apk

A copy of the menu is inside the app, and new builds come from this project's GitHub page, so it
works anywhere.

### Making and publishing updates

Double-click `HyperViper Server.pyw` on the PC. When you save a change in `src`, it compiles it.
Launchers on the same Wi-Fi get that build straight away, so you can try it first. **Publish to
everyone** sends the build and its source code to GitHub, and every launcher gets it the next time it checks. If the code has an error, the launcher shows the file and line and keeps the last build
that worked.

The first time, Windows asks whether Python may use the network. Allow it, or a headset on your Wi-Fi
can't connect. The first publish opens GitHub's sign-in. Publishing replaces the files on GitHub with
the ones on the PC, so make changes on the PC, not on the website.

It needs Python with `pip install cryptography`, Git, the Android NDK in `android-ndk-r29` in your user
folder (or `ANDROID_NDK_HOME`), CMake and Ninja.

The menu runs as root, so the launcher only installs builds signed by the PC it was built on. The keys
are in `.hyperviper` in your user folder. **Never share that folder**, and back it up: without it you
can't update launchers you already gave out.

## Controls

- Hold **Y** (left controller) to show the menu on your left hand.
- **ImGui Menu**, in Menu Settings, turns the menu into a window that floats in front of you. Press **Y** to open and close
  it, point with your right hand, pull the trigger to click, scroll with the right stick and hold grip to move it.
- **Watch Menu**, in Menu Settings, puts a watch on your left wrist. Tap it with your right hand and a see-through screen with
  every mod opens in front of you, in the colors of your theme. Press its buttons with your finger. Tap the watch again to close it.
- Touch buttons with the small ball in front of your right hand. The side bars change page.
- Hold **A** while you press a mod to read what it does and how to use it, without switching it on. The side buttons go to
  the next one. With Right Hand Menu it is **X**, and in the ImGui Menu it works the same way.
- **Enabled**, at the top of the first page, lists what is on. Press one there to switch it off.
- **Bot** moves your own second account in the Steam version of the game. See Your own bot below.
- **Rig** changes how your own monkey looks to you and to the others in your lobby.
- **Projectiles** drops, launches or places the game's own throwables. Everyone in the lobby sees them.
- **Advantages** has tag mods for yourself, and tag or infection rules for a lobby that you host.
- **Tag Mods** tags and untags players who agreed. Send them a message with what the sign means, press **Ask to Join**, and
  whoever holds a hand on their head for 3 seconds joins. The same sign stops it. Untagging needs you to be the host.
- **Sound** plays the game's own sounds. Only you hear them.
- **Soundboard** plays sounds from MyInstants for everyone in the lobby. In the Steam version, **Import MP3...** or **Own Sounds Folder** adds your own MP3, OGG and WAV files in Own Sound 1 to Own Sound 16.
- **Microphone** stays muted when you want it to.
- **Return** goes back to the categories. **Disconnect** leaves the lobby.
- **Other HyperViper users** in the same private or modded lobby see your visual mods, effects and open menu, with its page
  and what you press, and you see theirs. The top of the menu counts them, also when they have an older or newer build: what yours
  doesn't know yet is left out instead of hiding them. What you type in the search and your bot code are never shared. The note this
  uses is part of your player in that lobby, so other modders there could find it. It is never sent in a normal public
  lobby. **Hide From Menu Users** in Menu Settings switches off sharing yours.
- The button a mod uses is in its name: A, B, X, LT/RT (triggers), LG/RG (grips), LS/RS (sticks).

What you switch on is saved in the game's own folder
(`files/hyperviper-menu.txt`). If the game closes within 10 seconds of the mods coming on, they stay
off next time in case one of them crashed it.

## The Steam version

**[Download the Steam launcher](https://github.com/skiddotlol/HyperViper-Menu/raw/updates/HyperViper-Steam-Launcher.exe)**.
It puts one of two mods in the Steam game and starts it. The game needs
[BepInEx](https://github.com/BepInEx/BepInEx/releases/tag/v5.4.23.6) first.

- **Launch Steam Menu**: this whole menu, with the same mods. **Q** opens it on the screen, where you use it with the mouse, and
  the right mouse button moves it. **F8** does the same, also while you type in the search. With a headset it also opens in your hand, like on Quest.
- **Launch Bot Remote**: makes this account your bot. See Your own bot below.

Without a headset the keyboard and mouse press the controllers' buttons:

| Key | Button | Key | Button |
|---|---|---|---|
| E, R, T | A, B, X | W A S D | left stick |
| Right mouse, left mouse | right grip, right trigger | Left and right arrow, or middle mouse | turn |
| G, F | left grip, left trigger | Space, Ctrl, Shift | up, down and faster in Keyboard Fly |

Guns point at the mouse. The lobby rules are the same as on Quest.

## Your own bot

The bot is your own second account in the Steam version of the game. It only does what your headset tells it.

1. Run `HyperViper Steam Launcher.exe` on Windows and press **Launch Bot Remote**. That also switches the bot on.
2. Open **Bot Link** there to see its code.
3. On the headset, open **Bot**, press **Type Bot Code** and type the code. You do that once.
4. Be in the same private or modded lobby with both, and pick a move: Gorilla Human, Ride, Drive, Follow Me, Copy Me,
   Mirror Me, Dance or Race.

In **Gorilla Human** the bot is your legs: its body hides upside down inside yours and its arms reach the ground. Your headset
works out every step and shows the legs without a delay. Other players see both of you a moment later, as always.

Both have to be on the same home network. The code is never sent, and the bot ignores everyone without it. It has only 4 letters,
so someone on your own network who tries hard could guess it: press **New** in Bot Link if you ever need another. The bot stops within a
second when it loses the headset, and never runs in a public lobby. In the Steam game, **F8** opens a small menu.

`python steam/build.py` builds both mods and their launcher, with g++ (MinGW-w64), the .NET SDK and your own copy of the game.
`python steam/tests/run.py` tests them.

The launcher's **Update** page gets newer versions from GitHub. Every update is signed, and anything else is refused.

The headset's menu, the Steam menu, the Bot Remote and the launcher all have the same build number. It comes from the code of all
of them, so any change gives everything a new one. Publishing builds and sends them together.

## Building your own launcher

    python launcher/build.py

It needs the Android SDK (`ANDROID_HOME`), a JDK, and `frida-inject` for android-arm64 from Frida's
GitHub releases in `extern/frida`. A launcher only accepts builds signed by the PC that built it. Put
your repository in `.hyperviper/github.txt` as `owner/name` first, or it only updates on your Wi-Fi.

## Without the launcher

`dev-build.bat` packs `Downloads/HyperViper-Menu.zip`. In the menu's folder on the headset,
`sh update.sh` installs that zip and `sh run.sh` loads the menu.

There is also a version for games patched with scotland2: run `scripts/setup.ps1`,
`scripts/build.ps1 -Ndk <folder>` and `scripts/package.ps1`, then `run-android.sh` from the zip.

## Files

- `src/mods.cpp`: every mod and category
- `src/imgui_menu.cpp`: draws the ImGui Menu, with [Dear ImGui](https://github.com/ocornut/imgui) in `src/imgui` (MIT license)
- `src/about.cpp`: what each mod does and how to use it. A new mod needs a line here, or the tests fail
- `src/mod.cpp`: draws the menu and runs the mods
- `src/menu_state.hpp`: menu layout, themes, touch detection
- `src/game.cpp`, `src/il2cpp.cpp`: everything that talks to the game
- `src/sounds.hpp`: click sounds, as audio data
- `launcher/`: the headset app, and its tests
- `src/bot.cpp`, `src/bot_link.cpp`: the Bot tab, and how it talks to the bot
- `steam/`: the Steam version: the launcher, the Bot Remote (`plugin/`), what loads the menu (`menu/`) and their tests
- `src/mono.cpp`, `src/steam.cpp`, `src/entry_steam.cpp`: the parts of the menu that only the Steam version has
- `pc/hyperviper_server.py`: compiles and signs builds; `pc/publish.py`: puts them on GitHub
- `tests/tests.cpp`: presses every button in a simulated game; `tests/render.py` draws the result

## Credits and license

GPL-3.0-or-later. The menu design, click sounds and platform placement are from **ii's Stupid Menu**
by Goldentrophy Software. This is not an official version of it. The launcher includes
[Frida](https://frida.re), under the wxWindows Library Licence.

If you share the menu or the launcher, keep `LICENSE` and share the source code too. Every update
already carries the menu's source inside it.
