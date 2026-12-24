"""Local audition only: render guest chatter into ignored Saved, not Content."""
import pathlib, subprocess, tempfile, wave
root=pathlib.Path(__file__).resolve().parents[1]/'Saved'/'Guests'
root.mkdir(parents=True,exist_ok=True)
profiles=[('Daniel',183,'Here we go.','One more.','Good roll!'),('Samantha',177,'All right.','Same bet.','There we go!'),('Rishi',165,'Count me in.','Right here.','Nice!'),('Karen',194,'Feeling lucky.','Let’s go.','Love it!')]
with tempfile.TemporaryDirectory() as folder:
 for i,(voice,rate,*lines) in enumerate(profiles):
  for j,line in enumerate(lines):
   path=folder+f'/{i}_{j}.wav'
   subprocess.run(['say','-v',voice,'-r',str(rate),'--file-format=WAVE','--data-format=LEI16@24000','-o',path,line],check=True)
   with wave.open(path) as f:
    assert f.getnchannels()==1 and f.getnframes()>1000
    (root/f'guest{i}_{j}.pcm').write_bytes(f.readframes(f.getnframes()))
print('Rendered 12 player lines')
