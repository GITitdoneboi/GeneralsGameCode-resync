import tkinter as tk
from tkinter import filedialog,messagebox
from PIL import Image,ImageTk
from pathlib import Path
import csv,math,json,argparse
from collections import defaultdict
ap=argparse.ArgumentParser();ap.add_argument('map_directory',type=Path);p=ap.parse_args().map_directory
meta=json.loads((p/'metadata.json').read_text());W=meta['world_width'];H=meta['world_height'];P=meta['pixels_per_world_unit']
routes=defaultdict(list)
for r in csv.DictReader((p/'edited.csv' if (p/'edited.csv').exists() else p/'waypoints.csv').open()):
 routes[int(r['route'])].append((float(r['world_x']),float(r['world_y'])))
im=Image.open(p/'terrain.png').convert('RGB')
root=tk.Tk();root.title(p.name+' Waypoint Editor');root.geometry('1200x900')
bar=tk.Frame(root);bar.pack(fill='x')
status=tk.StringVar(value='Drag empty space to select multiple | Drag points | Double-click line to insert | Delete selected | Shift-click to extend | Ctrl-click another point to join')
tk.Label(root,textvariable=status,anchor='w').pack(side='bottom',fill='x')
c=tk.Canvas(root,bg='#202020',highlightthickness=0);c.pack(fill='both',expand=True)
scale=.24; ox=10;oy=10; selected=None;active=None;history=[];photo=None;multi=set();marquee=None;drag_origin=None
def screen(pt):return ox+pt[0]*P*scale,oy+(H-pt[1])*P*scale
def world(x,y):return (round(max(0,min(W,(x-ox)/(P*scale))),1),round(max(0,min(H,H-(y-oy)/(P*scale))),1))
def draw(background=True):
 global photo
 if background:
  c.delete('all')
  # Render only visible map region to keep zoom responsive.
  x0=max(0,int(-ox/scale));y0=max(0,int(-oy/scale))
  x1=min(im.width,math.ceil((c.winfo_width()-ox)/scale));y1=min(im.height,math.ceil((c.winfo_height()-oy)/scale))
  if x1>x0 and y1>y0:
   tile=im.crop((x0,y0,x1,y1)).resize((max(1,round((x1-x0)*scale)),max(1,round((y1-y0)*scale))),Image.Resampling.NEAREST)
   photo=ImageTk.PhotoImage(tile);c.create_image(ox+x0*scale,oy+y0*scale,image=photo,anchor='nw')
 else:c.delete('route')
 for pts in routes.values():
  coords=[v for pt in pts for v in screen(pt)]
  if len(coords)>=4:c.create_line(*coords,fill='black',width=5,tags='route');c.create_line(*coords,fill='cyan',width=2,tags='route')
 for pt in set(pt for pts in routes.values() for pt in pts):
  x,y=screen(pt);c.create_oval(x-4,y-4,x+4,y+4,fill='yellow' if pt==active or pt in multi else 'white',outline='black',tags='route')
def press(e):
 global selected,active,multi,marquee,drag_origin
 pts=set(pt for pts in routes.values() for pt in pts)
 pt=min(pts,key=lambda pt:math.dist(screen(pt),(e.x,e.y))) if pts else None
 if pt is not None and math.dist(screen(pt),(e.x,e.y))<=12:
  if pt not in multi:multi={pt}
  active=pt;selected=[(k,i,q) for k,v in routes.items() for i,q in enumerate(v) if q in multi]
  drag_origin=(e.x,e.y);snapshot();draw(False)
 else:
  selected=None;active=None;multi=set();marquee=(e.x,e.y);draw(False)
def drag(e):
 global active,multi
 if marquee is not None:
  c.delete('marquee');c.create_rectangle(*marquee,e.x,e.y,outline='yellow',dash=(4,3),tags='marquee');return
 if selected:
  dx=(e.x-drag_origin[0])/(P*scale);dy=-(e.y-drag_origin[1])/(P*scale)
  dx=max(-min(q[0] for _,_,q in selected),min(W-max(q[0] for _,_,q in selected),dx))
  dy=max(-min(q[1] for _,_,q in selected),min(H-max(q[1] for _,_,q in selected),dy))
  multi=set()
  for k,i,q in selected:
   pt=(round(q[0]+dx,3),round(q[1]+dy,3));routes[k][i]=pt;multi.add(pt)
  active=next(iter(multi)) if len(multi)==1 else None
  status.set(f'Moving {len(multi)} waypoints');draw(False)
def release(e):
 global selected,active,multi,marquee
 if marquee is not None:
  x0,x1=sorted((marquee[0],e.x));y0,y1=sorted((marquee[1],e.y))
  multi={q for v in routes.values() for q in v if x0<=screen(q)[0]<=x1 and y0<=screen(q)[1]<=y1}
  active=next(iter(multi)) if len(multi)==1 else None
  marquee=None;c.delete('marquee');draw(False);status.set(f'{len(multi)} waypoints selected. Drag to move or Delete to remove.')
 selected=None
def zoom(e):
 global scale,ox,oy
 old=scale;scale=max(.08,min(4,scale*(1.2 if e.delta>0 else 1/1.2)))
 ox=e.x-(e.x-ox)*scale/old;oy=e.y-(e.y-oy)*scale/old;draw()
pan=None
def panstart(e):
 global pan
 pan=(e.x,e.y,ox,oy)
def panmove(e):
 global ox,oy
 if pan:ox=pan[2]+e.x-pan[0];oy=pan[3]+e.y-pan[1];draw()
def undo():
 global active,multi,selected;active=None;multi=set();selected=None
 if history:routes.clear();routes.update(history.pop());draw(False)
def snapshot():
 history.append({k:v.copy() for k,v in routes.items()})
def insert_point(e):
 global active,selected
 best=None
 for k,pts in routes.items():
  for i,(a,b) in enumerate(zip(pts,pts[1:])):
   x,y=screen(a);u,v=screen(b);dx=u-x;dy=v-y
   t=max(0,min(1,((e.x-x)*dx+(e.y-y)*dy)/max(1e-9,dx*dx+dy*dy)))
   dist=math.hypot(e.x-x-t*dx,e.y-y-t*dy)
   if best is None or dist<best[0]:best=(dist,k,i,t)
 if best and best[0]<=15 and .01<best[3]<.99:
  _,k,i,t=best;a,b=routes[k][i:i+2]
  active=tuple(round(a[j]+t*(b[j]-a[j]),1) for j in (0,1))
  snapshot();routes[k].insert(i+1,active);selected=None;draw(False)
  status.set('Point inserted; drag yellow point to adjust.')
 return 'break'
def delete_point(e=None):
 global active,selected,multi
 targets=multi or ({active} if active is not None else set())
 if not targets:return
 snapshot()
 graph=defaultdict(set)
 for v in routes.values():
  for a,b in zip(v,v[1:]):
   if a!=b:graph[a].add(b);graph[b].add(a)
 remaining=set(targets);bridges=[]
 while remaining:
  seed=remaining.pop();stack=[seed];boundary=set()
  while stack:
   for q in graph[stack.pop()]:
    if q in remaining:remaining.remove(q);stack.append(q)
    elif q not in targets:boundary.add(q)
  # Connect surviving neighbours with a minimum-length spanning tree.
  if boundary:
   linked={min(boundary)};pending=boundary-linked
   while pending:
    a,b=min(((a,b) for a in linked for b in pending),key=lambda pair:(math.dist(*pair),pair))
    bridges.append((a,b));linked.add(b);pending.remove(b)
 for k in list(routes):
  routes[k]=[q for q in routes[k] if q not in targets]
  if len(routes[k])<2:del routes[k]
 edges={frozenset((a,b)) for v in routes.values() for a,b in zip(v,v[1:])}
 for a,b in bridges:
  edge=frozenset((a,b))
  if edge not in edges:routes[max(routes,default=-1)+1]=[a,b];edges.add(edge)
 active=None;selected=None;multi=set();draw(False)
 status.set('Selected points deleted; surviving neighbours reconnected. Ctrl+Z to undo.')
def extend_point(e):
 global active,selected
 if active is None:return 'break'
 refs=[(k,i) for k,v in routes.items() for i,q in enumerate(v) if q==active]
 if len(refs)!=1 or refs[0][1] not in (0,len(routes[refs[0][0]])-1):
  status.set('Select an unshared endpoint first.');return 'break'
 snapshot();k,i=refs[0];pt=world(e.x,e.y)
 routes[k].insert(0 if i==0 else len(routes[k]),pt);active=pt;selected=None;draw(False)
 return 'break'
def join_point(e):
 global active,selected,multi
 multi=set()
 if active is None:return 'break'
 pts=set(q for v in routes.values() for q in v)
 if not pts:return 'break'
 target=min(pts,key=lambda q:math.dist(screen(q),(e.x,e.y)))
 if target==active or math.dist(screen(target),(e.x,e.y))>15:
  status.set('Ctrl-click a different waypoint to join.');return 'break'
 if any((a==active and b==target) or (b==active and a==target) for v in routes.values() for a,b in zip(v,v[1:])):
  status.set('These points are already directly connected.');return 'break'
 snapshot();routes[max(routes,default=-1)+1]=[active,target]
 active=target;selected=None;draw(False);status.set('Routes joined. Ctrl+Z to undo.')
 return 'break'
def save():
 name=filedialog.asksaveasfilename(initialdir=p,initialfile='edited.csv',defaultextension='.csv',filetypes=[('Waypoint CSV','*.csv')])
 if not name:return
 with open(name,'w',newline='') as f:
  w=csv.writer(f);w.writerow(['route','point','world_x','world_y'])
  for k,pts in routes.items():
   for i,pt in enumerate(pts):w.writerow([k,i,*pt])
 status.set('Saved '+name)
def fit():
 global scale,ox,oy
 scale=min(c.winfo_width()/im.width,c.winfo_height()/im.height)*.97;ox=(c.winfo_width()-im.width*scale)/2;oy=(c.winfo_height()-im.height*scale)/2;draw()
for label,fn in [('Save edited CSV',save),('Undo',undo),('Fit map',fit)]:tk.Button(bar,text=label,command=fn).pack(side='left',padx=5,pady=5)
c.bind('<Button-1>',press);c.bind('<B1-Motion>',drag);c.bind('<ButtonRelease-1>',release)
c.bind('<Control-Button-1>',join_point);c.bind('<Double-Button-1>',insert_point);c.bind('<Shift-Button-1>',extend_point);root.bind('<Delete>',delete_point)
c.bind('<MouseWheel>',zoom);c.bind('<Button-3>',panstart);c.bind('<B3-Motion>',panmove)
root.bind('<Control-z>',lambda e:undo());root.bind('<Control-s>',lambda e:save())
root.after(200,fit);root.mainloop()
