"""Generate casino and sports-bar ambience with ElevenLabs sound effects. Key comes from the gateway env."""
import array, json, os, pathlib, ssl, sys, urllib.request
key=os.environ.get("ELEVENLABS_API_KEY","")
if not key: print("NO_KEY"); sys.exit(2)
root=pathlib.Path(__file__).resolve().parents[1]/"Saved"/"Ambience"; root.mkdir(parents=True,exist_ok=True)
sounds={
 "floor":("Busy Las Vegas casino floor ambience, distant crowd murmur, slot machine chimes and coin payouts, croupier voices far away, no music",22),
 "craps":("Excited crowd cheering around a craps table, dice hitting felt, chips clattering, a roar when the shooter wins",15),
 "slots":("Row of slot machines playing jackpot jingles and electronic bell sounds in a casino, coins dropping into trays",20),
 "bar":("Lively sports bar ambience, crowd chatter, glasses clinking, bar stools, muffled TV commentary in the background",22),
 "bargoal":("Sports bar crowd erupting into a loud cheer and groan as the home team scores, glasses, shouting",8),
 "poker":("Quiet card room ambience, poker chips being shuffled and stacked, cards dealt, low murmuring, ice in a glass",20),
 "lounge":("Casino lounge ambience with soft jazz piano far away, ice in glasses, quiet conversation",22),
}
ca=os.environ.get("SSL_CERT_FILE") or os.environ.get("REQUESTS_CA_BUNDLE")
ctx=ssl.create_default_context(cafile=ca) if ca else ssl.create_default_context()
for name,(text,secs) in sounds.items():
    dest=root/(name+".pcm")
    if dest.exists() and dest.stat().st_size>10000: continue
    req=urllib.request.Request("https://api.elevenlabs.io/v1/sound-generation?output_format=pcm_24000",
        data=json.dumps({"text":text,"duration_seconds":secs,"prompt_influence":.55}).encode(),method="POST")
    req.add_header("xi-api-key",key);req.add_header("Content-Type","application/json")
    try:
        with urllib.request.urlopen(req,timeout=120,context=ctx) as r: audio=r.read()
    except urllib.error.HTTPError as e: print("failed",name,e.code,e.read()[:160]);sys.exit(3)
    a=array.array("h",audio)   # interleaved stereo from the API; the game plays mono
    audio=array.array("h",((a[i]+a[i+1])//2 for i in range(0,len(a)-1,2))).tobytes()
    dest.write_bytes(audio);print("made",name,len(audio),flush=True)
print("done")
