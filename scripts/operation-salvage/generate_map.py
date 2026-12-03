"""Generate the original Operation: Salvage level from its own layout.

Uses the engine's documented CkMp chunks and names of installed terrain/unit
templates, not a retail map or copied asset. No third-party Python packages.
"""
from __future__ import annotations

import argparse
import hashlib
import math
import struct
from pathlib import Path

W, H, BORDER = 177, 217, 8
PW, PH = W - 2 * BORDER, H - 2 * BORDER
STARTS = ((280, 260), (800, 200), (1320, 260), (800, 1740))
SALVAGE = (
    ("west_dozer", "AmericaVehicleDozer", 365, 340),
    ("east_dozer", "ChinaVehicleDozer", 1235, 340),
    ("central_worker", "GLAInfantryWorker", 800, 420),
    ("west_transport", "AmericaVehicleHumvee", 480, 495),
    ("east_tank", "ChinaTankBattleMaster", 1140, 490),
    ("depot_tank", "AmericaTankCrusader", 800, 1050),
)
SCOUTS = (
    ("west_1", "AmericaInfantryRanger", 400, 1260),
    ("west_2", "AmericaInfantryRanger", 425, 1275),
    ("east_1", "AmericaInfantryRanger", 1200, 1260),
    ("east_2", "AmericaInfantryRanger", 1175, 1275),
    ("road_1", "AmericaVehicleHumvee", 800, 1390),
)
GUARDS = (
    ("west_1", "AmericaInfantryRanger", 520, 820),
    ("west_2", "AmericaInfantryRanger", 555, 850),
    ("east_1", "AmericaInfantryRanger", 1080, 820),
    ("east_2", "AmericaInfantryRanger", 1045, 850),
    ("depot_1", "AmericaInfantryRanger", 750, 1100),
    ("depot_2", "AmericaInfantryRanger", 850, 1100),
    ("hq_1", "AmericaVehicleHumvee", 650, 1600),
    ("hq_2", "AmericaTankCrusader", 950, 1600),
)
WAYPOINTS = {
    "salvage_base": (800, 600),
    "salvage_scout_west_0": (400, 1260),
    "salvage_scout_west_1": (515, 910),
    "salvage_scout_west_2": (475, 555),
    "salvage_scout_east_0": (1200, 1260),
    "salvage_scout_east_1": (1085, 910),
    "salvage_scout_east_2": (1125, 555),
    "salvage_scout_road_0": (800, 1390),
    "salvage_scout_road_1": (800, 1040),
    "salvage_scout_road_2": (800, 720),
    "salvage_enemy_hq": (800, 1740),
    "salvage_enemy_power": (600, 1750),
    "salvage_enemy_barracks": (590, 1850),
    "salvage_enemy_supply": (1030, 1740),
    "salvage_enemy_factory": (800, 1570),
}

def integers(*n): return struct.pack("<" + "i" * len(n), *n)
def short(n): return struct.pack("<H", n)
def ascii_string(s):
    b = s.encode("ascii")
    return short(len(b)) + b

class Map:
    def __init__(self): self.ids = {}
    def name_id(self, name):
        if name not in self.ids: self.ids[name] = len(self.ids) + 1
        return self.ids[name]
    def dictionary(self, values):
        out = bytearray(short(len(values)))
        for name, val in values.items():
            if isinstance(val, bool): typ, b = 0, bytes((int(val),))
            elif isinstance(val, int): typ, b = 1, integers(val)
            elif isinstance(val, float): typ, b = 2, struct.pack("<f", val)
            else: typ, b = 3, ascii_string(val)
            out += integers((self.name_id(name) << 8) | typ) + b
        return bytes(out)
    def chunk(self, name, version, data):
        return struct.pack("<IHI", self.name_id(name), version, len(data)) + data
    def encode(self, chunks):
        data = b"".join(chunks)
        names = b"".join(bytes((len(s),)) + s.encode("ascii") + integers(i)
                         for s, i in reversed(tuple(self.ids.items())))
        return b"CkMp" + integers(len(self.ids)) + names + data
    def obj(self, template, x, y, props, angle=0.0):
        assert 0 < x < PW*10 and 0 < y < PH*10
        return self.chunk("Object", 3, struct.pack("<4fi", x, y, 0., angle, 0)
                          + ascii_string(template) + self.dictionary(props))

def ground(x, y):
    # Two ridgelines, interrupted by navigable approach corridors, plus edge hills.
    # Coordinates are in world units. Keep the staging area and road valley low.
    ridges = (
        (95, 790, 135, 420, 105), (1515, 790, 135, 420, 105),
        (305, 1080, 155, 195, 80), (1305, 1080, 155, 195, 80),
        (640, 900, 75, 150, 78), (960, 900, 75, 150, 78),
        (440, 1510, 160, 210, 65), (1160, 1510, 160, 210, 65),
        (800, 1960, 400, 100, 70),
    )
    z = 32 + 2.2 * math.sin(x / 107) * math.cos(y / 97)
    for cx, cy, sx, sy, amp in ridges:
        z += amp * math.exp(-((x-cx)/sx)**2 - ((y-cy)/sy)**2)
    for cx, cy, core, edge in ((800, 600, 0, 230), (800, 1740, 280, 150)):
        t = min(1., max(0., (math.hypot(x-cx, y-cy)-core)/edge))
        blend = t*t*(3-2*t)
        z = 32 + (z-32)*blend
    return min(220, max(18, round(z)))

def texture(x, y, h):
    # Existing installed terrain types are referenced by name, not bundled.
    if (abs(x-800) < 50 and 450 < y < 1790) or (abs(y-1050)<50 and 470<x<1130):
        return 104, 2 # concrete
    if h > 58: return 4, 10 # rocky ridge
    return 0, 2 # sand

def generate(solo=False):
    m = Map()
    heights = bytearray()
    tiles = bytearray()
    for iy in range(H):
        for ix in range(W):
            x,y=(ix-BORDER)*10,(iy-BORDER)*10
            h=ground(x,y); heights.append(h)
            first,width=texture(x,y,h)
            index=4*(first + (ix//2)%width + width*((iy//2)%width)) + 2*(iy%2)+(ix%2)
            tiles += short(index)
    size=W*H
    chunks=[m.chunk("HeightMapData",4,integers(W,H,BORDER,1,PW,PH,size)+heights)]
    cls=b"".join(integers(first,width*width,width,0)+ascii_string(n)
                 for first,width,n in ((0,2,"GreeceSand01"),(4,10,"Cobble04"),(104,2,"ConcreteType7")))
    blend=integers(size)+tiles+bytes(size*6)+bytes(((W+7)//8)*H)+integers(108,1,1,3)+cls+integers(0,0)
    chunks.append(m.chunk("BlendTileData",8,blend))
    chunks.append(m.chunk("WorldInfo",1,m.dictionary({"mapName":"MAP:OperationSalvage","weather":0})))
    # Only neutral and civilian are authored here; network slots add their own teams.
    neutral=m.dictionary({"playerName":"","playerFaction":"","playerIsHuman":False})
    civ=m.dictionary({"playerName":"PlyrCivilian","playerFaction":"FactionCivilian","playerIsHuman":False})
    team=m.dictionary({"teamName":"team","teamOwner":"","teamIsSingleton":True})
    civteam=m.dictionary({"teamName":"teamPlyrCivilian","teamOwner":"PlyrCivilian","teamIsSingleton":True})
    if solo:
        commander=m.dictionary({"playerName":"SalvageCommander","playerFaction":"FactionAmerica",
                                "playerIsHuman":True,"playerEnemies":"SalvageEnemy"})
        enemy=m.dictionary({"playerName":"SalvageEnemy","playerFaction":"FactionAmerica",
                            "playerIsHuman":False,"playerEnemies":"SalvageCommander","playerStartMoney":8000})
        commanderteam=m.dictionary({"teamName":"teamSalvageCommander","teamOwner":"SalvageCommander","teamIsSingleton":True})
        enemyteam=m.dictionary({"teamName":"teamSalvageEnemy","teamOwner":"SalvageEnemy","teamIsSingleton":True})
        chunks.append(m.chunk("SidesList",3,integers(4)+neutral+integers(0)+civ+integers(0)+commander+integers(0)+enemy+integers(0)+integers(4)+team+civteam+commanderteam+enemyteam))
    else:
        chunks.append(m.chunk("SidesList",3,integers(2)+neutral+integers(0)+civ+integers(0)+integers(2)+team+civteam))
    objs=[]
    points={f"Player_{i+1}_Start":pos for i,pos in enumerate(STARTS)}
    points.update({f"Player_{i+1}_Rally":(x,y-65) for i,(x,y) in enumerate(STARTS)})
    points.update(WAYPOINTS)
    points.update({"salvage_guard_home_"+name:(x,y) for name,_template,x,y in GUARDS})
    if solo: points["InitialCameraPosition"]=STARTS[0]
    for i,(n,(x,y)) in enumerate(points.items(),1):
        objs.append(m.obj("Waypoint",x,y,{"waypointID":i,"waypointName":n}))
    for name,template,x,y in SALVAGE:
        objs.append(m.obj(template,x,y,{"objectName":"salvage_capture_"+name,"originalOwner":"team"}))
    if solo:
        for template,(x,y) in zip(("AmericaInfantryColonelBurton","ChinaInfantryBlackLotus","Demo_GLAInfantryJarmenKell"),STARTS[:3]):
            objs.append(m.obj(template,x,y,{"objectName":"salvage_hero_"+template,"originalOwner":"teamSalvageCommander"}))
        objs.append(m.obj("AmericaCommandCenter",*STARTS[3],{"objectName":"salvage_enemy_hq","originalOwner":"teamSalvageEnemy"}))
        objs.append(m.obj("AmericaVehicleDozer",700,1660,{"objectName":"salvage_enemy_dozer","originalOwner":"teamSalvageEnemy"}))
    objs.append(m.obj("SupplyDock",1270,1810,{"objectName":"salvage_enemy_supply_dock","originalOwner":"team"}))
    enemy_owner="teamSalvageEnemy" if solo else "teamplayer3"
    for prefix,units in (("salvage_scout_",SCOUTS),("salvage_guard_",GUARDS)):
        for name,template,x,y in units:
            objs.append(m.obj(template,x,y,{"objectName":prefix+name,"originalOwner":enemy_owner}))
    chunks.append(m.chunk("ObjectsList",3,b"".join(objs)))
    chunks.append(m.chunk("PolygonTriggers",4,integers(0)))
    return m.encode(chunks)

def main():
    p=argparse.ArgumentParser()
    p.add_argument("output",type=Path,help="Operation Salvage map directory")
    p.add_argument("--solo",action="store_true",help="Single commander controls all three heroes in isolated playtest")
    args=p.parse_args()
    args.output.mkdir(parents=True,exist_ok=True)
    blob=generate(args.solo)
    dest=args.output/("operation_salvage_test.map" if args.solo else "operation_salvage.map")
    dest.write_bytes(blob)
    (args.output/"map.str").write_text('MAP:OperationSalvage\n"Operation: Salvage"\nEND\n',encoding="ascii")
    print(f"{dest}: {len(blob)} bytes; SHA256 {hashlib.sha256(blob).hexdigest()}")

if __name__=="__main__": main()
