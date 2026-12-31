# Bugs of the original game

The code of these is byte-identical in the decomp, so the retail exe has them too.

## Fixed

- **Nobody gets the car of the Rocket Racer.** Winning against Sam Sanister unlocks the car of that boss for "Choose Car", and
  `cStoryManager::InformRaceResult` (0x00411b10) has the same for the Rocket Racer and car 37. But it asks for Xalax inside the branch for all other worlds, so
  that line never runs. The port gives the car, also when a saved game is loaded in which the Rocket Racer is beaten.

- **Names that players typed are lost with every saved game that is loaded**, and with a change of the language. `SetUpStuffAfterLoadingGameData` (0x00429580)
  sets the loaded names and then the language, and `cSecondaryManager::SetNewLanguage` (0x0042a6b0) always puts "1UP" and "2UP" in their place. The port
  replaces only names that are still those of the old language.

- **Memory is overwritten when more than 16 weapons are held or in flight.** `cWeaponsManager::WeaponIsActive` (0x00490170) does not look at the size of its
  list, and the renderer of the weapon pickups lies behind it. The list now holds every weapon there is.

- **Memory is overwritten when a world has more than 1500 objects.** `cObjectList::AddObjectToList` (0x004a3290) can make its list longer, but asks the
  application whether it may, which says no, and then writes behind the list. `cLegoWorld::LoadLayerMask` (0x0049b190) does not ask at all. Both lists now grow.

- **Oil slicks vanish at half their strength, and come back like that.** `cWeaponOilslick::UpdateObject` (0x00488bb0) divides by the whole life of the slick
  instead of the time for fading, and nothing makes it solid again when it is used a second time. The boss of Dino Island drops them.

- **The clock of the Arctic's bonus game does not beep** when the time runs out, as those of the others do: `cArcticBonusGame::StateActive` (0x00495850) lacks these lines.

- **The passenger in the taxi is shown as still waiting** on the map of Sandy Bay's bonus game. `cSandyBonusGame::StateDrivingSolo` (0x004988d0) marks the entry
  behind the last passenger instead of the one who got in.

- **Lap times are missing after a league race** if the race before was on the same track with fewer laps: the clocks keep room for the laps of the first
  one (`cCheckPointSupervisor::RegisterObject`).

- **The arrow points nowhere in battles and while driving around.** Within 100 units of its target it leaves the edge of the picture and flies to it, even if that is far to the
  side: `cHUD::UpdateCPArrow` (0x004310a0) takes the direction for one of length 1, which it only is in races.

- **Shockwave stutters**: its sound begins anew in every step for a quarter of a second (`cWeaponShockwave::UpdateObject` 0x0048a2f0).

- **The trail of the slizer fades in steps**, because both ends of each piece get the strength of the same end (`cWeaponSlizer::Render` 0x0048c340).

- **The music's volume jumps back** if it is changed in the pause while a fanfare plays (`cLegoRacer`, `m_CDOrigVolBeforeMute`).

- **The cheat for all cars does not reach "Choose Car"** when it is used in the adventure (`cStoryManager::ActivateCheat` 0x00411eb0), unlike that for the tracks.

- **The game hangs when a music file cannot be opened.** `cStreamingMusic` sets its "worker is busy" state in the
  constructor and only clears it when the file has opened. The next change of track then waits for ever in
  `ReleasePlaybackBuffer` (0x004f1bc0). It now waits only if there is a buffer. Music and commentary files are also opened
  for shared reading.

- **"Next Target" on a stick stays pressed after letting go.** `PollInputDevice` (0x004b86f0) reads the upper half of an axis only below 0, so it misses the exact middle. The button is
  now up there, too.

- **The input thread reads data that the main thread is changing.** Only the polling itself (0x004b85a0) and `Restart` (0x004b7c70) take
  the lock, so a new controller, new key assignments, the pause or the clock could be seen half changed, and a poll was left out
  whenever the lock was taken. All of it is under the lock now, which waits instead of giving up.

- **Every sound begins with a tiny click and ends too early.** `ParseAiff` (0x00502d10) takes the 8 bytes in front of the samples for
  samples and leaves out the last 8. The port's own reader (`src/sound/SoundFile.cpp`) does not.

- **`/highqualitysound` and `/lowqualitysound` do nothing**: `GameMain` sets the quality, and `cGameManager::InitialiseGameData` replaces
  it with the setting of a new game ("stereo") before the first picture. They now count wherever the setting is applied
  (`cSecondaryManager::SetSoundQuality` 0x00427970), as `/nosfx` does, so they also go before the choice in the menu.

- **No sharp shadows on mirrored tracks.** At the highest detail `RenderShadow` (0x004e00d0) darkens the shadows with a rectangle over the
  whole picture. It is not mirrored, but the side that is left out is the one for mirrored pictures, so the rectangle is never drawn.

- **The end of a race uses deleted memory.** `cLegoCar::ShutDownObject` (0x004425a0) asks the wheels' collision objects for their shells after
  it has deleted them. `cThrusterMobile::ShutDownObject` (0x004520d0) leaves its flares on, which are then drawn at the place of the deleted
  thruster, and waterfalls hand their particles back to a `cParticleManager` that is already gone. In retail the old contents are mostly
  still there, so it is rarely noticed. The port detaches the shells first, stops the flares and forgets the pool.

- **Quitting in the middle of a race uses deleted memory.** `cObjectList::ShutDownAllObjects` (0x004a3710) goes by the order of the list, and
  `cLegoUniqueBlocks` deletes its models before the cars that show them are shut down. The port takes the track and the world down first
  (`cGameManager::LeaveWorld`).

- **The game crashes when a sound file is missing**: `UpdateEffects` (0x004af980) and `GetSoundStatus` (0x004b0290) use the effect's
  buffer without asking whether there is one.

- **Unset values in the sound system**: the quality it starts with, for each effect whether it was playing, which `Restore`
  (0x004b1150) reads, and how long the first pause of a sound that comes and goes lasts (`UpdateEffects`). They are set now.

- **Coarse sky on computers with 2 GB of memory or more**: `cPS2Renderer::Initialise` (0x004ac130) keeps the size of the memory and of the
  texture memory in numbers with a sign. They become negative, and `UseHighResolutionTextures` (0x004dc4c0) decides against the sharp sky.
  The port stops at the largest number.

- **A skeleton gets a random orientation** when its forward direction is the same as its up direction:
  `cWalkerSkeleton::MoveWalkerSkeleton` (0x004525b0) then uses a quaternion that was never set. It now keeps its orientation.
- **A ray against a collision tree uses an unset size** in the axis that is not split (`ScAABBtreeRayIntersection.cpp`). Now it is
  the size of the whole box.
- **A window that is not in front draws nothing**, although the race goes on: `cPS2Renderer::BeginRendering` (0x004dd130) checks
  for the foreground window. Now only in full screen.
- **All copies of the game share one lock for the input**, the named mutex `ATDControlInterfacePollMutex` (0x004b94c0), so a
  second copy (`/multi`) holds up the first. Each copy now has its own.
- **If DirectSound refuses the window or the format, the device is released twice** and the game crashes: `Initialise` of all three
  outputs (0x004f0550, 0x004f0b10, 0x004ef9d0) releases it and keeps the pointer, then the destructor releases it again. Now only
  the destructor does.
- **Contacts get lost if the game's memory lies above 2 GB**: the list of contacts (`scColl`, read in 0x004f97f0 and 0x004f9d50) keeps an
  address or the number of the next free place in the same field, and takes it for an address if it is above 32 as a signed number.
  Retail never gets such addresses, 64-bit systems do. The list now records which places are in use.
- **Loading a world could crash**: `cExplosionHotFragments::Initialise` (0x00471450) clears as many entries as a
  counter says that nobody has set. It only went well as long as the memory happened to be 0. The counter starts at 0 now.
- **Some models name a texture their table does not have** (`cModel::ReadModel`): the original took the number behind the table. The
  port takes "none".
- **Reads and writes just outside of texts and lists**: animated textures (`cMultiFrameTexture::Load`, end of the file), names of body
  parts shorter than "store", and the lap timers, which read their start values again after these were gone.
- **Values nobody set**, found with Clang's memory sanitizer in the demo races. They now start at 0: the head mode of skeletons, the
  walker's contact, the rage state of computer drivers, the "just asked" mark of the menu, the connection timeout and the
  transparency of the sea's material (`cSea::InitialiseObject` 0x004fde10 leaves what is on the stack).
- **After a crash the driver leans forwards or backwards by chance**: `cLegoNormalRacer::UpdateObject` (0x00447735) passes the
  direction of the hit without setting it. The driver now always leans back.
- **Long messages are written past the end of their buffer**: `Fatal` (0x004ab2a0), `MyPrintf` (0x004ab3b0), `PrintSpec` (0x0045f950) and
  `ReportDirectSoundError` (0x005032f0) check the length only afterwards. They now cut the text off.
- **The brightness of the hot fragments of an explosion** multiplies 0 by a value nobody set in the middle of their life
  (`RenderDirectly` 0x004716e0), which goes wrong if that is infinite or not a number. It is 0 now.
- **A number on the command line that is missing or has no digit was read from memory left there by chance**: `CmdLine_GetArgInt` (0x004b4b30)
  looked for a digit behind the end of the value too. Now it is 0. Found by reading.
- **The cloud of the shockwave flies off at more than 60 pictures per second**: `cShockwaveParticles::RenderDirectly` (0x0048b330) moves it by
  the difference to the last place, but keeps the last movement instead of the place. That is only right for the first two pictures of
  a step; two halves of a split screen count as two. The port keeps the place. Found by reading.
- **The ring of the menu reads before its table**: `cCircularThing::Update` takes the angle of the chosen icon also when no menu is open (-1), and gets a
  pointer as a float. It turns to the right place anyway. The port takes 0. Found with the sanitizers.
- **Several slips in the code for the network**, which could never show because its game cannot be reached (see below). All found by reading:
  - A player who has left has no record any more, so `cNetworkControl::UpdateObject` (0x00493a40) and `DeadPlayerCallback` (0x00493760) read
    and clear the memory before the table of players: chat and timers.
  - `StopForData` (0x004f4710) keeps a pointer into the list of players, which moves up when somebody leaves. The port has no such function any more, nobody waits for a single player.
  - While it waits it wants to ask for a missing step every 90 ms, but `StartRetry` (0x004b9030) notes the time of the race, which stands still
    then, and `GetRetryTime` compares it with the clock. So it would ask without a pause. Gone from the port as well.
  - A client recognises that the host has gone by its number, which `GetHostPlayerGameID` (0x004b27f0) no longer knows then. The 0 it returns
    is right only because the first player always has the number 0.
  - `MaintainPlayerData` (0x00494670) gives a new player the first free record, but notes "alive" in the record with the number of the player's
    place in the list. If somebody has left before, that is another one: the new player counts as gone since step 0, and the computer would drive.
  - `cPacketTracker::GetTracker` (0x00495360) returns 0 when 128 messages are under way, and every caller writes to it. Which
    of the 128 places are taken is never set at the start either.
  - `BroadcastMyName` (0x004940c0) and `BroadcastMyCar` (0x00494170) also send what happens to be in the memory behind the name and in the unused
    bricks. It is 0 now.
  - `ServerStartingRace` (0x00494420) divides the slowest answer in seconds by the length of an input sample in milliseconds, so the delay of the
    inputs is always 5 samples (a sixth of a second), however slow the connection. Nothing answers in retail either, so the time would grow for ever.
  - The records of the players are never set at the start (0x004935b0). A place is free when its number is -1, so with other values in the memory
    nobody gets one. Found by the port with the sanitizers.
  - `NetworkRacerFinished` (0x00494d10) writes before the table if the player has left.
  - `cLegoRacer::ProcessNormalRacerCamera` (0x00449750) and `cCinematicGameInterfaceLR2::BuildShotList` (0x0045c380) take the number of the car for
    the number of the viewport. In a network race the own car can be number 7, and there are four viewports. Found with the sanitizers.
  - `cControlInterface::ReadController` waits for the inputs of the others from step 1 on (0x004b8250), so those of step 0 may be missing on one computer and not on another.
  - While the host waits for the others to load, it does not notice that one has left, and counts those who are gone.
  - The list of found games is shown before their number is set for the first time (0x00493990), so up to five names are read from unset memory.
    That the race has to end (`m_forceEndRace`) is never set to 0.
  - The results of a race with seven or eight players: `cHUD::UpdateNetworkRaceResultsText` has six texts for the times. It writes those of the last two behind
    `m_texts`, and the game crashes. The port has two more.
  - In a battle the player whose car is out sends no inputs any more, but the host waits for them. With three players or more the battle stops for good.
  - A guest whose host leaves after the race waits for its choice for ever.
  - When a message ends the race, the cameras move once more with the cars that have just been deleted.
  - A letter above 255 typed into the chat, for example the euro sign, reads behind the font's table of 256 letters. It becomes a "?" now.

- **A player's name that is too long is written past its end.** `sPlayerName` (0x0040af10, 0x0040af30) has room for 9 letters and copies up to the end of the text, whatever its
  length. The names of the retail files are short enough; with a changed or missing text file memory was overwritten. Longer names are cut now.
- **The car builder may crash when it opens**: the constructor of `cScrollingMenu` (0x004609e0) leaves the row, the move under way and the waiting move as the memory was. The car builder
  first shows this menu without the camera for its bricks. If the memory says that a move upwards waits, the menu starts it and uses that camera, which is not there. They have
  their values from the start now.

## Open

- **The force feedback vibrates ten times slower than asked for** (0x004ed030, 0x004ed250): the length of one vibration is taken times 10000 instead of
  1000 on the way from milliseconds to microseconds. The special attack asks for 100 Hz and gets 10 Hz, the shaking of the camera 80 Hz and gets 8 Hz.
  Kept, as the wheel is meant to feel as it did. In the same place the upper limit of a push to the side looks at the wrong axis (0x004ec820)
- **The clock of the pause, the cheats and the loading screen jumps back by 72 minutes** once 35 min 47 s have passed since the timer
  was last reset: `GetCurrentTimeInSeconds` (0x00434150) counts microseconds in 32 bits with a sign. If that moment falls into a pause
  or a loading screen, the menu gets a negative time step or the loading picture stands still. Found by reading, not seen in the game.
- **A crash while the dinosaur world loads, seen once** (`/demo 2`, about 8 s after the start, with a second copy running): access
  violation in a string function of the C library, caller unknown. It may be the port's, the decomp's or the original's.
  The game now writes `crash.txt` with the call stack.
- **The player for race commentary cannot read its file**: nothing sets the buffer its reads go to (`gAsyncReads` 0x006e4810). Nothing
  starts it either (`cPS2SoundInterface::StreamingSFXInit` 0x004ee700), so it is not noticed.
- **The steam of the thrusters is never seen**: `cThrusterMobile::InitialiseObject` (0x00451d80) does not set the last member of the steam's
  descriptor, non-zero there means asleep. The place on the stack always holds the return address 0x0049b46e from
  `cLegoWorld::InitialiseGameObjects`, so both jets sleep for good. The port sets it to 1 to look like retail; 0 would show the steam.
- **The game over the network was left unfinished and cannot be reached**, although menus, texts and the sending code are in the exe:
  - "2 Player" in the main menu opens the split screen (page 0x13) directly (0x00420dea); nothing opens page 3, "Splitscreen / Network".
  - "Network" on page 3 is disabled unless `cNetworkControl::m_initialised` is 7 (0x0041e243). The constructor sets 1 (0x00493662), and no
    code that sets 7 was found.
  - `cNetworkManager::Initialise` (0x004b1550) and `SelectServiceProvider` (0x004b1fa0) are never called, so DirectPlay never starts. The port has
    connections of its own instead.
  - The receiver is missing: no code was found that takes the names, cars, chat lines and the start of the race sent by the others. `LR2.MAP`
    of the PS2 version lists its functions (`MessageHandler`, `ReceiveName`, `StartTheRace` ...) only as unused. Showing the menu alone
    would therefore lead to a lobby from which no race starts.
  - More in these pages, all repaired in the port: "Start Game" of a league begins it on this computer alone, and the league of the last time is still in the list.
    Escape does nothing in the lobby although the help line shows it, and leaves the list of games while the search goes on. The list of players (0x00494cd0) shows
    the first records, not the players who are there, so one is missing after somebody has left. A battle shows the track of the last race. The name of a game is
    copied into 24 letters whatever its length (0x00422d60), but it comes from another computer.

- **The tornado does not pull loose objects in large parts of a world.** The search for them (0x004fb610) stores the lower limit of z in that of x, so
  the one of z stays 0. Repairing it changes races.

- **The bosses of Mars and the Arctic never steer around obstacles.** The code for it (`MechAI.cpp` 0x0045a740, `BergAI.cpp` 0x00454070) only runs for cars, which they
  are not. Repairing it changes these races, and how hard they are, so the port only does it with `SmartBosses = 1` under `[Game]` in `settings.ini`, or `/smartbosses`.
  The one of Mars is then two percent faster over two laps. In the Arctic nothing stands in the way of the boss, so nothing changes unless something gets there.

- **A battle in which both cars break in the same step is won by player 2** (`BattleControl.cpp`). There is no text for a draw.
