# Mad Craps — native single-player table

Open `MadCraps.uproject` in Unreal Editor and Play. The game mode creates the table on the engine entry map; the Play viewport needs focus. Local play credits only.

- Click a zone to bet. Right-click removes one eligible wager. Pass is locked after a point is set.
- 1 / 2 / 3 / 4 select $5 / $10 / $25 / $100. P / D / F shortcut Pass / Don't Pass / Field.
- Space throws; M toggles sound. R replenishes an empty rack with no outstanding bets.
- House settings: place and hardway wagers work on every throw and come down on a win. Don't Pass remains on the rack's betting area on a come-out 12 (push). Field 2 pays double, 12 triple. Fractional payouts display to cents.

`python3 Tools/check_payouts.py` compares the manager's extracted payout function against `rules/src` without running Unreal. It does not test the editor, UI or full state transitions. `python3 Tools/pit_audio.py` regenerates original effects. Optional local audition calls: `python3 Tools/dealer.py` on macOS. The latter are stored in ignored Saved/Dealer, not in the release assets. Replace with recorded performances before release.

## Table controls and house rules

- G cycles four original room studies (Golden Nugget, Bellagio, Caesars Palace, MGM Grand). V switches between room and felt. These are not surveyed replicas.
- C changes dealer. Generate the three local-only audition banks with `python3 Tools/crew.py`; they are not bundled in Git. M controls sound.
- Four independent rule-based guests share the dice. Seven-out moves the dice; a come-out seven does not. T holds automatic guest throws. Space shoots or signals ready during a guest turn. The human shooter needs a line bet on the come-out.
- Tab cycles panels. Come / Don't Come travel on a box number; the numbered contract cells show those wagers. Add odds on the matching number. 3/4/5x right-side odds; 6x risk on the dark side. Come odds off on come-out; don't odds work. Buy and Lay: commission only on wins, 5% of stake and winnings respectively. Place and hardways always work and come down when paid. Split wagers use fractional shares of the displayed total stake.
- Bonuses: Small and Tall pay 30:1, All 150:1. Fire counts distinct points made, paying 24/249/999:1 on 4/5/6. These are game settings, not venue-specific paytables.
- Run `python3 Tools/check_session.py` and `python3 Tools/check_shared.py` for extracted-manager scenarios using stand-ins for the engine boundary. Unreal compilation and real gameplay must be checked separately.

## Casino interiors

V opens or closes the room view. Left/right arrows move between three positions along the rail, G changes rooms, and H toggles a clean view. Returning to the felt restores the fixed betting lens. AI countdowns pause while looking around. These are original stylized room designs, not floor-plan reproductions.

`clang++ -std=c++17 -Wall -Wextra -Werror unreal/Game/Tools/check_interiors.cpp -o build/check_interiors && build/check_interiors` from the repository root checks dimensions, repeated-mesh grouping, and projection of the table and focal points at 16:9. Occlusion, materials and illumination still require inspection in Unreal.

### Review a throw

Press **L** between throws for the table ledger. Left/right selects a seat; up/down pages through bets. The left column is what is on the table now, including AI re-bets. The right is the previous throw, before new wagers, and reports profit/loss excluding returned stakes. Automatic throws pause until you press **L** again. Check `ITERATIONS.md` for the playtest queue.
