# Mac room review

From craps (between rolls) or the bar press W or Tab to walk. WASD moves, mouse or arrows look, Left Shift speeds up. Tab or Escape returns to the room camera. E takes the game indicated by the footer. On the casino floor the passage is behind the craps camera, toward the roulette side. B still switches rooms. In the bar walk to the board and press E, or use D from the normal bar camera. Space throws. T changes the main TV, N cycles available events.

Walking uses shoulder-expanded architectural footprints with axis sliding, not simulation of NPC collisions. Poker and roulette are entered from their approaches, not by walking onto the raised table platforms. The route review drives the same displacement and room threshold code, not keyboard or mouse events.

## Reproduce

Build MadCrapsEditor Mac Development. With no other game instance, run the UnrealEditor binary against MadCraps.uproject with `-game -RenderOffscreen -ResX=1440 -ResY=810 -NoSplash -unattended` and one switch at a time. Export DEVELOPER_DIR pointing at Xcode.app/Contents/Developer first. Screenshots are under Game/Saved. Use a separate log for each run and check timestamps.

* `-WalkReview`: WALK points 0–7, enters bar at 2 and returns at 7, Walk0–4.
* `-HouseReview`: PokerRoom, WheelRoom, WheelClose, WheelGuests, WheelFace.
* `-BarReview`: Bar0–2, Dart0 and two dart replays Dart1–2. Hit positions are random.
* `-RoomAudit`: warm up for 9 wall-clock seconds, sweep the bar camera for 15 seconds, report ROOM AUDIT (FPS, median, p95, p99 in ms and count over 50 ms), then save Room0–3. These are HUD tick intervals, not GPU-only timings or presentation timestamps. Compare like settings; background workloads, streams and shader warmup affect results.

The .uasset files are ready to load. To regenerate only the new materials use the Unreal Python commandlet with `-run=pythonscript -script=<absolute-path> -AllowCommandletRendering -RenderOffscreen -unattended`, first lounge.py then table_detail.py. The latter also enables instancing on shared material assets. Do not use NullRHI.

Mac play defaults to Lumen hardware ray tracing with surface-cache lighting, 83% primary screen percentage and 100% TSR history. Output remains 1440×810 in the local launcher. Append `-FullQuality` to bypass these three overrides and use the project's settings. Idle casino rail and slot animation pauses inside the bar; active player spins still settle, and fish, media and DEV race updates continue.
