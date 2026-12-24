# Run from repository root after downloading the CC0 MakeHuman base.obj to build/human.obj
# https://github.com/makehumancommunity/makehuman/blob/master/makehuman/data/3dobjs/base.obj
v=[None]; faces=[]; group=''
for l in open('build/human.obj'):
 if l.startswith('v '):v.append(tuple(float(x)*10 for x in l.split()[1:]))
 if l.startswith('g '):group=l.split()[1]
 if group=='body' and l.startswith('f '):
  a=[int(x.split('/')[0]) for x in l.split()[1:]]
  if min(v[i][1] for i in a)>55 and max(abs(v[i][0]) for i in a)<9:
   faces.extend((a[0],a[j],a[j+1]) for j in range(1,len(a)-1))
ids={i:k for k,i in enumerate(sorted(set(i for f in faces for i in f)))}
with open('unreal/Game/Source/MadCraps/GuestHead.inl','w') as o:
 print('// Adapted from CC0 MakeHuman base.obj (2020). See Tools/guest_head.py\nstatic constexpr short HeadPoints[][3]={',file=o)
 for i in ids:
  x,z,y=v[i];print('{%d,%d,%d},'%(round(x*100),round(-y*100),round((z-59)*100)),file=o)
 print('};\nstatic constexpr uint16 HeadFaces[][3]={',file=o)
 for f in faces:print('{%d,%d,%d},'%tuple(ids[i] for i in f),file=o)
 print('};',file=o)
print(len(ids),len(faces))
