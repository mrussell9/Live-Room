# Checks that drive a test copy of Live Room

Each script starts its own copy of the app (its own data folder under `$TMPDIR/liveroom-tests`, silent,
answering only on 127.0.0.1 from port 8751), drives it over HTTP and stops it by process id. The real app and
its data folder are never written to; its `session.xml`, `plugins.xml`, `audio.xml` and `levels.xml` are read
once to make the test band. Superior Drummer 3 and its core sound library must be installed.

    cmake --build build-drums                 # the copy that is tested (or set LIVEROOM_TEST_APP)
    python3 Tests/velocity_engine.py          # curves per note: kits, scenes, relaunch, state reads, loudness
    python3 Tests/velocity_migration.py       # bands kept by older builds are put right once, at launch
    python3 Tests/pad_levels.py               # the level of each way of hitting a drum (the hi-hat's closed, open, pedal)
    python3 Tests/hat_pedal.py                # the hi-hat pedal: hits that follow it, where each of its sounds begins, kept with the member (measured against each sound's own note)
    swiftc -O Tests/wk.swift -o "$TMPDIR/liveroom-tests/wk"   # the phone page in WebKit, for those below
    python3 Tests/drum_page.py                # the Superior Drummer screen: one view around the piece chosen on the kit
    python3 Tests/velocity_page.py            # the velocity curve on that screen
    python3 Tests/pad_levels_page.py          # the hi-hat's levels (and each drum's) on that screen
    python3 Tests/hat_pedal_page.py           # the hi-hat's Pedal block on that screen (the switch, the last hit) and its "Pedal positions" screen: one upright bar with a point for each sound, Set closed / Set open

Don't rebuild while a copy is running: relinking the app stops the copy.

Two sessions running checks at once must not share a work folder (one stops the other's copy): give each its own with
`LIVEROOM_TEST_DIR="$TMPDIR/liveroom-tests-mine"` (and build `wk` into it).
