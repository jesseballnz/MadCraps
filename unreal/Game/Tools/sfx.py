"""Game sound effects via ElevenLabs sound-generation. Key from env (never printed). Writes Saved/Sfx/*.pcm (24k mono s16)."""
import array, json, os, pathlib, subprocess, concurrent.futures
key=os.environ.get("ELEVENLABS_API_KEY","")
if not key: raise SystemExit("NO_KEY")
root=pathlib.Path(__file__).resolve().parents[1]/"Saved"/"Sfx"; root.mkdir(parents=True,exist_ok=True)
S={
 "card_deal":("A single playing card slid across a felt casino table, crisp flick",1.0),
 "card_flip":("Playing card flipped over onto felt, soft snap",.8),
 "card_shuffle":("Riffle shuffle of a deck of playing cards in a casino, close up",2.5),
 "chips_push":("Stack of clay casino poker chips pushed across felt, clatter",1.4),
 "chips_stack":("Casino chips being stacked and tapped, clink clink",1.2),
 "chips_win":("Big pile of casino chips dragged toward a winner, rattling",2.0),
 "fold_toss":("Cards tossed face down onto a felt table, a soft slap",.8),
 "knock":("Knuckles tapping twice on a wooden card table",.6),
 "dice_shake":("A pair of dice rattling in a hand, then thrown across a craps table and bouncing off the wall",2.5),
 "dice_land":("Dice bouncing and settling on felt of a craps table",1.5),
 "crowd_cheer":("Casino crowd around a craps table erupting in a loud cheer and applause",3.5),
 "crowd_groan":("Casino crowd groaning in disappointment at a craps table, seven out",2.5),
 "stick_call":("Wooden stick sliding a pair of dice back across a craps table",1.2),
 "reel_spin":("Slot machine reels spinning with ratcheting mechanical clicks and rising electronic whir",2.5),
 "reel_stop":("Slot machine reel stopping with a solid thunk and click",.8),
 "slot_win":("Slot machine small win jingle with bright bells and coins dropping in a tray",3.5),
 "slot_jackpot":("Slot machine jackpot with siren, ringing bells, cascading coins, celebratory",6.0),
 "slot_lose":("Slot machine losing spin, soft low descending blip",1.0),
 "slot_button":("Slot machine arcade button press, plastic click and beep",.5),
 "roulette_spin":("Roulette wheel spinning with a ball racing around the track, wooden rattle",4.5),
 "roulette_ball":("Roulette ball dropping and bouncing between pockets, clicking, settling",3.0),
 "roulette_win":("Dealer pushing chips to winner at roulette, soft chime",1.5),
 "ui_click":("Soft casino UI click, subtle",.4),
 "ui_deny":("Short soft error buzz, subtle",.5),
 "coin_pay":("Handful of coins and chips dropped into a metal tray",1.5),
 "glass_clink":("Two whiskey glasses clinking with ice",1.2),
 "lighter":("A zippo lighter flicking open and lighting a cigar",1.5),
}
def mono(path):   # the API returns interleaved stereo; the game plays mono
    a=array.array("h",path.read_bytes())
    path.write_bytes(array.array("h",((a[i]+a[i+1])//2 for i in range(0,len(a)-1,2))).tobytes())
def make(item):
    name,(text,secs)=item; dest=root/(name+".pcm")
    if dest.exists() and dest.stat().st_size>3000: return 0
    body=json.dumps({"text":text,"duration_seconds":max(.5,secs),"prompt_influence":.6})
    cfg=f'header = "xi-api-key: {key}"\nheader = "Content-Type: application/json"\n'
    r=subprocess.run(["curl","-s","-m","90","-K","-","-X","POST","-d",body,"-o",str(dest),"-w","%{http_code}","https://api.elevenlabs.io/v1/sound-generation?output_format=pcm_24000"],input=cfg,capture_output=True,text=True)
    if r.stdout.strip()!="200":
        print("FAIL",name,r.stdout,(dest.read_text(errors='ignore')[:140] if dest.exists() else "")); dest.unlink(missing_ok=True); return 1
    mono(dest)
    return 0
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as p: bad=sum(p.map(make,S.items()))
print("sfx",len(S),"failed",bad)
