"""Optional local Mac audition voice. Store only in ignored Saved directory."""
import subprocess,tempfile,wave,pathlib
out=pathlib.Path(__file__).resolve().parents[1]/'Saved'/'Dealer';out.mkdir(parents=True,exist_ok=True)
lines={'out':'Seven out! Line away.','hit':'Winner! Pay the line.','natural':'Front line winner!','craps':'Craps. Line away.','open':'Place your bets. Coming out!','bar':'Twelve. Bar the twelve.'}
for n in (4,5,6,8,9,10):lines['point'+str(n)]=f'{n} is the point.'
for n in range(2,13):lines['number'+str(n)]={7:'Seven!',11:'Yo eleven!',2:'Snake eyes!',12:'Box cars!'}.get(n,str(n))
with tempfile.TemporaryDirectory() as d:
 for key,line in lines.items():
  file=d+'/call.wav';subprocess.run(['say','-r','188','--file-format=WAVE','--data-format=LEI16@24000','-o',file,line],check=True)
  with wave.open(file) as w:
   assert (w.getnchannels(),w.getframerate(),w.getsampwidth())==(1,24000,2)
   (out/(key+'.pcm')).write_bytes(w.readframes(w.getnframes()))
print('Local dealer calls:',len(list(out.glob('*.pcm'))))
