# What the original left out

The data and the program of LEGO Racers 2 (PC, 2001) hold more than the game offers: finished things nobody can choose, things without a place, and
remains. This page says what the port brings back and how. What was found comes from reading all files and the program; where the intention is only
guessed, it says so.

Everything here needs `Restored = 1` under `[Game]` in `settings.ini` or `/restored` on the command line. It is off by default, so the game is the original
one without it. Races stay as they are: nothing here changes a race of cars and tracks the original has. Saved games keep their format, and in a network game
each player may have it on or off.

## Done

- [x] **Eight more cars** at the end of "Choose Car": the seven racers of Xalax (Chill, Duster, Freeze, Ghost, Lightor, Snake, Warrior), which only the
  computer drove, and the car of Sandy Bay's bonus game
- [x] **The people of the story** in "Choose Racer", after the eight of the original and one's own. Not the aliens and the others with bodies of their own
  kind: the page cannot show them, and a network game cannot send them
- [x] **27 special bricks** in the car builder: the chassis, bonnets, spoilers and boosters of the Xalax racers and the Rocket Racer in Xalax, the arctic
  surfer in Arctic. The program has a list of the files (`UniqueBricksSpecial*.txt`) and never uses it
- [x] **Sandy Bay's own music** while driving around in it, `sandybay.3` and then `sandybay.4`. The list beside the music calls them "explore intro" and
  "explore driving", "not used". Without this the tune of the menu plays
- [x] **The cheat for mirrored tracks**, which the original only accepts if the word `fol` is on its command line

Not part of this setting: a car from the builder may have 36 bricks instead of 20 (`CarBricks`, see [DIVERGENCES.md](DIVERGENCES.md)).

## To do

In this order. Each needs a test with pictures, with and without the setting, and the same race without it.

- [ ] The portraits of these people in the text boxes: one's own shows the first of the eight
- [ ] The TV helicopter over Sandy Bay (`tv_chopper` and two rotors), decoration only
- [ ] The frog walker on Mars: model, skeleton, walking and running are there, nothing uses them. The hopper has the same kind of program
- [ ] The first bonus game on Mars: ten plasma balls with a path for each, in layer 11 of the world, which nothing switches on
- [ ] The oil slick as a weapon to pick up. The program is complete, but only an angry computer driver uses it and there is no icon
- [ ] The longer award ceremony: handing over the trophy, jumping off the podium, a hug
- [ ] About 21 colours of bricks and four wheels that are in no list. Most lack the file with their shape, which that of the same brick in another colour can
  stand in for
- [ ] The hover car: only a model, it would need a description made by us
- [ ] Replays in a file (`/savecontroldata`): only the controls are saved, not the track or the cars

## Not there

No further track, arena or world: "Track 5" and "Track 6" of Sandy Bay and the map `SANDY5` have no start, no drivers and no laps. The PS2's pages for its
memory card and buttons, and the movie `test2.mpg`, are only names.
