# Operation Salvage waypoint editor

Python 3 with tkinter and Pillow (pip install Pillow). Generate local previews from a legally installed game's MapsZH.big:

    python generate_maps.py "C:\path\to\MapsZH.big" "C:\path\to\WaypointMaps"
    python editor.py "C:\path\to\WaypointMaps\MD_USA05"

Supported maps: MD_USA05, MD_CHI04, MD_GLA05, MD_CHI05. The generator uses the full interior heightmap dimensions excluding the border, north up, 0.8 image pixels per world unit. Terrain colors represent base texture classes, not a rendered game screenshot. Magenta means an unmapped tile ID. Generated map images and extracted assets are local only.

Initial CSVs contain authored road object pairs, not the runtime-filtered patrol routes. TrainTrack is excluded. Exact shared coordinates are editable together; nearby but unequal endpoints may need manual joins. Iron Gorge's custom farm network can be loaded as edited.csv instead.

Drag points; double-click a line to insert; Delete removes selected point including shared junctions; Shift-click extends an unshared endpoint; Ctrl-click another point joins; Ctrl+Z undoes; mouse wheel zooms; right drag pans. Save as edited.csv to reopen automatically. The editor does not modify game code. Review connectivity, map bounds and runtime passability before importing coordinates. Other maps do not yet have a custom route import in the engine.

Do not commit generated terrain images or proprietary map archives.
