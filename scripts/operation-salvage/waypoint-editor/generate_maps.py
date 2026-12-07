"""Generate local terrain previews and authored road CSVs from your own MapsZH.big."""
import argparse,struct,csv,json
from pathlib import Path
from PIL import Image
def decode(b):
 if b[:4]==b'CkMp':return b
 assert b[:4]==b'EAR\0' and b[8:10]==b'\x10\xfb'
 expected=struct.unpack_from('<I',b,4)[0];assert int.from_bytes(b[10:13],'big')==expected
 i=13;out=bytearray()
 while True:
  c=b[i];i+=1
  if c<128:
   a=b[i];i+=1;n=c&3;off=((c&96)<<3)+a+1;k=((c&28)>>2)+3
  elif c<192:
   a,z=b[i:i+2];i+=2;n=a>>6;off=((a&63)<<8)+z+1;k=(c&63)+4
  elif c<224:
   a,z,w=b[i:i+3];i+=3;n=c&3;off=((c&16)<<12)+(a<<8)+z+1;k=((c&12)<<6)+w+5
  else:
   n=(c&31)*4+4 if c<252 else c&3
   out.extend(b[i:i+n]);i+=n
   if c>=252:break
   continue
  out.extend(b[i:i+n]);i+=n;assert 0<off<=len(out)
  for _ in range(k):out.append(out[-off])
  assert len(out)<=expected
 assert len(out)==expected and out[:4]==b'CkMp'
 return out
def chunks(b,names,i=0):
 while i<len(b):
  k,v,n=struct.unpack_from('<IHI',b,i);i+=10
  assert k in names and i+n<=len(b)
  yield names[k],v,b[i:i+n];i+=n
 assert i==len(b)
def generate(raw,d):
 b=decode(raw);i=8;names={}
 for _ in range(struct.unpack_from('<I',b,4)[0]):
  n=b[i];i+=1;name=b[i:i+n].decode('ascii');i+=n;k=struct.unpack_from('<I',b,i)[0];i+=4;names[k]=name
 ch={name:(v,data) for name,v,data in chunks(b,names,i)}
 h=ch['HeightMapData'][1];w,ht,border,nb=struct.unpack_from('<4I',h)
 pw,ph=w-2*border,ht-2*border;print("Height dimensions",w,ht,border,nb,"boundary",struct.unpack_from("<2I",h,16))
 v,t=ch['BlendTileData'];assert v==8
 n=w*ht;assert struct.unpack_from('<I',t)[0]==n
 i=4+8*n+ht*((w+7)//8);_,_,_,count=struct.unpack_from('<4I',t,i);i+=16
 palette={'Asphalt':(75,78,80),'Dirt':(173,124,76),'Cliff':(107,100,94),'Snow':(230,235,239),'Grass':(92,130,69),'Rocks':(125,125,120),'Cobble':(192,177,149),'Crops':(182,155,46),'Sand':(204,177,118),'Water':(65,110,150)}
 colors={}
 for _ in range(count):
  first,num,_,_=struct.unpack_from('<4I',t,i);i+=16;l=struct.unpack_from('<H',t,i)[0];i+=2;name=t[i:i+l].decode();i+=l
  color=next((v for k,v in palette.items() if name.startswith(k)),(145,145,145))
  for j in range(first,first+num):colors[j]=color
 tiles=struct.unpack_from('<%dh'%n,t,4)
 im=Image.new('RGB',(pw,ph));im.putdata([colors.get(tiles[(border+y)*w+border+x],(255,0,255)) for y in range(ph-1,-1,-1) for x in range(pw)])
 d.mkdir(parents=True,exist_ok=True);im.resize((pw*8,ph*8),Image.Resampling.NEAREST).save(d/'terrain.png')
 (d/'metadata.json').write_text(json.dumps({'world_width':pw*10,'world_height':ph*10,'pixels_per_world_unit':.8},indent=2))
 objects=[]
 for name,v,o in chunks(ch['ObjectsList'][1],names):
  if name!='Object':continue
  x,y,z,angle,flags=struct.unpack_from('<4fI',o);l=struct.unpack_from('<H',o,20)[0];name=o[22:22+l].decode()
  objects.append((x,y,flags,name))
 roads=[]
 for a,b in zip(objects,objects[1:]):
  if a[2]&2 and b[2]&4 and a[3]!='TrainTrack':
   if all(0<=q[0]<=pw*10 and 0<=q[1]<=ph*10 for q in (a,b)):roads.append((a,b))
 with (d/'waypoints.csv').open('w',newline='') as f:
  writer=csv.writer(f);writer.writerow(['route','point','world_x','world_y'])
  for i,road in enumerate(roads):
   for j,q in enumerate(road):writer.writerow([i,j,round(q[0],3),round(q[1],3)])
 print(d.name,pw,ph,'authored road segments',len(roads))
def main():
 ap=argparse.ArgumentParser();ap.add_argument('archive',type=Path);ap.add_argument('output',type=Path);a=ap.parse_args()
 b=a.archive.read_bytes();assert b[:4] in (b'BIGF',b'BIG4')
 count=int.from_bytes(b[8:12],'big');i=16;entries={}
 for _ in range(count):
  off,size=struct.unpack_from('>II',b,i);i+=8;j=b.index(0,i);name=b[i:j].decode().replace('\\','/').lower();i=j+1;assert off+size<=len(b);entries[name]=(off,size)
 for key in ('MD_USA05','MD_CHI04','MD_GLA05','MD_CHI05'):
  name=f'maps/{key}/{key}.map'.lower();off,size=entries[name];generate(b[off:off+size],a.output/key)
if __name__=='__main__':main()
