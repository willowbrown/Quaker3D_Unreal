# Quaker3D_Unreal

Unreal Engine 5.9 (C++) port of Quaker 3D, an original Quake-style first person shooter. All art and sound is made in code (engine basic shapes, dynamic materials, synthesised audio). There are no content assets.

## Build
Close the editor first (Live Coding blocks command-line builds), then:

    "C:\Users\<you>\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" Quaker3D_UnrealEditor Win64 Development -Project="<this folder>\Quaker3D_Unreal.uproject" -WaitMutex

## Run
    UnrealEditor.exe Quaker3D_Unreal.uproject -game -windowed -ResX=1280 -ResY=720

## Controls
WASD move, mouse look, Shift run, Space jump, LMB fire, 1-0 / wheel / Q,E weapons, Z sit, X lie prone, M automap, F5 / F9 save and load (single player), R restart after death, N next level when clear, Tab scoreboard (network games), Esc pause menu.
Team Battle: C changes class, right mouse zooms (Marksman) or cloaks (Infiltrator), left Ctrl toggles the cloak.
Game controller (Xbox): left stick move, right stick look, RT fire, LT zoom / cloak, A jump (and menu click), B sit, right stick click prone, LB / RB weapons, Y class menu, Back map, Start pause, left stick click sprint.

## What is in it
- 24 seeded procedural levels with an upper floor, solid-step staircases and ramps; 10 weapons (rocket jump included); pickups and drops; automap; one save slot; auto aim (people only, strength in Options).
- Six creature types (grunt, hound, floater, soldier, undead with a minigun, bosses), blood, gibs and corpses, six armor tiers, sound effects, sit and prone.
- **Team Battle - Open Field:** Red against Blue, nine classes, capture the enemy flag, bots fill every class nobody plays.
- **Dedicated server (Windows):** the installer adds Start menu shortcuts that run the game with `-dedicated -nullrhi -nosound`, a host with no window, sound or player of its own (co-op, deathmatch or Team Battle). It is the normal game program in a headless mode, not a separate Unreal server build, because the Epic Launcher engine cannot build server targets. A Mac or Linux server would need a build on that system. On a Mac with Unreal Engine 5.9 and Xcode, run `bash Mac/build-mac.sh` to build the Mac app, then `bash Mac/start-dedicated-server.command coop|pvp|team` (stop with `stop-dedicated-server.command`). Not yet tested on a Mac.
- **Multiplayer** (Unreal listen server, up to any number of players the machine can handle): co-op on the dungeon levels, deathmatch (first to 15 frags) and Team Battle with several people. Host from the Multiplayer menu, join by typing the host's IP address, or pick a game from the LAN list (UDP broadcast on port 7778; the game itself uses port 7777). There is no internet listing: for play across the internet, the host gives out their own address and forwards UDP 7777.

## Test flags
`-level=N` (1-24), `-nomenu`, `-menu=options|levels|pause|multi`, `-difficulty=0|1|2`, `-god`, `-giveall`, `-weapon=N` (0-9), `-autofire`, `-stairbot` (+ `-link=N`, `-upview`), `-shot=SECONDS` (+ `-shotfile=PATH`; screenshot, then quits), `-showcase`, `-freeze`, `-map=N`, `-savetest`, `-team=CLASS` (+ `-tmtest`, `-fieldview`).
Network tests: start the host with `UnrealEditor.exe Quaker3D_Unreal.uproject /Engine/Maps/Entry?listen -game -host=coop|pvp|team [-level=N] [-cls=N]` and a second copy with `-join=127.0.0.1`. `-netlog` prints what each machine sees, `-pvptest` puts the two players face to face.

## Status
Tested on one PC with two copies of the game (host plus one client over loopback): co-op, deathmatch and Team Battle joins, replicated levels, enemies, pickups, bots and flags, host-versus-client frags and respawns, LAN discovery. Not tested: the game controller (no pad was available), more than two players, a Linux or Mac dedicated server, play over a real network or the internet, and mouse clicks in the menus (the menu layout was checked from screenshots only).
