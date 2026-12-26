# Quaker3D_Unreal

Unreal Engine 5.9 (C++) port of Quaker 3D, an original Quake-style first person shooter. All art and sound is made in code (engine basic shapes, dynamic materials, synthesised audio). There are no content assets.

## Build
Close the editor first (Live Coding blocks command-line builds), then:

    "C:\Users\<you>\Epic Games\UE_5.9\Engine\Build\BatchFiles\Build.bat" Quaker3D_UnrealEditor Win64 Development -Project="<this folder>\Quaker3D_Unreal.uproject" -WaitMutex

## Run
    UnrealEditor.exe Quaker3D_Unreal.uproject -game -windowed -ResX=1280 -ResY=720

## Package for Windows
The editor must be closed. Delete the output folder first, then cook and package a Shipping build (a few minutes):

    "C:\Users\<you>\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun -project="<this folder>\Quaker3D_Unreal.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -package -archive -archivedirectory="<output folder>" -map=/Engine/Maps/Entry -utf8output

The game is `<output folder>\Windows\Quaker3D_Unreal.exe`. `Installer/make-installer.ps1` (needs Inno Setup) wraps it into `Quaker3D_Unreal-Setup.zip` in `%TEMP%\q3dU_zip`, with Start menu shortcuts for the game and the dedicated servers. A Shipping build writes no log, so check it with screenshots (`-shot`) or the editor build and `-netlog`.

## Controls
WASD move, mouse look, Shift run, Space jump, LMB fire, 1-0 / wheel / Q,E weapons, Z sit, X lie prone, M automap, F5 / F9 save and load (single player), R restart after death, N next level when clear, Tab scoreboard (network games), Esc pause menu.
Team Battle: C changes class, right mouse zooms (Marksman) or cloaks (Infiltrator), left Ctrl toggles the cloak.
Game controller (Xbox): left stick move, right stick look, RT fire, LT zoom / cloak, A jump (and menu click), B sit, right stick click prone, LB / RB weapons, Y class menu, Back map, Start pause, left stick click sprint.

## What is in it
- 24 seeded procedural levels with an upper floor, solid-step staircases and ramps; 10 weapons (rocket jump included); pickups and drops; automap; one save slot; auto aim (people only, strength in Options).
- Six creature types (grunt, hound, floater, soldier, undead with a minigun, bosses), blood, gibs and corpses, six armor tiers, sit and prone. Menus and HUD are drawn in code: glass panels, bevelled buttons, embers, vignette, health and armour bars, an ammo panel with weapon slots and an outlined crosshair. Soldiers (bots and other players) share one detailed body model. The dungeon has brick walls, flagstone floors and beams, the Open Field has a volumetric-cloud sky, haze, a forest of real spruce photographs (five cut-out photos on crossed pictures; "high-res tree textures" by rubberduck on OpenGameArt, CC0) and bushes assembled from photographed leafy sprigs ("60 CC0 Vegetation textures" by rubberduck, CC0), hills and brick buildings, and every weapon has its own muzzle flash, tracer, casings and explosion.
- **Sound and music**, all synthesised at start-up: three variants of every effect with random pitch and stereo pan, a room reverb, distance low-pass and a different voice for each enemy type (growl, snarl, screech, pain). Players have footsteps, jump and landing, a dry-fire click and weapon-switch sounds; pickups differ for health, ammo and armour; rockets whoosh and bullets ricochet. Three music tracks (a dark menu theme, a faster battle theme for deathmatch and Team Battle, and a slow eerie track for single player and co-op) and a dungeon or outdoor ambient bed loop in the background. Options has master, effects and music volume sliders.
- **Eerie single player:** on the dungeon levels the music is a 56-second eerie loop (clashing drones, glassy tones, ghostly choirs, a detuned music box, a reversed swell into a thud). Every 8 to 22 seconds a far-off whisper, creak, chain rattle, moan, scratching, heavy door or howl plays from a random direction, and a heartbeat starts below 30 health and quickens as it drops.
- **Secrets and rating:** from level 3 one wall per level (two from level 10) is a cracked wall with dark crack lines. Shoot or blast it open to find an alcove with armor or health; a Secrets counter shows on the HUD. The level-clear screen shows monsters, secrets, time against a par time and a rank (S, A, B or C). The par time is a first guess and may need tuning.
- **Gold key and locked vault:** from level 5 an iron door with a gold lock seals a two-cell vault (the best armor and a strong gun, the lightning gun from level 8). The gold key lies in another room; pick it up (the HUD shows GOLD KEY) and walk up to the door and it slides open. The key is used up and is taken away when a new level loads.
- **Atmosphere and feel:** a faint cold haze in the dungeon, monsters flinch and are shoved back when hit (bosses do not), and the screen shakes when you are hurt.
- **Team Battle - Open Field:** Red against Blue, nine classes, capture the enemy flag, bots fill every class nobody plays (see Team Battle below).
- **Dedicated server (Windows):** the installer adds Start menu shortcuts that run the game with `-dedicated -nullrhi -nosound`, a host with no window, sound or player of its own (co-op, deathmatch or Team Battle). It is the normal game program in a headless mode, not a separate Unreal server build, because the Epic Launcher engine cannot build server targets. Only Windows is supported. The game uses a fixed network version, so a client and server built with different Unreal versions do not refuse each other on the engine-version check; the replication itself is still the engine's, so keep the same engine version on every machine.
- **Multiplayer** (Unreal listen server, up to any number of players the machine can handle): co-op on the dungeon levels, deathmatch (first to 15 frags) and Team Battle with several people. Host from the Multiplayer menu, join by typing the host's IP address, or pick a game from the LAN list (UDP broadcast on port 7778; the game itself uses port 7777). Once the small server list web service is set up (see `ServerList/README.md`), public games also show in the Multiplayer menu: a host turns "Show my game in the online list" on, and the dedicated server shortcuts use `-public`. For play across the internet the host still forwards UDP 7777.

## Team Battle
Red against Blue on the outdoor Open Field: capture the enemy flag. There are nine classes. Each team always fields all nine: a bot plays every class that no person has taken, and steps aside when a person takes it, so a full match is 18 fighters.
- **Armor on the field:** eight armor boxes on the Open Field, mirrored for both teams: Kevlar Vest near each headquarters, Combat Armor in each flank building, and Plate Armor in the contested town hall. A box is only taken when it is better than the armor you wear, and it comes back 25 seconds later.
- **Rules:** carry the enemy flag to your own base to score, but only while your own flag is at home. A carrier who dies drops the flag; a teammate touching your dropped flag sends it home, and it returns by itself after 20 seconds. First team to **3 captures** wins, or whoever leads after **10 minutes** (a tie is a draw). Friendly fire is off. These numbers are fixed; unlike the Unity version there are no host settings for them yet.
- **Classes** (press **C** to pick one, or to switch team; the new class applies when you respawn):

| Class | HP | Speed | Weapons and special |
|---|---|---|---|
| Runner | 85 | 1.35 | Pistol, shotgun. Double jump. |
| Trooper | 125 | 0.95 | Pistol, shotgun, rocket launcher. Kevlar vest. |
| Burner | 110 | 1.05 | Pistol, flamethrower. |
| Bomber | 110 | 1.0 | Pistol, rockets with a bigger blast. |
| Tank | 220 | 0.7 | Pistol, shotgun, minigun. Combat armor. |
| Builder | 120 | 1.0 | Pistol, shotgun, chainsaw. Leather vest. Refills ammo of nearby teammates. |
| Healer | 110 | 1.05 | Pistol, plasma rifle. Heals nearby teammates. |
| Marksman | 80 | 1.0 | Pistol, railgun. Hold right mouse to zoom. |
| Infiltrator | 90 | 1.15 | Pistol, machine gun. Left Ctrl turns you invisible to the enemy (toggle). |

Start it from the main menu (**Team Battle - Open Field**), as a multiplayer host (`-host=team`, or the dedicated server shortcut), or join one over the network.

## Platforms
This Unreal port is Windows only: there is no Android, Mac or Linux build of it. The Android tablet and phone version is the original Unity game, `Quaker3D-android.apk` on the release page of github.com/willowbrown/Quaker3D. The Unreal editor on this machine has an Android file-server plugin setting, but the project has not been set up for Android packaging, so nothing here has been built or run on Android.

## Test flags
`-level=N` (1-24), `-nomenu`, `-menu=options|levels|pause|multi`, `-difficulty=0|1|2`, `-god`, `-giveall`, `-weapon=N` (0-9), `-autofire`, `-stairbot` (+ `-link=N`, `-upview`), `-shot=SECONDS` (+ `-shotfile=PATH`; screenshot, then quits), `-showcase`, `-freeze`, `-map=N`, `-savetest`, `-team=CLASS` (+ `-tmtest`, `-fieldview`), `-secretlook` and `-secretopen` (face the first cracked wall, then blast it open), `-ratetest` (kill every monster after 4 s to see the rating screen), `-doorlook` (face the vault door; add `-givekey` to carry the key), `-fogd=N` (haze density).
Network tests: start the host with `UnrealEditor.exe Quaker3D_Unreal.uproject /Engine/Maps/Entry?listen -game -host=coop|pvp|team [-level=N] [-cls=N]` and a second copy with `-join=127.0.0.1`. `-netlog` prints what each machine sees, `-pvptest` puts the two players face to face. `-botlog` prints where the Team Battle bots are every 4 seconds, and `-armorlook` walks the player onto the town hall armor box. `-charpage` opens the Character screen. `-mirrorlook` stands you in the town hall facing its floor-to-ceiling mirror (a second camera draws your reflection; your own body is drawn for the mirror only). `-pickshow` lines up a medkit (white box with the snake in a red ring), an ammo crate (bullets, shells, a rocket and a cell showing) and two armor vests in front of the player. `-fieldview` with `-fx=`, `-fy=` and `-fyaw=` stands the player anywhere on the Open Field for a screenshot.

## Status
Tested on one PC with two copies of the game (host plus one client over loopback), in the editor and with the packaged Shipping build (a packaged dedicated server and a packaged client): co-op, deathmatch and Team Battle joins, replicated levels, enemies, pickups, bots and flags, host-versus-client frags and respawns, LAN discovery. Not tested: the game controller (no pad was available), more than two players, a Linux dedicated server, the sound mix and music loops by ear (they were only checked for errors and timing), play over a real network or the internet, mouse clicks in the menus (the menu layout was checked from screenshots only), the secret walls, locked door, key and monster flinch in a network game, the secret alcove prize and the flinch and hurt shake played by hand (the haze, a cracked wall, opening it and the rating screen were checked from in-game screenshots and logs), and the packaged Shipping build of the latest changes (only the editor build was run).
