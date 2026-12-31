# History of changes

## v0.2

- **Adafruit Fruit Jam Touch Deck.** The games now run on an Adafruit Fruit Jam with the [Fruit Jam Touch Deck 2.8"](https://www.adafruit.com/product/6562) display instead of a monitor, with sound from the speaker or the headphone jack of the Fruit Jam. See [Fruit Jam Touch Deck](https://github.com/PicoPlus-devel/pico-ddragon#fruit-jam-touch-deck) in the readme.
- **USB controllers.** A USB controller that briefly stopped responding stayed unresponsive until it was plugged in again. It now recovers by itself.
- **Button layout.** A NES controller now attacks with B and jumps with A. Controllers with four face buttons follow the new *Button Layout* setting, as in pico-infonesPlus. NES, the default, attacks with the bottom button and jumps with the right one. SNES attacks with Y, jumps with B and uses A for the third button (Double Dragon: punch, jump and kick). Rapid fire follows the attack button and is now called *Rapid Fire on B*.
- **Volume.** *Fruit Jam Volume Control* in the settings menu is now called *Volume* and also sets the level of the Feather RP2350 with the TLV320DAC3100 and the audio jack of the Olimex RP2040-PICO-PC. A short tune plays while it is selected, so you can hear the level.
- **Game list.** The game played last no longer starts by itself after ten seconds: the list waits until you choose a game.

## v0.1

- First release: *Double Dragon* and *Double Dragon II: The Revenge*, from MAME's ROM sets, with sound.
- The World, US and Japanese versions of both games play. With both games on the SD card, a carousel shows them, with the title screen of each game; in pico-bootLoader's attract mode it moves to the game that is about to start.
- The DIP switches can be changed in the settings menu. Saving a change restarts the game.
- Boards without PSRAM, such as the Raspberry Pi Pico 2, run the games from flash. The first time a game starts, its data is copied into the board's flash, with a progress screen, and the board restarts into the game. Later starts take a fraction of a second. The flash holds one game at a time.
- The game also runs from [pico-bootLoader](https://github.com/PicoPlus-devel/pico-bootLoader), including its attract mode.
- The games run at the 60 Hz of the display, about 4.5% faster than the arcade's 57.4 Hz. The music keeps its pitch and tempo.
