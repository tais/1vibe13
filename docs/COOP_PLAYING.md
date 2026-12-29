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

## Starting from the main menu

Start the game as always, choose Multiplayer (or press M) and then "Co-op". One of you hosts, the others join.

**To host,** type your name, a name for the campaign and a port (60005 is fine), and press Host. A new campaign asks how
difficult it shall be; for everything else it takes the settings you last chose for a new game of your own. A name you
hosted before goes on where that campaign was saved; those names stand under the field, and a click takes one. The game
starts the server beside itself, waits until it is ready, which can take a minute, and joins it. Give the others your
computer's address in your network, and the port if it is not 60005.

**To join,** type your name and the host's address, such as `192.0.2.7`, or with a port as in `192.0.2.7:60005`, and press
Join. A small window shows that the game waits for the server; close it to give up. If it cannot join, you come back to
the same screen and it says why.

To stop, open the options (O) and choose Quit. Your place and your mercs stay yours. The one who hosts is asked
whether the server shall stop too: it saves the campaign first. Closing the window asks the same. If you say no, or your
game ends without asking, the server goes on, and Host with the same campaign brings you back to it.

What you typed, the campaigns, your player's key and the server's log (`coop-server.log`) are kept in a folder of your
own: `~/Library/Application Support/JA2/Co-op` on a Mac, `~/.local/share/JA2/Co-op` on Linux and `%APPDATA%\JA2\Co-op` on
Windows. To go on with a campaign that you began with the commands below, or as the player you were there, write its
folders into `coop-lobby.txt` there, as `server-folder=` and `player-folder=` with full paths.

## Starting with commands

You need this only for a server without a player on it, or for settings the menu does not ask about.

The server and each player need a folder of their own for co-op's files. Make it once, readable only by you:

```bash
mkdir -m 700 ~/ja2-coop-server     # on the computer that runs the server
mkdir -m 700 ~/ja2-coop-client     # on each player's computer
```

Start everything from the folder with the game (where `Ja2.ini` is). On a Mac, write
`JA2_ENGLISH.app/Contents/MacOS/JA2_ENGLISH` where these commands say `JA2_ENGLISH`; with the AppImage for Linux, write
the name of that file. These are commands for a Mac or Linux; for a player on Windows they are
[further down](#a-player-on-windows). First the server:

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
- Use this command once. The campaign is saved before the first player can join, so every later start, also after a
  mistake in the command, is one that [goes on with it](#stopping-and-going-on-another-day).

The server is ready once it says "admission listening", which can take a minute. Players may start earlier: the game
then waits up to three minutes for the server. In alpha5 and older it gives up at once, so wait there. Each player
starts with the server's address:

```bash
./JA2_ENGLISH --coop-client --coop-server=192.168.1.50 \
  --coop-state-dir=$HOME/ja2-coop-client
```

A small window shows that it waits for the server. Close it to give up. `"--coop-name=Your name"` is the name the others see.

### A player on Windows

Open the folder with the game in the Explorer, click on the address bar, type `cmd` and press Enter. In the black window
that opens, make co-op's folder once:

```bat
mkdir "%USERPROFILE%\ja2-coop-client"
```

Then start the game, with the server's address, as one line:

```bat
JA2_ENGLISH.exe --coop-client --coop-server=192.168.1.50 "--coop-state-dir=%USERPROFILE%\ja2-coop-client"
```

If the game cannot start or go on, a box says why (in alpha6 and older it closes without a word). To read more, put
`> client.log 2>&1` at the end of the command and look in the file `client.log`; the box does not appear then.

### The port, and trying it alone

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

If the server was started from the main menu, choose Quit in the options (O) and let it stop too; next time, host the same
campaign again. For a server that you started with a command:

1. Press **Ctrl+C once** in the server's terminal and wait until the server has ended. In a battle it waits for a
   quiet moment in your own turn, for at most two minutes, and saves the battle.
2. The players close their game, or choose Quit in the options (O).
3. Next time, start the server with `--campaign-action=resume` in place of `--campaign-action=new` and
   `--campaign-seed`, and without the options that chose the settings. The players use the same command as before,
   with the same folder, and everybody gets their own mercs back.

Your folder says who you are. Keep it: with a new one you join as a new player, and take a share of the mercs again.
Each player needs their own, never a copy of somebody else's: the server takes the copy for that player, and refuses it
or puts one of the two out. Do not give yours to anybody, for whoever has it can take your place.

In alpha5 and older, a server can refuse its own save the next time ("starter campaign state rejected: ineligible"),
for example when one merc trains while the others travel. The save is not damaged: a newer release goes on with it.

**Saved games.** Save and load as in the normal game: in the options (O), with Ctrl+S and Ctrl+L, or with Alt+S and Alt+L for a
quick save. The list is the server's, so it is the same for everybody. The server saves as soon as it can: at once on the
map and in a sector without a battle, and in a battle at your own turn. Its own saves are in the list too. Loading an older game needs a yes
of everybody who plays, because what happened since then is lost for all; where you are now is saved first, if that is
possible. The server then starts again, and your games come back to it by themselves. A game that another version of the
game saved cannot be loaded.

The server also saves by itself, every ten minutes and when a sector is left for the map. You play on while it saves; only
when a sector is left you are disconnected for a moment, and come back by yourselves. With an iron man rule its own saves
are not in the list, but the campaign still goes on from them. When nobody is connected, the server saves and the game
stands still until somebody is back.

**Do not press Alt+X to stop for the day.** It leaves the campaign for good, and you give up your place. Choose Quit in the
options, or just close the game.

## Playing together

- **Each merc belongs to one player,** who gives the orders. To give a merc to the other player, select them and
  press Alt+J. A merc you hire is yours.
- **When a player drops out,** the other one gets their mercs after 45 seconds, until they are back. The same goes for
  a player who does not come back on another day: their mercs are on loan to whoever plays.
- **When a player only walks away,** with the game still running, the other one waits a minute at most. Then a message
  says that D lets the absent player's interrupt pass, and a click on the time controls offers to take them over.
- **A talk belongs to the player who started it.** The game waits for both of you until it is closed. If that player
  does nothing for a minute, the other one can close it with Done. If they drop out, whoever gets the merc can go on
  with the talk.
- **The laptop is yours alone.** The other player goes on playing, time does not stop for it, and it closes by itself
  when something on the map needs you. It also opens from the map over a sector you have won, while the others go on
  there; only in a battle it stays closed, and hiring and buying wait for its end.
- **Bobby Ray sells to both of you from one shelf.** Each has their own cart; the last item goes to who orders first. If
  something is gone, your cart keeps the rest, and you press Accept once more. The parcel is for the whole team.
- **Everybody hears everybody.** A click on the face or the text, Backspace or Esc ends a line for you alone; the
  other player hears it out. In a talk you started, it goes on for both of you. The Mute button on a merc's panel (beside
  Talk) keeps that merc quiet for both of you.
- **Songs, sounds, weather and loading pictures** are the game's own, with the volumes and the subtitles of your own
  options. Each player hears "OK" and "attention" only from the mercs they command.
- **Talk to each other** with Y: the message box of the old multiplayer. What is said stands in everybody's message lines.
- **Your options are your own:** sound, subtitles, tree tops and the like stay on your computer, also for the next
  evening; from the main menu, the first one begins with those of your own games. A few change the campaign for all: zombies,
  crows, enemy taunts, a silent Skyrider, quiet training, repairing and doctoring, high grenade angles, the alternative path
  search, tracers for single shots, notes when mercs go to sleep or wake up, sneaking in real time and the forced turn mode.
  Any of you may switch them, and the messages say who did.
- **Shops:** talk to a dealer and click Buy/Sell or Repair, or hand them something from the inventory, as in single player.
  The clock runs on and the other player goes on playing. A dealer has one customer at a time; the other one hears that they
  are busy. When a fight begins, the merc walks off or the line breaks, the shop closes and everything on the table goes back
  to its owner.
- **Money is shared.** The hospital and whoever sells a vest want cash from a merc's hands, so take some out of the
  account first.
- **Boxes on the map** come up as in single player. News about finished work or tired mercs shows on both screens, and the
  first answer counts: Continue lets time run, Stop keeps it stopped. When a merc leaves, the player who dismissed them,
  or whose merc it is, says where the equipment goes. Rehire keeps an A.I.M. merc and opens their contract again.
- **Work is chosen as in single player:** click the merc's assignment on the map, or hold the right button on them in a
  sector you won. All kinds of work are there: training, the facilities with their prices, repairs, prisoners, moving items.
  Where prisoners go and whether to train more militia is asked on both screens; the first answer counts, and the game goes
  on meanwhile.
- **The big decisions are shared too:** a battle, militia reinforcements, a surrender offer. Either player can answer them.
- **When somebody asks the squad something,** such as pay, an escort or treatment, the question appears on both
  screens and the game waits. The first answer counts, so talk it over first. A question nobody has answered yet when the
  server stops comes up again when the campaign goes on.
- **People you escort** walk with your squad. To talk to them, open a merc's panel, click its Talk button (the lips) and then the person.
  The same button works on your own mercs: they say what they think.
  To leave them behind, choose Unescort in the menu on their assignment, on the map or in a sector you won.
- **One player holds the time controls.** To hand them over, right-click the clock on the map. If that player is
  disconnected, or has done nothing for a minute, the other one can take them over with a click on the time controls.
- **Losing the whole squad does not end the campaign.** Time stands still until you hire somebody: the Laptop button on the map.
- **In a battle you share the turn.** Move your mercs at the same time; the turn ends when a player ends it.
- **Meanwhile scenes** play on both screens once a player clicks OK; Skip ends the scene for both. While you watch, Space
  or a click goes to the next line and Esc ends the scene for you alone; the campaign goes on when both are through. The
  end of the campaign, with its film and credits, plays on each screen by itself.

## Controls

Co-op uses the original mouse controls, menus and keys. The ones you need most:

| In a sector | |
|---|---|
| Move | Click a tile. In a turn-based battle, click twice. |
| Shoot, hit, throw, first aid | Point at an enemy, or right-click for the action cursor of the item in hand, then click |
| Use a tool, a bomb, a can, handcuffs... | Take it in the hand, right-click for its cursor, then click the tile or the person. The merc walks there; a bomb's delay or frequency is asked first |
| Use a computer, a tap or a machine | Empty the hand, right-click for the action cursor, then click it. A grey cursor means that the merc knows how |
| Rob somebody, or feel for something hidden | Hold Ctrl and click the person or the tile. What the merc finds comes in a list |
| Ask an enemy to give up, or talk to one | The Talk button on the merc's panel, then click the enemy. The game's menu asks what you want. Giving up yourselves is for the mercs of both of you |
| Take a head or clothes off a body | A knife in the hand, right-click for its cursor, then click the body |
| Aim longer | Right-click while the cursor is on the target (turn-based) |
| Next merc | Space, or the mouse wheel |
| Stand, crouch, lie down | S, C, P |
| Run, stealth | R, Z |
| Reload, fire mode | Alt+R, B |
| Turn toward the mouse, look | W, L |
| Climb or jump, through a window | J, Shift+J |
| Jump over somebody who lies in the way | Click the tile behind them; over a gap, hold Shift and Alt |
| Walk backwards | Hold Alt and click the tile |
| Stab with a bayonet | Set the gun to it with B, then right-click for the knife and click the enemy |
| Choose the next one of several under the mouse | N. With Shift held only somebody on the tile itself counts, so you can click beside them |
| Lights of your mercs at night | G. Only you see them |
| High or low angle for grenade launchers | Ctrl+Q, for both of you |
| Hide among the enemies, or gather intel there | A disguised merc, alone and unseen: A, then the spy's menu. You both go back to the map. A squad in the assignment menu brings the merc out again, into a battle |
| Change places with a bystander | Stand beside them; when the mouse shows the two arrows, click. X does it for mercs |
| Canteens, clothes, disguise, better gear | Ctrl+. opens the menu |
| How far it is, and the chance to hit | F with the mouse on it |
| Look at the next enemy | E for those the merc sees, Enter in your turn for all you know |
| Tree tops, tooltips, camera that goes along | T, Shift+D, Alt+F |
| The menu of ways to move and act | Hold the right button on the ground for a moment |
| Change stance or climb with the mouse | Hold the left button on the selected merc and draw up or down |
| Give a merc other work | Hold the right button on them, in a sector you won. One who is at work already: a click does it too |
| What a person carries | Alt with the mouse on them |
| Look at the roofs, or at the ground again | Tab. The view goes along with the selected merc by itself |
| Move the view on the radar | Click it, or drag with the left button down |
| See the whole sector | Insert, or a right-click on the radar. Click a place to go there |
| Take the message lines away | F12; Ctrl+F12 also takes those that wait |
| Open a door or a crate, throw a switch, talk, pick up | Click it; a locked one brings up the game's lock menu |
| Disarm a mine | Click its blue flag. The merc walks up to it and the game's menu asks what to do |
| Inventory and the merc's own panel | \` or a right-click on the merc's portrait. The buttons of both panels work as they always did, and you can play on with the merc's panel open |
| Swap what a merc has in both hands | Right-click on one of the hands beside the portrait |
| Finish a move that ran out of action points | Click on the merc's portrait: it says so, and the way lies on the ground |
| Pick up from a pile | Click it, choose lines in the list (or all of them), then OK |
| Move one thing of a stack, or all | In the inventory, click it, or Shift+click for the whole stack; then click where it goes |
| Join magazines, or things of one kind | In the inventory, Ctrl+click with the thing held; without anything held, Ctrl+click puts a stack in order |
| Swap instead of attaching | Alt+click with the thing held |
| Drop, throw or hand over what is on the cursor | Click the ground, a place farther away, or a person. Esc puts it back into its pocket |
| Open the backpack, drop it or take it up | The zip and backpack buttons in a merc's panel; with Shift the whole squad drops theirs, and so does Shift+B |
| Swap the hands, take the slung weapon, the sidearm or the knife | Shift+H; Shift+K, Ctrl+Shift+K, Alt+Shift+K |
| Goggles for day or night, gas masks | Shift+N, Ctrl+Shift+N, Alt+Shift+N |
| Gather and sort what lies in the sector, once it is won | Ctrl+V for the menu, or Shift+M, Ctrl+Shift+M, Shift+S, Shift+F, Shift+A |
| Take up a bomb you put down | Pick it up like anything else; the game asks whether to disarm it |
| Look at an item, or into a stack | Right-click it in the inventory; Ctrl+right-click opens the box of a stacked item. Right-click or Esc closes it |
| Fit an attachment, or take one off | Take the attachment and click the item, then the place in its box; Ctrl+click fits it at once. With an empty cursor a click in the box takes it off, and a right-click shows it |
| Change, arm or split an item | Click its picture in the box for the menu |
| Take the rounds out of a gun | The button with the number in its box, or Shift+right-click on the gun |
| Change what is in hand | Shift with O (scope), P (stock), L (light), Y (laser) or T (the item itself) |
| Keys on the key ring | K, with the merc's panel open |
| Pay money into the account | In the inventory, click the money, then the money button |
| Take money out of the account | In the inventory, hold nothing and click the money button |
| Split money | Right-click it in the inventory |
| Bandage everyone, once the sector is won | Alt+A |
| Skills: radio, spying, disguise, spotter, focus, drag, water | A, or Alt+right-click on the tile it is about |
| Show cover, the chance to hit, traps, tracks or the building plan | Ctrl+C; Shift+C and Shift+V for danger and the merc's own view, Alt+Shift+C and Alt+Shift+V for traps |
| Plan a fortification | Ctrl+Alt+A to choose it, Ctrl+A to place it, Ctrl+B to tear something down |
| Break the window just ahead with a crowbar, or drag what is there | \\ |
| Load Madlab's robot, or give it a part | In the inventory, take the ammunition or the part and click the robot. For ammunition the merc walks up to it |
| Stop a merc, or put the weapon down | Esc |
| End the turn, or let an interrupt pass | D |
| Leave for the next sector | Click at the map's edge, or on the stairs. The game's menu asks: this merc alone or the whole squad, and whether to go there at once |
| Get into a vehicle | Click it: the merc walks there. A right-click asks for the seat, also later to change it |
| Drive, get out | With the driver selected, click where to go. Click the picture in their second hand to get out |
| Leave in a vehicle | Drive to the map's edge where a road goes on, then click there. Everybody aboard comes along, over the map |
| Retreat from a battle | The same, in your turn. Whoever stays fights on |
| Look at the map | M, and Esc or the Tactical button to go back. Only you see it; the sector and the other player go on |
| Options, help, chat | The Options button in a merc's panel, or O, H, Y |
| Save, load | Ctrl+S, Ctrl+L; quick with Alt+S, Alt+L |

The map takes your orders while a sector is open. Mercs elsewhere set out, change their work, sleep or go home at once, also
during a battle. Mercs in a sector you have won can be sent off or dismissed too; the others stay there. Time does not run
while a sector is open. If you start it, or send away the last mercs in the sector, the game first asks "Go back to the map?
Every player leaves this sector."; after a yes it is carried out. Mercs in a battle stay until it is over; only one who was at
work when the enemy came can be called back to a squad, in your own turn.

| On the map | |
|---|---|
| Travel | Click the squad's sector, then the destination twice |
| Get into a vehicle or the helicopter | The merc's assignment, then Vehicle; a squad gets them out again. In the sector's move box a car takes along who is in it |
| Send Skyrider | Airspace on (A), click his helicopter, then the sectors one after the other, the last one twice. Either player may; the money is shared. If he stands in the open sector, leave it first |
| Run time | The arrows under the map, + and - ; Space stops and starts it |
| Before a battle | The panel's buttons, or A for autoresolve, E to go to the sector and R to retreat; Page Up and Page Down scroll the lists |
| Go into a sector | Select a merc there, then the Tactical button |
| Hire, buy, insure, read mail | The Laptop button, or L: the whole laptop, as in single player |
| The campaign's difficulty and settings | V, here and in a sector |
| Contracts, assignments, sleep | Click the merc's column in the list. For the merc in the panel: C, or the panel's button; Alt+A for the assignment |
| Give several mercs the same order | Ctrl+click the names (Shift+click: all up to there), or 1 to 0 for a whole squad. Then choose for one of them |
| The next merc, or the list in another order | Left and Right, or the wheel; F1 to F6 |
| Mines and cellars | Insert goes up a level and Delete down, or click the four levels beside the filters |
| Town names, squads, militia | The Towns, Teams and Militia buttons, or W, T and Z |
| Mines, airspace, items | The Mines, Airspace and Items buttons, or M, A and I |
| Weather, and what you heard of places | The Weather and Intel buttons, or R and Q |
| What you know of a sector | Right-click it |
| What lies in a sector | Items on (I), then click the sector; or U for the selected one, or Inventory in the sector's box. A merc has to be there to take or sell something. The gear template buttons work too; the files are on your own computer |
| Fill an empty pocket on the map | With the sector's inventory open, click the empty pocket and choose; Ctrl+click lists everything. Needs the option "Enable Inventory Popups" |
| A merc's things | Enter, or right-click the merc's name. Hold Ctrl to send an item straight across, Alt to sell and Delete to throw away; right-click an item for its box. A car's name opens its trunk the same way |
| Options, help, chat | The Options button or O, H, Y |
| Save, load | Ctrl+S, Ctrl+L; quick with Alt+S, Alt+L |
| Where hired mercs land | Airspace on (A), click the bullseye, then the sector. Any player may do it, for everyone |

## What is not there yet

- **Battles:** a retreat leaves the unconscious behind, unless they sit in a vehicle.
- **Vehicles:** nobody is run over on purpose, and cars take no stairs.
- **Laptop:** three sites are hidden, also when your settings switch them on: rebel command, the briefing room and the
  encyclopedia.
- **Loot:** who stands farther away sees a crate open, but not what is in it.
- **Language:** English only.

## When something goes wrong

- **A player cannot join:** compare the release and the game files first, then the address, the port and the
  computer's firewall.
- **"The server has other game files":** the terminal of the player who was refused (on Windows the file `client.log`,
  see [above](#a-player-on-windows)) lists the game files by folder, with a short check for each. The server's terminal
  showed such a list when it started. Read them to each other: where the check of a folder differs, a file in it is
  different, missing or extra. Hidden files that the computer puts into folders by itself (`.DS_Store`, `Thumbs.db`,
  `desktop.ini`, `.directory`, and names that start with `._`) do not count. In alpha6 and older `.directory`, which
  KDE's file manager on Linux makes, does count: delete it before you start a campaign.
- **The same in alpha5 and older:** there the game only says "SGP startup rejected by co-op installed content
  manifest", and those hidden files do count: delete them on every computer.
- **The server will not go on with a campaign ("incompatible campaign manifest"):** it was saved by another version of
  the game. In alpha6 and older this also comes when a game file was changed since then; a newer release goes on with the
  files as they are now, as a saved game of the normal game does, and says that they have changed. Everybody still needs
  the same files as the server.
- **The server says that the campaign already exists** ("create profile not empty" in alpha6 and older): nothing is
  lost. Use `--campaign-action=resume` in place of `--campaign-action=new` and `--campaign-seed`.
- **The server ends with "listener transport start failed":** the port is taken, perhaps by a server that still runs, or
  the address after `--dedicated-coop-bind` is not one of this computer. For another port, use `--dedicated-coop-port`
  on the server and `--coop-port` for the players. The campaign has been saved by then: go on with it as above. In
  alpha6 and older a Linux computer with IPv6 switched off says this too: give its own address in place of `0.0.0.0`.
- **On Linux, "Could not initialize library [ Data/BigItems.slf ]"** (alpha6 and older): the file is there, but its
  name is spelled `Bigitems.slf`. Rename it to `BigItems.slf`; do not make a copy.
- **"It must be a full path":** the folder for co-op's files was not understood. `$HOME` works in the terminal of a Mac or
  Linux, `%USERPROFILE%` in the Command Prompt of Windows, and `~` in neither place inside these commands.
- **macOS will not open the game:** the builds are not signed by Apple. Run
  `xattr -dr com.apple.quarantine JA2_ENGLISH.app` once in the game's folder.
- **The server refuses its folder:** it must belong to you and be closed to others (`chmod 700`).
- **There is no panel at the bottom:** a picture of the original panels is missing from the game files; the terminal says
  so. Check that the game's own single player shows its panels with the same files.
- **"This player is already in the game":** another game is running with the same co-op folder, or with a copy of it.
  Give every player a folder of their own.
- **"Player key unavailable":** the file `client-player-key.bin` in your co-op folder is damaged or readable by others.
  Put a copy of it back if you have one. Without it you can only join as a new player: delete the file and start again.
- **Hosting from the menu does not work:** the screen says what the server said last. The rest is in its log, in the
  folder named [above](#starting-from-the-main-menu).
- **Something hangs or looks wrong:** note the time and what you did last, and copy the last 40 lines of the
  server's terminal or log. Report it on [GitHub](https://github.com/tais/1vibe13/issues).
