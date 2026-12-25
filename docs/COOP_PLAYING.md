# Playing the campaign in co-op

Two players can play the JA2 1.13 campaign together. One dedicated server runs the campaign, and each player
joins it with the normal game. Co-op is still an alpha: automatic test players have played the campaign to its
end, but no two people have done so yet.

This page is for players. How it works inside is in [`MULTIPLAYER_ARCHITECTURE.md`](MULTIPLAYER_ARCHITECTURE.md),
and what has been built and tested is in [`COOP_COMPLETION.md`](COOP_COMPLETION.md).

## What you need

- The **same release** of the game on the server and on every player's computer. Other releases are refused.
- The **same Jagged Alliance 2 with 1.13** everywhere: the same version of the mod, with the same changes to its
  files. Different game data is refused too. The game files are not included.
- A network you trust, such as your home network or a VPN. The connection is not encrypted and there is no
  password: whoever can reach the server can join. Do not open its port to the internet.

Run the server on a Mac or on Linux, not on Windows: there it shows no messages, and Ctrl+C may end it without a
save. Co-op has been tested on Macs only; Linux and Windows players, or a mix, should work but are untried.
A campaign made by a Windows server does not load on a Mac or on Linux.

## Starting

The server and each player need a folder of their own for co-op's files. Make it once, readable only by you:

```bash
mkdir -m 700 ~/ja2-coop-server     # on the computer that runs the server
mkdir -m 700 ~/ja2-coop-client     # on each player's computer
```

Start everything from the folder with the game (where `Ja2.ini` is). On a Mac, write
`JA2_ENGLISH.app/Contents/MacOS/JA2_ENGLISH` where these commands say `JA2_ENGLISH`; on Windows, `JA2_ENGLISH.exe`.
First the server:

```bash
./JA2_ENGLISH --dedicated --dedicated-mode=coop \
  --campaign=our-campaign --campaign-action=new --campaign-seed=12345 \
  --dedicated-state-dir=$HOME/ja2-coop-server \
  --dedicated-coop-bind=0.0.0.0
```

- `--campaign` is a name you choose. `--campaign-seed` is any number; the campaign's chance rolls start from it.
- `--dedicated-coop-bind=0.0.0.0` lets other computers join. Leave it out when everybody plays on the same one.
- The server opens no window. It writes what happens to its terminal, so keep that open.
- The computer must not go to sleep. On a Mac, put `caffeinate -i` before the command.

The server is ready once it says "admission listening", which can take a minute. Players may start earlier: the game
then waits up to three minutes for the server. In alpha5 and older it gives up at once, so wait there. Each player
starts with the server's address:

```bash
./JA2_ENGLISH --coop-client --coop-server=192.168.1.50 \
  --coop-state-dir=$HOME/ja2-coop-client
```

On Windows the game shows no messages in the terminal. Add `> client.log 2>&1` to the command and look in that file
if the game does not start or closes by itself.

The port is 60005 unless you choose another with `--dedicated-coop-port` (server) and `--coop-port` (players).
To try it alone, start two clients on one computer, each with its own folder and `--coop-server=127.0.0.1`.

### Choosing how to play

A new campaign takes difficulty, traits, inventory, squad size and the rest from the server's own single-player
settings: what stands in `ja2_sp.ini` in the game's folder, and the 1.13 features you last switched in the game or in
`Ja2_Options.INI`. To choose differently, add any of these to the command that makes the campaign:

| Option | What you can write |
|---|---|
| `--campaign-difficulty=` | `novice`, `experienced`, `expert`, `insane` (or the number of a mod's own level) |
| `--campaign-extra-difficulty=` | `none`, `soft-iron-man`, `iron-man`, `extreme-iron-man` |
| `--campaign-traits=` | `old`, `new` |
| `--campaign-inventory=` | `old`, `new` |
| `--campaign-attachments=` | `old`, `new` (new ones need the new inventory) |
| `--campaign-squad-size=` | `6`, `8`, `10` |
| `--campaign-style=` | `realistic`, `scifi` |
| `--campaign-item-progress=` | `very-slow`, `slow`, `normal`, `fast`, `very-fast` |
| `--campaign-bobby-ray-quality=`, `--campaign-bobby-ray-quantity=` | `normal`, `great`, `excellent`, `awesome`, or 1 to 10 |
| `--campaign-arsenal=` | `reduced`, `tons-of-guns` |
| `--campaign-features=` | Names with `:on` or `:off`, such as `disease:on,food:off` |

The features are `new-chance-to-hit`, `drop-all`, `drop-all-damaged`, `suppression`, `drassen-counterattack`,
`aggressive-ai`, `aggressive-ai-2`, `intel`, `prisoners`, `mine-workers`, `enemy-ambushes`, `enemy-assassins`,
`enemy-roles`, `enemy-medics`, `enemy-officers`, `enemy-generals`, `kerberus`, `food`, `disease`, `dynamic-opinions`,
`dynamic-dialogue`, `strategic-division`, `enemy-helicopters`, `enemy-vehicles-move`, `zombies`, `bloodcat-raids`,
`bandit-raids`, `zombie-raids`, `militia-volunteers`, `militia-tactical-command`, `militia-strategic-command`,
`militia-sector-equipment`, `militia-resources`, `close-combat`, `improved-interrupts`, `overheating`, `rain`,
`lightning`, `sandstorms`, `snow`, `rebel-command` and `transport-groups`. They mean what the game's own features screen
says. That a feature can be switched on does not say that co-op shows all of it yet (see below).

The server prints the settings when it makes the campaign, and each player sees them with V. They cannot be changed
later: a campaign keeps what it started with, also when you change the files or your own single-player settings.
Squads of 8 or 10 need room on the server's screen setting, as in the normal game (800x600 and 1280x720).

### The first team

As in the normal game, the campaign begins at the laptop, with the money of its difficulty and no mercs. Both players
hire their own first team there; whoever hires a merc owns them. Close the laptop and let time run (Space, + or the
arrow under the map) to say that you are ready to land. Once both of you are ready, everybody lands in Omerta together,
also when one of you is still loading the campaign: the other one waits. A player who is alone just goes, and - or Space
takes your word back while the other one is not ready. Whoever comes later,
even on another evening, gets a fair share of the mercs if they have none.

You can stop the server before the landing and go on another day: the mercs you hired are still there.

## Stopping and going on another day

1. Press **Ctrl+C once** in the server's terminal and wait until the server has ended. In a battle it waits for a
   quiet moment in your own turn, for at most two minutes, and saves the battle.
2. The players close their game.
3. Next time, start the server with `--campaign-action=resume` in place of `--campaign-action=new` and
   `--campaign-seed`, and without the options that chose the settings. The players use the same command as before.

In alpha5 and older, a server can refuse its own save the next time ("starter campaign state rejected: ineligible"),
for example when one merc trains while the others travel. The save is not damaged: a newer release goes on with it.

The server also saves when a sector is left for the map, and when the player with the time controls pauses on the
map (at most every ten minutes). Players are then disconnected for a moment and come back by themselves.

**Do not press Alt+X to stop for the day.** It leaves the campaign for good, and you give up your place. Just close
the game.

## Playing together

- **Each merc belongs to one player,** who gives the orders. To give a merc to the other player, select them and
  press Alt+J. A merc you hire is yours.
- **When a player drops out,** the other one gets their mercs after 45 seconds, until they are back.
- **When a player only walks away,** with the game still running, the other one waits a minute at most. Then a message
  says that D lets the absent player's interrupt pass, and a click on the time controls offers to take them over.
- **A talk belongs to the player who started it.** The game waits for both of you until it is closed. If that player
  does nothing for a minute, the other one can close it with Done. If they drop out, whoever gets the merc can go on
  with the talk.
- **Money is shared.** The hospital and whoever sells a vest want cash from a merc's hands, so take some out of the
  account first.
- **The big decisions are shared too:** a battle, militia reinforcements, a surrender offer. Either player can answer them.
- **When somebody asks the squad something,** such as pay, an escort or treatment, the question appears on both
  screens and the game waits. The first answer counts, so talk it over first.
- **People you escort** walk with your squad. To talk to them, open a merc's panel, click its Talk button (the lips) and then the person.
  To leave them behind, choose Unescort in the menu on their assignment on the map.
- **One player holds the time controls.** To hand them over, right-click the clock on the map. If that player is
  disconnected, or has done nothing for a minute, the other one can take them over with a click on the time controls.
- **Losing the whole squad does not end the campaign.** Time stands still until you hire somebody: the Laptop button on the map.
- **In a battle you share the turn.** Move your mercs at the same time; the turn ends when a player ends it.
- **Cutscenes are skipped,** but what they change in the campaign still happens.

## Controls

Co-op uses the original mouse controls, menus and keys. The ones you need most:

| In a sector | |
|---|---|
| Move | Click a tile. In a turn-based battle, click twice. |
| Shoot, hit, throw, first aid | Point at an enemy, or right-click for the action cursor of the item in hand, then click |
| Aim longer | Right-click while the cursor is on the target (turn-based) |
| Next merc | Space, or the mouse wheel |
| Stand, crouch, lie down | S, C, P |
| Run, stealth | R, Z |
| Reload, fire mode | Alt+R, B |
| Turn toward the mouse, look | W, L |
| Climb or jump, through a window | J, Shift+J |
| Look at the roofs, or at the ground again | Tab. The view goes along with the selected merc by itself |
| Open a door or a crate, talk, pick up | Click it; a locked one brings up the game's lock menu |
| Inventory | \` or a right-click on the merc's portrait |
| Pay money into the account | In the inventory, click the money, then the money button |
| Take money out of the account | In the inventory, hold nothing and click the money button |
| Split money | Right-click it in the inventory |
| Bandage everyone after a battle | Alt+A |
| Stop a merc | Esc |
| End the turn, or let an interrupt pass | D |
| Leave for the next sector | Click at the map's edge, or on the stairs |
| Retreat from a battle | Bring everyone in the squad who can walk to the map's edge, then click there in your turn |
| Back to the map | M |

| On the map | |
|---|---|
| Travel | Click the squad's sector, then the destination twice |
| Run time | The arrows under the map, + and - ; Space stops and starts it |
| Go into a sector | Select a merc there, then the Tactical button |
| Hire a merc | The Laptop button (A.I.M. only) |
| The campaign's difficulty and settings | V, here and in a sector |
| Contracts, assignments, sleep | Click the merc's column in the list |
| Town names, squads, militia | The Towns, Teams and Militia buttons, or W, T and Z |

## What is not there yet

- **Battles:** no autoresolve with mercs in the battle (the server settles battles that only militia fight), and no
  retreat down the stairs. A retreat over the map's edge leaves the unconscious behind.
- **Travel:** no vehicles and no helicopter. A squad leaves a sector as a whole.
- **Shops and laptop:** no trading, and no laptop sites other than A.I.M.
- **What people ask you:** the server says no for you to boxing, a vehicle for sale, repairs to the helicopter and
  Daryl's proposal, and a line in the messages says so.
- **Loot:** who stands farther away sees a crate open, but not what is in it.
- **Creatures:** when they attack a town while nobody has the sector open, your militia or mercs there always beat
  them off, and a line in the messages says so. With nobody there, the town loses civilians and loyalty. With the
  sector open you fight them yourselves. The optional raids by bloodcats, zombies or bandits are not supported.
- **Voices:** what mercs say appears as text, without face or voice.
- **Language:** English only.

## When something goes wrong

- **A player cannot join:** compare the release and the game files first, then the address, the port and the
  computer's firewall.
- **"The server has other game files":** the terminal of the player who was refused lists the game files by folder,
  with a short check for each. The server's terminal showed such a list when it started. Read them to each other:
  where the check of a folder differs, a file in it is different, missing or extra. Hidden files that the computer
  puts into folders by itself (`.DS_Store`, `Thumbs.db`, `desktop.ini`, and names that start with `._`) do not count.
- **The same in alpha5 and older:** there the game only says "SGP startup rejected by co-op installed content
  manifest", and those hidden files do count. Before a new campaign, delete them on every computer. Once a campaign
  has begun, do not touch the server's files: copy its `Data` and `Data-1.13`, hidden files included, to the other
  computers. Without those files the server refuses to go on with the campaign.
- **The server will not go on with a campaign ("incompatible campaign manifest"):** a campaign needs the game files
  it was started with. Compare the server's list with the one from an earlier start, if you still have it. A campaign
  started in alpha5 or older also needs the hidden files that were in `Data` and `Data-1.13` then: do not delete them,
  and do not open those folders in the Finder. Campaigns started with a newer release do not have this.
- **macOS will not open the game:** the builds are not signed by Apple. Run
  `xattr -dr com.apple.quarantine JA2_ENGLISH.app` once in the game's folder.
- **The server refuses its folder:** it must belong to you and be closed to others (`chmod 700`).
- **Something hangs or looks wrong:** note the time and what you did last, and copy the last 40 lines of the
  server's terminal. Report it on [GitHub](https://github.com/tais/1vibe13/issues).
