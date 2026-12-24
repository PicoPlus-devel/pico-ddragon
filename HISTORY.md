# History of changes

## v0.1

- First release: *Double Dragon* and *Double Dragon II: The Revenge*, from MAME's ROM sets, with sound.
- The World, US and Japanese versions of both games play. With both games on the SD card, a carousel shows them, with the title screen of each game; in pico-bootLoader's attract mode it moves to the game that is about to start.
- The DIP switches can be changed in the settings menu. Saving a change restarts the game.
- Boards without PSRAM, such as the Raspberry Pi Pico 2, run the games from flash. The first time a game starts, its data is copied into the board's flash, with a progress screen, and the board restarts into the game. Later starts take a fraction of a second. The flash holds one game at a time.
- The game also runs from [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), including its attract mode.
- The games run at the 60 Hz of the display, about 4.5% faster than the arcade's 57.4 Hz. The music keeps its pitch and tempo.
