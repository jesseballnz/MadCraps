"""Darts highlight commentator (guestdt_<cat><i>.pcm in Saved/Guests). Key from env, never printed."""
import json, os, pathlib, subprocess, concurrent.futures
key=os.environ.get("ELEVENLABS_API_KEY","")
if not key: raise SystemExit("NO_KEY")
root=pathlib.Path(__file__).resolve().parents[1]/"Saved"/"Guests"
V="pNInz6obpgDQGcFmaJgB"
L={
"bull":["Right in the bull! What a dart!","Bang in the middle of the board. Unbelievable.","Bullseye! The crowd is on its feet!","That is pure class, straight into the red."],
"tre":["Treble! Look at that, absolutely sublime.","Into the treble. That is how you do it.","Right in the narrow bed, superb darts.","Treble top! The place is rocking."],
"dbl":["Double in! Fantastic precision.","Right on the wire for a double.","A clinical double, ice cold.","Ooh, straight into the double ring."],
"big":["That is a big score. Lovely darts.","Heavy scoring, he is flying now.","Great dart, that puts the pressure on.","Powerful stuff, right in the heart of the board."],
"low":["Not the best. A bit scrappy there.","Pulled it wide, that one will hurt.","Slim pickings, not what he wanted.","Dropped short. He will want that one back."],
"miss":["Oh no, wide of the board! That's off the wall.","Missed the lot, absolutely nothing.","Right off the board. Painful.","Air shot. That stings."],
"bust":["Bust! Throws it all away.","Oh dear, too many. He goes back to where he started.","Bust. Heartbreaking.","That's a bust, what a shame."],
"shot":["Game shot! A wonderful finish, what a leg!","He's done it! Checked out, take a bow!","Game on! And that's the match. Brilliant.","Finished it! Absolute scenes!"],
"rico":["Rico is on the oche, he is dangerous with the arrows.","Here comes Rico, steady hands.","Rico steps up. Let's see what he's got.","The local hero takes aim."],
}
jobs=[(root/f"guestdt_{k}{i}.pcm",V,t) for k,v in L.items() for i,t in enumerate(v)]
def make(j):
    dest,voice,text=j; dest.parent.mkdir(parents=True,exist_ok=True)
    if dest.exists() and dest.stat().st_size>1500: return 0
    body=json.dumps({"text":text,"model_id":"eleven_turbo_v2_5","voice_settings":{"stability":.35,"similarity_boost":.75,"style":.6}})
    cfg=f'header = "xi-api-key: {key}"\nheader = "Content-Type: application/json"\n'
    r=subprocess.run(["curl","-s","-m","60","-K","-","-X","POST","-d",body,"-o",str(dest),"-w","%{http_code}",f"https://api.elevenlabs.io/v1/text-to-speech/{voice}?output_format=pcm_24000"],input=cfg,capture_output=True,text=True)
    if r.stdout.strip()!="200": dest.unlink(missing_ok=True); print("FAIL",dest.name,r.stdout); return 1
    return 0
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as p: bad=sum(p.map(make,jobs))
print("clips",len(jobs),"failed",bad)
