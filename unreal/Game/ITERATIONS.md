# Mad Craps — local playtest queue

## Before first play
1. Check betting by ray intersection, not projected screen direction. Keep targets clear of the HUD at laptop, desktop and ultrawide ratios.
2. Make the point and active bets legible: physical puck, seat-coloured chips, printed felt in room view.
3. Add a live ticket for each player and show which bets won, lost or stayed up after a roll.
4. Build MadCrapsEditor on this Mac after Epic registers UE. Fix actual compiler errors and launch a standalone session. Do not count headless harnesses as Unreal playtests.

## First playable pass
5. Run one whole hand: bet, change chip, remove, set a point, add odds, travel Come, seven out. Verify the dice, voice and ledger agree.
6. Review all 4 rooms from all 3 rail positions. Inspect clipping, felt readability, incorrect materials, lighting and sightlines. Capture actual Unreal frames before calling this done.
7. Check sound levels, overlap and speaker position with all three dealers. Verify the four AI seats make different decisions and preserve balances.
8. Profile frame time, memory, scene changes and number of live components over repeated hands. Fix issues before adding more detail.

## Next polish pass
9. Add a replayable last-hand breakdown, accessible control hints and separate sound levels.
10. Review set dressing against reliable casino-floor references. Replace rough primitives with original detailed assets, prioritising close-up dice, rails and chips.
11. Test a packaged Mac build with a clean launch and document the play path.

## Practice
Checkpoint after verified changes. Keep generated local dealer audio and engine build outputs outside Git. Record what was checked, what failed and what needs the editor.

## Checkpoints
- Felt pass: items 1–2 implemented. `Tools/check_felt.py` passed 600 projection/pick cases across five aspect ratios. The checks model camera geometry; confirm real viewport scaling, text orientation and chip visibility in the editor.
- Ledger pass: item 3 implemented. `Tools/check_ticket.py` reconciled 252 mixed-bet throws against bankroll plus open wagers. All previous headless suites passed. Next gate: item 4, native editor build.
