# What could still be done

- The Mega-Cart and Final Expansion. There was no file of either here to try.
- Somebody listening to it, and playing with real paddles.
- Twister (a 16K tape) never gets past its loading screen : its own fast loader reads the whole tape and finds nothing. Compare with VICE.
- **Found by the owner, 26th December 2026** : works, but the speed seems wrong to the owner in Astroblitz (`/vic20/astro.crt` ; joystick up starts it). It is an NTSC game, and the board was set to PAL, which runs it at 50 frames a second and not 60, with its picture in the corner. That may be all it is, or not : find out how the game times itself, and compare with VICE in PAL and NTSC. On the board it takes about 70% of core 0 against Omega Race's 22%, which is odd too. In NTSC it held 60 frames a second at the title. Perhaps a cartridge could say that it is NTSC.
