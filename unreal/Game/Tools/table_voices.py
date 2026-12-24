"""Roulette + poker dealer voices (same 3 croupier voices as craps) and slot-floor staff. Key from env, never printed."""
import json, os, pathlib, subprocess, concurrent.futures
key=os.environ.get("ELEVENLABS_API_KEY","")
if not key: raise SystemExit("NO_KEY")
root=pathlib.Path(__file__).resolve().parents[1]/"Saved"
RED={1,3,5,7,9,12,14,16,18,19,21,23,25,27,30,32,34,36}
cast={"Ruby":"EXAVITQu4vr4xnSDxMaL","Miles":"JBFqnCBsd6RMkjVDRZzb","Kit":"N2lVS1w4EtoT3dr4eOWO"}
style={
 "Ruby":dict(open="Welcome to the wheel. Place your bets.",nomore="No more bets. Hands away.",win="Winner. Congratulations.",lose="House takes the losing bets.",
   spin="Wheel is spinning.",again="Place your bets, please.",
   pk_deal="Cards in the air. Good luck.",pk_flop="Here comes the flop.",pk_turn="The turn.",pk_river="And the river.",pk_show="Showdown. Cards up.",pk_win="Pot goes to you. Nicely played.",pk_lose="Pot goes to the other player.",pk_act="Action is on you.",pk_draw="Draw. How many cards?",pk_chat="Table is warm tonight, folks."),
 "Miles":dict(open="Good evening, sir. Roulette. Place your chips, please.",nomore="No more bets, please.",win="A winning number. Well done, sir.",lose="Better luck on the next spin.",
   spin="The ball is in play.",again="Bets, please.",
   pk_deal="Dealing. Best of luck to you all.",pk_flop="The flop, ladies and gentlemen.",pk_turn="The turn card.",pk_river="The river card.",pk_show="Showdown. Show your hands.",pk_win="The pot is yours, sir.",pk_lose="The pot goes to the opposing hand.",pk_act="Your action, sir.",pk_draw="Draw round. Select your discards.",pk_chat="A fine table tonight, gentlemen."),
 "Kit":dict(open="Hey there, step up to the wheel. Pick your number.",nomore="And no more bets. Hands off the felt.",win="Oh, that's a winner. Look at you.",lose="Ouch. Not this time.",
   spin="And away she goes.",again="Get your chips down, friends.",
   pk_deal="Cards are out. Let's go.",pk_flop="Flop's coming. Hold your breath.",pk_turn="Turn card.",pk_river="Last card, river.",pk_show="Show them. Let's see.",pk_win="Nice one, you take it down.",pk_lose="Ooh, someone else takes it.",pk_act="You're up, champ.",pk_draw="Draw time. Pick your discards.",pk_chat="Big pots tonight, I love it."),
}
def numtxt(n,s):
    if n==0: return "Zero. Green."
    if n==37: return "Double zero. Green."
    return f"{n}. {'Red' if n in RED else 'Black'}."
jobs=[]
for who,voice in cast.items():
    d=root/"Dealer"/who
    for k,t in style[who].items(): jobs.append((d/f"{'rl_'+k if not k.startswith('pk_') else k}.pcm",voice,t))
    for n in range(38): jobs.append((d/f"rl_num{n}.pcm",voice,numtxt(n,who)+(" Winner." if who=="Kit" else "")))
slot={  # slot-floor host and cocktail waitress, shared guests folder
 "guestsl_host":("EXAVITQu4vr4xnSDxMaL",["Ladies and gentlemen, we have a big winner on the floor tonight.","Welcome to the slot floor. Good luck out there.","Jackpot. Congratulations to our lucky guest.","Remember, tonight's progressive is climbing."]),
 "guestsl_waitress":("FGY2WhTYpPnrIDTdsKH5",["Cocktails? Can I get you something to drink?","Drinks, hon? Anything from the bar?","Complimentary beverages, can I bring you one?","Free drinks for players, what are you having?"]),
 "guestsl_player":("pNInz6obpgDQGcFmaJgB",["Come on, come on, give me the bonus.","Ha, almost had it. One more spin.","This machine owes me money.","Ooh, that was close."]),
}
for name,(voice,L) in slot.items():
    for i,t in enumerate(L): jobs.append((root/"Guests"/f"{name}{i}.pcm",voice,t))
def make(j):
    dest,voice,text=j; dest.parent.mkdir(parents=True,exist_ok=True)
    if dest.exists() and dest.stat().st_size>1500: return 0
    body=json.dumps({"text":text,"model_id":"eleven_turbo_v2_5","voice_settings":{"stability":.45,"similarity_boost":.75,"style":.35}})
    cfg=f'header = "xi-api-key: {key}"\nheader = "Content-Type: application/json"\n'
    r=subprocess.run(["curl","-s","-m","60","-K","-","-X","POST","-d",body,"-o",str(dest),"-w","%{http_code}",f"https://api.elevenlabs.io/v1/text-to-speech/{voice}?output_format=pcm_24000"],input=cfg,capture_output=True,text=True)
    if r.stdout.strip()!="200": dest.unlink(missing_ok=True); print("FAIL",dest.name,r.stdout); return 1
    return 0
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as p: bad=sum(p.map(make,jobs))
print("clips",len(jobs),"failed",bad)
