"""Dart caller clips in the three croupier voices. Key from env, never printed."""
import json, os, pathlib, subprocess, concurrent.futures
key=os.environ.get("ELEVENLABS_API_KEY","")
if not key: raise SystemExit("NO_KEY")
root=pathlib.Path(__file__).resolve().parents[1]/"Saved"/"Dealer"
cast={"Ruby":"EXAVITQu4vr4xnSDxMaL","Miles":"JBFqnCBsd6RMkjVDRZzb","Kit":"N2lVS1w4EtoT3dr4eOWO"}
ones="zero one two three four five six seven eight nine ten eleven twelve thirteen fourteen fifteen sixteen seventeen eighteen nineteen".split()
tens="_ _ twenty thirty forty fifty sixty".split()
def w(n): return ones[n] if n<20 else tens[n//10]+("" if n%10==0 else " "+ones[n%10])
extra={"dt_bull":"Bullseye!","dt_outer":"Twenty five. Outer bull.","dt_miss":"No score.","dt_bust":"Bust!","dt_shot":"Game shot! Nice darts.","dt_rico":"Rico steps up to the oche.","dt_ricowin":"Game shot, Rico."}
jobs=[]
for who,v in cast.items():
    for n in range(1,61): jobs.append((root/who/f"dt_{n}.pcm",v,w(n).capitalize()+"!"))
    for k,t in extra.items(): jobs.append((root/who/f"{k}.pcm",v,t))
def make(j):
    dest,voice,text=j; dest.parent.mkdir(parents=True,exist_ok=True)
    if dest.exists() and dest.stat().st_size>1500: return 0
    body=json.dumps({"text":text,"model_id":"eleven_turbo_v2_5","voice_settings":{"stability":.4,"similarity_boost":.75,"style":.5}})
    cfg=f'header = "xi-api-key: {key}"\nheader = "Content-Type: application/json"\n'
    r=subprocess.run(["curl","-s","-m","60","-K","-","-X","POST","-d",body,"-o",str(dest),"-w","%{http_code}",f"https://api.elevenlabs.io/v1/text-to-speech/{voice}?output_format=pcm_24000"],input=cfg,capture_output=True,text=True)
    if r.stdout.strip()!="200": dest.unlink(missing_ok=True); print("FAIL",dest.name,r.stdout); return 1
    return 0
with concurrent.futures.ThreadPoolExecutor(max_workers=4) as p: bad=sum(p.map(make,jobs))
print("clips",len(jobs),"failed",bad)
