# Sky Dreamer

A calm, realistic game for one player. Walk in a quiet place at night, look up, and enjoy the aurora, the Milky Way and the stars.

## Stage 1

- **Place:** a fjord shore in northern Norway, with steep snowy mountains, a wooden pier and a small cabin.
- **Season:** winter, with snow on land and open sea water that reflects the sky.
- **Player:** a human who can walk and look around.
- **Sky, in build order:** real stars and moon, aurora, Milky Way.
- **Feeling:** calm, no goals.
- **First version:** plain grey shapes, to get the layout and the view right before adding detail.

## Decisions

- **Engine:** Unreal Engine 5.9.0 with Xcode 26.1.1.
- **Target machine:** MacBook Pro, M1 Max, 32 GB, macOS 26.7.1. Epic lists Nanite as M2 or newer, so stage 1 uses regular detailed models. Lumen software ray tracing is supported on M1.
- **Scale:** real distances and sizes from the start, because the rocket stage needs them.
- **Stars:** positions come from real star data, calculated from date, time and location.
- **Aurora:** placed at its true altitude, about 100 to 300 km.
- **Sky settings:** location, date, time speed, aurora strength, cloud cover and star brightness can all be adjusted.
- **Seasons:** a setting with all four seasons, separate from the sky. Only winter is built for now.
- **Places:** a setting. Each place is its own map and shares the same sky and player. Only northern Norway is built for now.
- **Sky pieces:** stars, moon, Milky Way, aurora and clouds are separate, and none of them depends on the place.
- **View switch:** eye view and camera view, because long exposure photos look brighter than real life.
- **Single player:** no network code for now. One shared clock and random seed drive the sky, and the code does not assume there is only ever one character, so friends stay possible.

## Later

- Airplane, with larger terrain and flight above the clouds
- Rocket, with orbit, the Moon and planets
- Sky journal for discoveries
- More places, such as Finnish Lapland for quiet pine forest, or New Zealand for the bright center of the Milky Way
- Spring, summer and autumn
- Fantasy skies
- Friends in the same world

## Risks

- Epic recommends macOS 15 and does not state a maximum version. An empty project must build and run on macOS 26.7.1 before any real work starts.
- The rocket stage needs a full planet, which is the biggest later job.
