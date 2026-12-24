"""Generate dealer calls through ElevenLabs. The key is injected by the gateway and is never printed."""
import json, os, pathlib, ssl, sys, urllib.request
key = os.environ.get("ELEVENLABS_API_KEY", "")
if not key:
    print("NO_KEY")
    sys.exit(2)
root = pathlib.Path(__file__).resolve().parents[1] / "Saved" / "Dealer"
# Voices this account actually owns. Ruby, Miles and Kit stay distinct.
cast = {
    "Ruby": "EXAVITQu4vr4xnSDxMaL",
    "Miles": "JBFqnCBsd6RMkjVDRZzb",
    "Kit": "N2lVS1w4EtoT3dr4eOWO",
}
scripts = {
    "Ruby": ["Step right up. Bets down, dice coming out.", "Seven out. Next shooter, step up.", "Winner. Pay the line.", "Mark", "Easy", "Hard", "Craps. Line away.", "Bar the twelve.", "Yo eleven.", "Seven. Front line winner."],
    "Miles": ["Good evening. Place your bets, please.", "Seven out. Pass the dice, please.", "Point made. The line wins.", "The point is", "Easy", "Hard", "Craps. The line loses.", "Twelve. The dark side pushes.", "Eleven. Pass line wins.", "Seven, a natural."],
    "Kit": ["Here we go. New roll, good luck.", "Seven away. Who is up next?", "That is the point. Same shooter.", "Mark the", "Soft", "Hard", "Craps. Shake it off.", "Boxcars. Bar twelve.", "Yo, eleven.", "Lucky seven. Pay the front."],
}
def call(url, payload=None):
    data = None if payload is None else json.dumps(payload).encode()
    req = urllib.request.Request(url, data=data, method="GET" if data is None else "POST")
    req.add_header("xi-api-key", key)
    if data:
        req.add_header("Content-Type", "application/json")
        req.add_header("Accept", "audio/pcm")
    ca = os.environ.get("SSL_CERT_FILE") or os.environ.get("REQUESTS_CA_BUNDLE")
    ctx = ssl.create_default_context(cafile=ca) if ca else ssl.create_default_context()
    try:
        with urllib.request.urlopen(req, timeout=90, context=ctx) as res:
            return res.status, res.read()
    except urllib.error.HTTPError as exc:
        return exc.code, exc.read()[:180]
status, body = call("https://api.elevenlabs.io/v1/user")
print("account", status, "bytes", len(body))
if status != 200:
    print("account_failed")
    sys.exit(3)
def pack(name):
    t = scripts[name]
    lines = {"open": t[0], "out": t[1], "hit": t[2], "craps": t[6], "bar": t[7], "eleven": t[8], "seven": t[9]}
    for n in range(2, 13):
        lines[f"number{n}"] = {2: "Snake eyes.", 3: "Ace deuce.", 11: t[8], 12: "Boxcars.", 7: t[9]}.get(n, str(n))
    for n in (4, 5, 6, 8, 9, 10):
        lines[f"point{n}"] = f"{t[3]} {n}."
        lines[f"made{n}"] = f"{n}. {t[2]}"
    for n in (4, 6, 8, 10):
        for kind in ("hard", "easy"):
            desc = f"{t[5 if kind == 'hard' else 4]} {n}."
            lines[kind + str(n)] = desc
            lines[kind + "made" + str(n)] = desc + " " + t[2]
            lines[kind + "point" + str(n)] = desc + " Mark the point."
    for n in (2, 3):
        lines[f"craps{n}"] = lines[f"number{n}"] + " " + t[6]
    return lines
made = 0
for name, voice in cast.items():
    folder = root / name
    folder.mkdir(parents=True, exist_ok=True)
    for stem, text in pack(name).items():
        dest = folder / f"{stem}.pcm"
        code, audio = call(
            f"https://api.elevenlabs.io/v1/text-to-speech/{voice}?output_format=pcm_24000",
            {"text": text, "model_id": "eleven_turbo_v2_5"},
        )
        if code != 200 or len(audio) < 1000:
            print("clip_failed", name, stem, code, audio[:160])
            sys.exit(4)
        dest.write_bytes(audio)
        made += 1
        if made % 12 == 0:
            print("progress", name, made, flush=True)
print("clips", made)
