"""Render original mono PCM effects at 24 kHz. No samples or network services."""
from math import pi,sin,exp,tanh
from random import Random
from array import array
from pathlib import Path
r=Random(798); rate=24000
root=Path(__file__).resolve().parents[1]/'Content'/'PitAudio'
root.mkdir(exist_ok=True,parents=True)
def start(seconds):
 global buf
 buf=[0.]*int(seconds*rate)
def note(t,hz,a,decay,noise=0):
 first=int(rate*t)
 for j in range(min(len(buf)-first,int(rate*decay*7))):
  x=j/rate
  buf[first+j]+=a*min(1,j/9)*exp(-x/decay)*(sin(2*pi*x*hz)+noise*r.uniform(-1,1))
def save(name):
 data=array('h',(round(28500*tanh(x)*min(1,i/100,(len(buf)-i)/300)) for i,x in enumerate(buf)))
 (root/(name+'.pcm')).write_bytes(data.tobytes())
def chip(t,gain):
 p=r.uniform(.92,1.08)
 for f,a,d in [(760,.22,.011),(2240,.55,.018),(3520,.34,.025),(5510,.15,.013)]:note(t,p*f,a*gain,d,.24)
start(.3);chip(0,1);chip(.048,.45);save('chip')
start(.78)
for j in range(10):chip(.053*j+r.uniform(0,.02),.57)
save('pay')
for k in range(3):
 start(1.15)
 for j,t in enumerate([.18,.37,.56,.68,.75,.86,.94]):
  for offset in [0,r.uniform(.014,.041)]:
   g=.85-j*.081; note(t+offset,r.randint(245,430),g,.019,.75);note(t+offset,r.randint(1700,3100),g*.55,.009,.6)
 note(.69,153,.6,.046,.22);save('roll'+str(k))
for k in range(3):
 start(10)
 for j in range(90):
  t=r.uniform(.1,9.5); f=r.randint(95,227)
  for h in range(1,5):note(t,f*h,.027/h,.122,.8)
 for j in range(25):chip(r.uniform(.2,9.6),.053)
 for j,f in enumerate([659,988,1318,1175]):note(1.7+k*.7+j*.155,f,.048,.27)
 for j in range(3):note(6.5+j*.2,880*(1.5 if j==2 else 1),.022,.32)
 save('room'+str(k))
