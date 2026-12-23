# Mad Craps — native single-player table

Open `MadCraps.uproject` in Unreal Editor and Play. The game mode creates the table on the engine entry map; the Play viewport needs focus. Local play credits only.

- Click a zone to bet. Right-click removes one eligible wager. Pass is locked after a point is set.
- 1 / 2 / 3 / 4 select $5 / $10 / $25 / $100. P / D / F shortcut Pass / Don't Pass / Field.
- Space throws; M toggles sound. R replenishes an empty rack with no outstanding bets.
- House settings: place and hardway wagers work on every throw and come down on a win. Don't Pass remains on the rack's betting area on a come-out 12 (push). Field 2 pays double, 12 triple. Fractional payouts display to cents.

`python3 Tools/check_payouts.py` compares the manager's extracted payout function against `rules/src` without running Unreal. It does not test the editor, UI or full state transitions. `python3 Tools/pit_audio.py` regenerates original effects. Optional local audition calls: `python3 Tools/dealer.py` on macOS. The latter are stored in ignored Saved/Dealer, not in the release assets. Replace with recorded performances before release.
