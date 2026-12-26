# Sports bar — Mac Unreal Development

Open Mad Craps and press **B**. Press **B** again from the bar to return. While walking, R and G are available within the bar. Exit darts or pool before choosing another activity.

- **R** or click the large TV from bar view: select BETMAN TV and pick up the remote. Use arrows, Return (OK), Delete/Backspace (back), Space (play/pause), and R or Escape to put it down. **T** outside remote mode cycles the big-screen layouts. **M** mutes. The app may need time to start. The Android TV app is distinct from the DEV race information board. The board does not establish which race is on the video.
- **G**: golf. Q/E change equipment set, 1–4 select a ball, up/down change club, left/right aim, C switches bay/course, Space or click hits at the indicated power. On the green the putter is automatic. After three holes press Space to restart. Escape returns to the bar. G outside the bar switches venues.
- **Q**: pool. 1 plays Rico, 2 local players. Left/right aim, Shift for fine aim, hold and release Space for power. V changes camera. Q leaves.
- **D**: darts. **F**: aquarium.

## Local requirements and limits

The local launcher runs the Unreal 5.9 Editor Development target in `-game` mode, not a packaged Shipping app. BETMAN TV needs the installed `betmantv` Android TV AVD, app `nz.co.betman.tv`, SDK under `~/Library/Android/sdk`, port 5554 and `tools/betman-tv.sh`. No emulator, login state or credentials are included here.

Golf is a keyboard/mouse simulation of Pebble Beach holes 7, 8 and 18, not a full course or a launch-monitor interface. Tees, greens and hazards are approximations. The solver in the tests is not an automatic player in the game. Ball speed, spin, forgiveness, conditions and carry are simulated, not manufacturer test results. Equipment names identify modeled options, not sponsorship.

Layout © OpenStreetMap contributors, https://www.openstreetmap.org/copyright . The derived course data in `Content/Golf/*.golf` is available under ODbL 1.0 (https://opendatacommons.org/licenses/odbl/1-0/). Elevations: USGS 3DEP. Surface images: ambientCG Grass001, Grass005, Ground054, Bark012, LeafSet019 (CC0). `Tools/golf_course.py` builds the course data. `Tools/golf_materials.py` creates the saved materials via Unreal Python with commandlet rendering. Neither is needed for normal play.

## Checks

From the repository root, compile `unreal/Game/Tools/check_golf.cpp` and `check_pool.cpp` separately with clang++ -std=c++17 -O2 -Iunreal/Game/Source/MadCraps. Run both executables from the repository root. Run `python3 unreal/Game/Tools/check_full_table.py` for the wager layout.

With no other game instance using the project, use `-game -RenderOffscreen -unattended` plus one of `-RemoteReview`, `-GolfReview`, `-PitReview` or `-PoolReview`. Check fresh PNGs under `unreal/Game/Saved`. RemoteReview simulates key presses at the HUD handler, not at the physical keyboard. GolfReview includes a scripted wedge and a putting scenario. Check live keyboard/mouse and audio separately.
