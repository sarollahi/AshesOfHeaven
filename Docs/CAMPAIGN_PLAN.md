# Campaign plan: Halo and Battlefield as the bar

**Status: proposal.** The "Now" parts describe the game as it is. Everything about later missions is
a suggestion and changes no canon until it is approved. `LEVEL1_FOR_A_WHILE.md` stays the authority on
Chapter One.

Those games are made by very large studios, so their amount of content is out of reach. What can be
matched at a smaller scale is how they are built: clear places, fights with choices, enemies that read
at a glance, and a war that feels bigger than the player. One excellent first mission comes before a
second one.

## What we take from them

| From | The idea | Now | Next |
|---|---|---|---|
| Halo | Armour that recharges sets the rhythm: fight, break off, return | Works | A clear sound and screen edge when it breaks and when it is back |
| Halo | Gun, grenade and melee are always one button away | Works | Two carried weapons, and enemies that make you switch |
| Halo | Each enemy has its own silhouette, sound and answer | Four creatures: Pilgrim shoots, Hound charges, Spider swarms, Teuthisan is heavy | A leader whose death breaks the group around it |
| Halo | Wide arenas with two or three ways through | One main street per section | A second route in each arena, marked on the map |
| Battlefield | You are one soldier in a larger battle | A few friendly soldiers | A squad that holds ground, and a front line that visibly moves |
| Battlefield | Vehicles change the fight | The Manticore can be driven | A reason to leave it and a reason to go back |
| Battlefield | Cover gives way | Nothing breaks | Sandbags, thin walls and crates that break; main walls that never do |
| Battlefield | You always know where the fight is | Tactical map, minimap, compass and contacts | Squad positions and the front line on the map |
| Both | Music and quiet carry the story | No music | A theme for the opening, the Cathedral and the ending |

## Chapter One, scene by scene

Each section should have one thing the player remembers.

1. **District Nine.** The first look down the burning street, then a defence that fails: the line falls
   back past the player instead of simply ending.
2. **Transit North.** Dark, close and quiet. One lamp bay is dead, and that is where the Hounds are.
   "It remembers us" is said here, with no music under it.
3. **The battlefield.** The widest view in the chapter, with friendly armour already losing. Three ways
   to the Manticore: trench, road or ruins.
4. **The Cathedral approach.** The vehicle dies and the sound goes with it. The player walks the last
   part.
5. **The great hall.** Light shafts, hanging slabs, the sigil above the way out. The Other Lucian stands
   in one of the pools of light. The terminal, and 11,407,231.
6. **The escape.** The same hall with the light failing, and the Other Lucian seen once more.

## The campaign (needs approval)

The first words of the game are the question the whole story answers. "Did we win?" "For a while."

1. **For a While.** Lucian burns Erebus to stop a signal. Something on Nysa says his name.
2. **Ten Years Later.** The stars are going out one by one. Nysa calls again and the fleet leaves, with
   Lucian, whom nobody quite forgives. The game's old epilogue stages already point here.
3. **Landfall.** The large battle: a landing on Nysa with the player inside the first wave.
4. **The Other Side of the Line.** The defenders are people, and the Other Lucian leads them. "You
   invaded my world. You just haven't done it yet." Lucian finds he is the one who has.
5. **What Sael Knew.** The Admiral's order on Erebus was not a guess. Maya proves it, and the squad
   splits over what to do.
6. **For a While, Again.** A second failsafe and the same terminal, now with the player knowing who is on
   the other side of the number. It ends on the same two lines, spoken by different people.

Open questions for whoever owns the story:

- Is the Other Lucian the same man from later, or another man entirely?
- Does Maya live through mission five?
- Is the last choice the player's, or Lucian's?

## Order of work

Each step is finished when the check beside it passes in a packaged Linux build.

| Step | Finished when |
|---|---|
| 1. Chapter One looks right: light, armour, Cathedral, station | A picture of each section stands beside its approved target in `References/ArtTargets` |
| 2. Gun feel, checked by a person | Someone who has not seen the game finishes the first fight and wants to continue |
| 3. Three more weapons: close range, long range, heavy | Every arena has a fight where each of them is the best answer |
| 4. Squad and moving front line | Friendly soldiers advance, hold and fall back without a script per scene |
| 5. A second route in every arena | The map test reaches the objective both ways |
| 6. Breakable cover | A held position can be shot open, and the frame rate holds |
| 7. Music and the missing voices | No line is silent, and each section has its own sound |
| 8. Mission two | Only after 1 to 7 |

## What it depends on

- **Art.** The licensed environment and character packs on the project drive are the largest visual step
  available. They must not go into this public repository, so using them needs private storage that the
  build can read.
- **Voices.** The current lines were made with a tool that needs an Apple Silicon Mac. New lines need
  that machine, another tool, or actors.
- **A computer to judge it on.** The 2012 Mac mini can start the game at its lowest settings, but it
  cannot show what the game looks like on a modern graphics card.

Not planned: online multiplayer, an open world, or a level count to match either series.
