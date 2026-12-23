"""Local Mac preview only. Voices are deliberately outside Content."""
import wave,subprocess,tempfile,pathlib,concurrent.futures
root=pathlib.Path(__file__).resolve().parents[1]/'Saved'/'Dealer'
profiles=[('Ruby','Samantha',190,['Step right up! Bets down, dice coming out.','Seven out! Next shooter, step up.','Winner! Pay the line.','Right down the middle.','Easy','Hard','Craps. Line away.','Bar the twelve.','Yo eleven!','Seven! Front line winner!']),('Miles','Daniel',161,['Good evening. Place your bets, please.','Seven out. Pass the dice, please.','Point made. The line wins.','The point is','Easy','Hard','Craps. The line loses.','Twelve. The dark side pushes.','Eleven. Pass line wins.','Seven, a natural.']),('Kit','Karen',203,['Here we go! New roll, good luck!','Seven away! Who’s up next?','That’s the point! Same shooter!','Mark the','Soft','Hard','Craps! Shake it off.','Boxcars! Bar twelve.','Yo, yo, eleven!','Lucky seven! Pay the front!'])]
def render(profile):
 name,voice,rate,t=profile
 folder=root/name;folder.mkdir(parents=True,exist_ok=True)
 lines=dict(zip(['open','out','hit','lead','soft','hard','craps','bar','eleven','seven'],t))
 for key in ['lead','soft','hard']:del lines[key]
 for n in range(2,13):lines['number'+str(n)]={2:'Snake eyes!',3:'Ace deuce!',11:t[8].split('!')[0].split('.')[0]+'!',12:'Boxcars!'}.get(n,str(n))
 for n in [4,5,6,8,9,10]:
  lines['point'+str(n)]=f'{n}! Mark it, {n}.' if name=='Ruby' else f'{t[3]} {n}.'
  lines['made'+str(n)]=f'{n}! {t[2]}'
 for n in [4,6,8,10]:
  for k in ['hard','easy']:
   desc=f'{t[5 if k=="hard" else 4]} {n}.'
   lines[k+str(n)]=desc;lines[k+'made'+str(n)]=desc+' '+t[2];lines[k+'point'+str(n)]=desc+' Mark the point.'
 for n in [2,3]:lines['craps'+str(n)]=lines['number'+str(n)]+' '+t[6]
 with tempfile.TemporaryDirectory() as d:
  for key,line in lines.items():
   dest=folder/(key+'.pcm');file=d+'/'+key+'.wav'
   subprocess.run(['say','-v',voice,'-r',str(rate),'--file-format=WAVE','--data-format=LEI16@24000','-o',file,line],check=True)
   with wave.open(file) as w:
    assert (w.getnchannels(),w.getframerate(),w.getsampwidth())==(1,24000,2)
    dest.write_bytes(w.readframes(w.getnframes()))
 print(name,len(lines),flush=True)
with concurrent.futures.ThreadPoolExecutor(max_workers=3) as pool:list(pool.map(render,profiles))
