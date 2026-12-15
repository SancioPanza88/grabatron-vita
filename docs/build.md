# Building the Vita port

Use Bash, Python 3 and VitaSDK with SDL2 (GXM) and zlib. Set `VITASDK` to the SDK root. From a clean checkout, point the restore script at the original 0.1 package outside the checkout.

```sh
python3 restore.py ../Grabatron-Vita-0.1.vpk
bash build.sh
```

The script verifies the release checksum and extracts the game files into `ready/`. The VPK contains the data from Grabatron 1.5.5. Keep it with this build. The generated C++ methods in `gen/` rely on the field layout of those exact classes. The runtime executes the other methods in `vm.h`. SDL2 handles graphics and input. Music streams through stb_vorbis.

Release 0.2 uses title ID `GRABV0001` and internal version `00.14` so VitaShell can update release 0.1 (`00.13`) in place. The game data is unchanged, so `restore.py` still reads it from the 0.1 package.

## Frame timing

For a normal play session, exit with Start + Select. Read the gameplay summary at the end of `ux0:data/grabatron/vita.log`. It counts elapsed time between frame submissions. It does not measure panel refreshes.

To run the input replay, start with an empty `ux0:data/grabatron/bench/` folder. Create `ux0:data/grabatron/benchmark.txt` containing `1` for 2,620 frames or `2` for 10,800 frames. The replay uses its own saves. It advances the simulation by 16, 17 and 17 milliseconds in rotation, and records actual frame intervals in `bench/frames.csv`. Use rows with `playing=1` for gameplay figures.

For screenshots, also create `capture.txt` containing `1` beside `benchmark.txt`. This shorter run includes framebuffer readback, which changes timings. Remove both marker files before playing normally.

## Credits

Grabatron and its game content belong to their respective owners. This is a private port for personal use. The Vita controls follow [grabatron-pc at d6c876d](https://github.com/SancioPanza88/grabatron-pc/tree/d6c876d3cf9ba8c75857f447faeb3abc92d94a12). The license for stb_vorbis is included in `stb_vorbis.c`.
