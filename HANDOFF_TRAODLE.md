# Handoff from TRAODLE to TRAODLI

Technical notes written at the end of a long TRAODLE work session (October 2026) to start the importer work in a new
session. TRAODLE = Level **Exporter** (`D:\AoD\C++\VISUAL C++\TRAODLE`), TRAODLI = Level **Importer** (this repo).
A human-readable Italian overview of the level formats, with diagrams, is in
`TRAODLE/Docs/Struttura_livelli_AoD.docx`.

## 1. Where the knowledge is

| What | Where (in TRAODLE) |
|---|---|
| Binary layouts, field meaning, verification status (`[OK]` all files, `[SRC]` original sources, `[LOG]` WorldEdit logs, `[?]`, `[GARBAGE]`) | `TRAODLE/TRAOD/<FMT>/<FMT>_Struct.h` |
| Export flow, Maya/FBX conventions, testing tips | `CLAUDE.md` |
| Original tool sources cited by `[SRC]` | `TRAODLE/TRAOD/Reference/Tools/`: AnimLib (CAL/CHR runtime), AnimEdit (CAL/TMT/TMS writer), **Exporter** (the Maya plug-in that fed WorldEdit: rooms, materials, collisions, skin meshes, animations), **Libs/ExportPC** (PC geometry/texture export: strips, vertex cache, DXT), GMX Masher, ScriptProducer (SCX writer, `ScriptCompile.cpp`, `gmx.cpp`), **Libs/SmallC** (AMX runtime `amx.c/amx.h`: opcodes, header, natives), CollisionProducer, Db2Game, AWDMasher, Vegas EDL Parser, `map_msg.h`, worldedit/Sys (`effects.fsc`, `collision.csc`) |
| WorldEdit (original level editor, 2003, VC6 + MFC + OpenGL, **no sources**) | `TRAODLE/TRAOD/Reference/Tools/worldedit/Bin/` (`WorldEdit.exe`, `WorldEdit.chm` help), `worldedit/Docs/`, `Tools/Map Messaging Tools In WorldEdit.doc`; it worked on Maya-exported `.TRM/.TRX` scenes + `.WPJ` projects that no longer exist, so it is a functional reference only |
| Game executables | `TRAODLE/TRAOD/Reference/ProView/Debug.elf` (PS2 dev build: symbols + stabs types, runtime structs with field names) and `TRAODLE/TRAOD/Reference/PC/TRAOD_P4.exe` + `.PDB` (PC game: C++ symbol names, no types) |
| Analysis scripts for the executables (MIPS disassembler, stabs type dump, PDB reader, x86 disassembly via dumpbin) | `TRAODLE/Tools/Analysis/` (see its `README.txt`) |
| Original WorldEdit export logs (node lists, hashes, templates, mesh order) | `TRAODLE/Release/<LEVEL>.log` (git-ignored, keep them) |
| Original names (rooms, nodes, meshes, event groups, object templates, scripts, effect templates) | `TRAODLE/Resources/AoD_Names.txt` (+ `AOD_Names.h/.cpp`, `Resources/make_AoD_Names.py`) |
| Hash function | `TRAODLE/GetHashValue.cpp` (= original `STRING_GetHashValue`) |

Formats and their decoding status in TRAODLE (what an importer must be able to write):

| File | Content | Decoding | Notes for the importer |
|---|---|---|---|
| `.GMX` / `.GMX.CLZ` | level archive | complete (`GMX_Struct.h`) | 2048-byte directory: version float, nFiles, nResident, entries {GetHashValue(UPPERCASE filename), offset, size}; files aligned to 2048. GMX Masher appends the `.AWD` audio. CLZ = compressed GMX (`TRAOD/CLZ`) |
| `.RMX` | rooms + map nodes | layout complete, many fields `[?]`/`[GARBAGE]` | see section 4 |
| `.Z##` (ZONE) | room geometry, objects, materials, textures, fakes | PC part complete; PS2 part (unused by the PC game) decoded as structure only | see section 5 |
| `.CLN` | collision octree + triangles | complete | TRAODLI already rebuilds it |
| `.CHR` | characters (skeleton, skinned meshes, materials, textures) or animated objects ("NODE") | complete | |
| `.CAL` | skeletal / object animations | complete (block-compressed int16 tracks) | |
| `.TMT` / `.TMS` / `.3` | face blend shapes / facial animation | complete | |
| `.POS` | actor HIP positions in cutscenes | complete | |
| `.CAM` | cutscene cameras | complete | |
| `.SCX` | AMX (Small 2.x) scripts + object->script symbols | complete | TRAODLE disassembles/decompiles, it does not recompile |
| `.EVX` | event groups (NM_* message lists) | complete | |
| `.CSS` | cutscene subtitles | complete | |
| `.XXX` | cutscene object positions/visibility ("PPOS") | complete (`XXX_Struct.h`) | |
| `.TXT` | cutscene switches (`#MAP WORLD OFF`, `#CHAR <ACTOR> OFF`, `_NO_CULL_`) | complete (`CS_Switches.cpp`) | the original has garbage after the text |
| `.CBH` | in-game cameras and rails (fixed 81920-byte image) | complete (`CBH_Struct.h`) | |

## 2. Units, axes and conventions of the exported scenes

- World units are the game units, **Z is up**, rotations in **degrees, order XYZ**, matrices are **row-vector**
  (`v * S * Rx * Ry * Rz * T`, see `ZONE_Matrix` in `ZONE_Objects.cpp`). MA header: `currentUnit -l centimeter -a degree -t ntsc`.
- Animations: 30 fps (ntsc), frame 0 = first frame. FBX is Z-up (import into a Z-up Maya scene to compare values).
- CLN coordinates are stored /1024 in the file; the scene has world coordinates.
- Groups may carry Maya pivots (`.rp .sp .rpt .spt .ra`) only for animated objects (CHR "NODE").
- Custom attributes on transforms (also on locators and on mesh transforms): `int_attributes` are written **locked**
  (read-only info), `string_attributes` editable, `float_attributes` locked. In FBX they are user properties ("U").
- The FBX files are currently **not written** (`DISABLE_FBX_EXPORT = true` in `TRAODLE.cpp`, a compile-time debug switch):
  the MA files are the reference. The cutscene, script and game cameras are animated in FBX too (camera Model with
  T/R curves and `FocalLength`) when the switch is false.
- Since October 2026 names contain the **original WorldEdit names** where known (see section 6): this changed several
  node names that used to contain hex hashes.

## 3. Scenes written by TRAODLE (per level, folder `<LEVEL>\`)

| Folder / file | Source | Content |
|---|---|---|
| `Rooms\<LEVEL>.MA/.FBX` | RMX | rooms and map nodes |
| `Zones\<LEVEL>_Z##.MA/.FBX` + `Z##_Textures\` | ZONE | room meshes, objects, materials, textures |
| `Collisions\<LEVEL>.MA/.FBX` + `Collision_Textures\` | CLN | collision mesh and octree |
| `Characters\<CHR>.MA/.FBX` | CHR (+TMT) | characters and animated objects |
| `Animations\<CAL>\*.ma`, `<CAL>.FBX` | CAL, POS, TMS | one MA per animation referencing the character (namespace = animation name), one FBX with takes |
| `Animations\<CUTSCENE>.MA` | - | convenience scene only (no game data): references all `<NAME>_<CUTSCENE>.ma` animations and the cutscene camera; nothing to import from it |
| `Animations\<CAL>\<CAL>_EVENTS.txt` | CAL | every animation's FX nodes (CAL_FXNODE, all fields) and track keys (CAL_TRACK_KEY: frame = low 16 bits of `time`, flags = high 16 bits, type, data) with exact values: needed to rebuild the keys and FX nodes. The MA of each animation also has a node `<ns>_EVENTS` (not in the reference) with stepped long attributes `audioEvent`, `animTrigger`, `morphTrigger` (value at the key frame, -1 otherwise; `audioEvent2`, ... for keys on the same frame), `fx<i>` (0 off, 1 on, 2 one-shot frame) and the text attributes `fxNodes` and `eventNames` (`frame TYPE name` of the keys whose hash has a known name; the same names follow the data in the TXT): for viewing, the TXT is the exact source. MAKE_VISIBLE/INVISIBLE keys are the visibility curves |
| `Animations\<CAL>\<CAL>_TRANSITIONS.txt` | CAL | transition rules, needed to rebuild the CAL header data exactly (not derivable from the curves). Lines: `CAL <name>.CAL animations=N linkpaths=N uData=0x..`; per animation in file order `ANIM i NAME(0xanimID) altanim=NAME(0xID) flags=0x.. [flag names] frames=N`, then `LINK dest via=left right` (CAL_LINK), `BLEND dest clips=N` (CAL_BLENDRANGE) followed by its `CLIP flags=0x.. source=s e dest=s e blend=t` (CAL_BLENDCLIP, frames, full float precision); finally `LINKPATH source dest via=...` (CAL_LINKPATH, file order). Every animation reference is `NAME(0xHASH)`: use the hash, the name is informative (`?` = not in the file, e.g. 0) |
| `Cameras\` | CAM | cutscene cameras |
| `Cameras\<CUTSCENE>_SWITCHES.txt` | TXT | cutscene switches, clean text in the game format (the original TXT has garbage after the text): `#MAP WORLD OFF` / count / RMX object node names, `#CHAR <ACTOR> OFF` / count / attached object or mesh names (`_NO_CULL_` = flag). Rebuild `<CUTSCENE>.TXT` from it (2 comment lines to skip). Also shown as the `cutsceneOff` attribute on ZONE object instances and as visibility 0 at frame 0 in the `<ACTOR>_<CUTSCENE>` animations. **Caution:** in those animations the switch is merged with the CAL MAKE_VISIBLE/INVISIBLE keys in the same visibility curve; when rebuilding the CAL do not turn the switch's frame-0 value into a MAKE_INVISIBLE key (it belongs to the TXT, rebuilt from `_SWITCHES.txt`) |
| `Cameras\<LEVEL>_SCRIPT_nn_<name>[_n].MA/.FBX` | SCX | scripted camera sequences (`Camera_SetScriptCamera`), animated like the CAM cameras (30 fps). Rebuilding: the track is a Small 2D array in the script data (`SCX_CameraTracks.cpp`), rows of 8 floats (eye xyz, target xyz, fov, roll) at 60 fps; the exported curves contain only the even rows (the ones the game uses), so the odd rows must be interpolated or the original `.amx` reused |
| `Cameras\<LEVEL>_GAME_CAMERAS.MA/.FBX` | CBH | in-game cameras (`CBH_Struct.h`; the CBH is a fixed 81920-byte image: header, 75 rails, 1000 cameras). Group `<LEVEL>_GCAM_<i>[_<trigger>]` per camera (i = index in the file; empty entries skipped) holding the camera and the exact source values as attributes: `cameraIndex`, `trackingMode`, `trigger` (node name or 0x hash), `roll` (degrees), `fov` (degrees), `targetX/Y/Z`, and for rail cameras `railTargetX/Y/Z`, `nextCamera`; rebuild the eye from the group translation and the rest from the attributes (the group rotation is derived). Rails: group `<LEVEL>_RAIL_<k>` with `railIndex`, `railType`, `trigger`, `cameras` (head first, space separated) |
| `Scripts\` | SCX, EVX, RMX | `.amx/.asm/.p`, `<LEVEL>_EVENTS.txt`, `<LEVEL>_TRIGGERS.txt`. **TRAODLI recompiles every script from the `.p`** with its own Small 2.x compiler (to be written): the `.p` contains every data cell (`// Data section` line), but scripts also pass data addresses as plain numbers (e.g. `Camera_SetConversationCamera(1, 32)`), so the compiler must lay out the data section exactly like the original (declarations in address order, declared sizes, string literals where the original compiler put them). Check each recompiled script against the original `.amx` (data and code sections) |
| `Subtitles\` | CSS | subtitle text |
| `<LEVEL>_RMXdebug.txt` | RMX | text dump of every room/node field |

## 4. Rooms scene (RMX)

| Node | Name | Layer | Data |
|---|---|---|---|
| room group | `<LEVEL>_ROOM_<r>_<roomname or hexhash>` | - | attrs `roomIndex` (int, locked), `roomHash`, `zones`, `roomPosition` only when it is not the box centre (66 of 300 original rooms, rounding up to 0.004), `visibleRooms` (room visibility mask, space-separated indices), optional `flipRooms` (alternative versions of the room, `iFlipRooms`), `isFlipRoom`, `indoor`; `reverb` (ReverbID) + `reverbPreset` (name), optional `collisionSet` (CollisionFlipIndex), `fakeVisibility` (FakeVisibility mask: the 32-bit words from `Offset33` up to the next room data without the trailing zero words, hex, space-separated; bit i of word i/32 = Fake with `fakeIndex` i; absent when the mask is all zero, e.g. levels without Fakes. When rebuilding, pad with zeros to a multiple of 16 bytes) |
| room bounding box | `<LEVEL>_ROOM_<r>_Bounding_Box` (mesh, 8 welded vertices = exact BB min/max, pivot at the centre) | `<LEVEL>_bounding_boxes` | RMX room BB (min/max of the vertices); room position = its centre |
| light | `<LEVEL>_ROOM_<r>_LIGHT_<l>[_<name>]` + `_inRadius`/`_outRadius` spheres | `<LEVEL>_lights` (copies in `<LEVEL>_duplicated_lights`) | a light reaching several rooms is repeated in each room's list (the game lights a character with the list of the room containing it): the primary (inside its room box) has `litRoomsAuto` "0" and `litRooms` (room indices), the copies `litCopyOf` = primary name (level editor: one light, copies rewritten from `litRooms`; TRAODLI reads the copies as normal nodes) |
| water | `<LEVEL>_ROOM_<r>_WATER_<w>[_<name>]` | `<LEVEL>_water_boxes` (copies' `_waterpatch` in `<LEVEL>_duplicated_water`) | nodes `_BOX`, `_UNK1`, `_UNK2`, `_waterpatch`; on the `_BOX` `waterRoomsAuto` / `waterRooms` / `waterCopyOf` (same meaning as the lights' `litRooms*`); the `_BOX` mesh has int attrs `waterType`, `waterFlags` + `waterValidate` (low/high 16 bits of WaterFlags), `shade`, `highlight`, `envlight`, `perturbType` (bytes 0-3 of `Unknown9`) |
| PS2 room object (static object instance) | `<LEVEL>_ROOM_<r>_PS2OBJ_<o>[_<name>]` locator | `<LEVEL>_PS2_room_objects` | also placed with geometry in the ZONE scene |
| audio locator | `<LEVEL>_ROOM_<r>_AUDIO_LOCATOR_<a>[_<name>]` | `<LEVEL>_audio_locators` | attrs `audioTrack`, `audioFlags` |
| portal | `<LEVEL>_ROOM_<r>_PORTAL_<p>_TO_ROOM_<d>` (quad mesh) | `<LEVEL>_portals` | attrs `destRoom`, `portalAxis`; every RMX portal as it is. TRAODLI adds an automatic portal (contact rectangle) only between touching rooms without portals (new rooms) |
| waypoint | `<LEVEL>_WP_<name or HASH>` locator, links as curves under `<LEVEL>_WAYPOINT_LINKS` | `<LEVEL>_waypoints`, `_waypoint_graph`, `_waypoint_graph_oneway` | |
| character start | `<LEVEL>_CHAR_<actor>_<n>` locator + `_PAWN` mesh | `<LEVEL>_characters`, `<LEVEL>_character_pawns` | actor from ACTOR.DB; attrs `charFlags` (int, CHARFLAGS_*), `charFlagsText` (names; unknown bits as hex), `weight` (float), optional `dropTarget` (node name or hash) |
| emitter | `<LEVEL>_ROOM_<r>_EMITTER_<n>[_<name>]` + `_Box` / `_Line` | `<LEVEL>_emitters` (hidden) | attrs `effectTemplate`, `effectShape`, `oneShot`, `colorR/G/B/A` (rgb0), `color2R/G/B/A` (rgb1), `effectScale`, `effectRate`, `boundNode` (BindNodeHash), `inactive` (NodeFlags bit 0 clear), `messages` |
| trigger | `<LEVEL>_ROOM_<r>_TRIGGER_<n>[_<name>]` + `_Box` | `<LEVEL>_triggers` (hidden) | attrs `triggerFlags` (names of the `RMX_TRIGFLAG_*` bits, e.g. `PLAYER TRACKED ACTION`), `actions`, `messages`, `script` (hScript), `boundNode`, `boundBone`, `actuator`, `inactive`, optional `minorAxis` (float), `secondaryID` |

Interactive objects (`RMX_OBJECT`, list 0) are not in this scene: they are placed in the ZONE scene (`_IOBJ_`).
The node layouts are the game's runtime structures, named from the stabs debug info of
`TRAODLE/TRAOD/Reference/ProView/Debug.elf` (`[SRC: name]` in `RMX_Struct.h` / `ZONE_Struct.h`).
**Not exported** (an importer must regenerate them or take them from somewhere else): most `RMX_ROOM` fields (reverb,
ZoneList, fake visibility mask `FakeVisibility`), several node fields (`ObjFlags`, object `absDBKey`/`nElements`, character
`CharFlags`/`Weight`, trigger `MinorAxis`/`SecondaryID`, ...), node message tails (`RMX_MSG`) are exported only as text (`messages` attribute, EVENTS/TRIGGERS
files), waypoint per-link data beyond the links. The `[GARBAGE]` fields can be written as 0.

## 5. ZONE scene

| Node | Name | Layer | Data |
|---|---|---|---|
| room group | `<LEVEL>_Z##_ROOM_<r>_<roomname or hexhash>` | - | translated to the RMX room position: **room vertices are local to the room origin** |
| room mesh element | `<LEVEL>_Z##_ROOM_<r>_OBJ_<el>` | `<LEVEL>_Z##_Rooms` | one mesh per ZONE_MESH_ELEMENT (one material each) |
| room bounding box | | `<LEVEL>_Z##_Rooms_bounding_boxes` | |
| static object instance (RMX_PS2_ROOM_OBJ) | `<LEVEL>_Z##_OBJ_<slot>_<n>[_<rmxnode>]` | `<LEVEL>_Z##_Objects` | attrs `objectSlot`, `rmxRoom`, `rmxNode` (name or hex hash) |
| interactive object (RMX_OBJECT) | `<LEVEL>_Z##_IOBJ_<slot>_<n>[_<rmxnode>]` | `<LEVEL>_Z##_Interactive` | + `objectIndex` (= Object Template index), `objectTemplate` (name), `animatedObject` (CHR "NODE"), `objFlags` (int, ObjFlags) + optional `objFlagsText` (known bits ROCKING, NOPHYSICS, OPENABLE, OPEN, SWITCHON), `dbKey` (absDBKey), `nElements` |
| fake | `<LEVEL>_Z##_FAKE_<slot>` | `<LEVEL>_Z##_Fakes` | attrs `objectSlot`, `fakeIndex` (UserPad: bit of the rooms' `fakeVisibility`), `followCamera` (NodeFlags 8), `nodeHash` (name or hex, not read by the game); Min/Max = world box of the meshes (rebuilt by TRAODLI) |
| item (slot placed by nothing) | `<LEVEL>_Z##_ITEM_<slot>`, `_ITEM_MESH_<m>` | `<LEVEL>_Z##_Unused_Items` | arranged on a grid, **position is not real** |
| slot hierarchy | `<root>_N<k>` groups (translate + rotate XYZ from the slot command list) | | |
| object mesh | `<parent>_M<mesh>[_<meshname>]_<el>` | same layer as the object | copies (BaseIndex) use the base mesh geometry; attrs (same on every element) `meshIndex` (zone mesh index: elements with the same index form one mesh), `meshHash` (name + hex or hex), `slotMesh` (position in the slot command list), `collisionMesh` + `collisionHash` (meshIndex and hash of the linked collision, also in another slot or in a slot exported in another zone), `meshFlags` (int, ZONE_OBJECT_INFO.Flags) + optional `meshFlagsText` (COLLISION ALIAS SOLID CAPSULE LIT), `aliasHash` (mesh name or hex, only with ALIAS), `nBroken` (if > 0) |
| object collision | `<parent>_M<mesh>[_<meshname>]_COL` | `<LEVEL>_Z##_Object_Collisions` (hidden) | materials `ColMat_<attribute>` per face; same mesh attributes |
| object mesh without PC geometry | `<parent>_M<mesh>[_<meshname>]_EMPTY` (group) | same layer as the object | 23 meshes with PS2 geometry only: mesh attributes + `meshBox` (6 floats, info box) |

Materials: `<LEVEL>_Z##_Material_<m>`; textures `<LEVEL>_Z##_Texture_<t>` -> `Zones\Z##_Textures\<LEVEL>_Z##_<t>.tga`
(DXT5 only as DDS in `Originals\`, every texture also as DDS/BMP in `Originals\`). Shadow maps use UV set 1.

**Not exported / lossy**:
- the PS2 geometry (room batches and object batches: DMA/VIF chains). The PC game does not use it (it draws only the
  ZONE_MESH geometry), so the importer can write empty/minimal PS2 blocks; TRAODLE only decodes its structure
  (`ZONE_PS2_BATCH`).
- `ZONE_OBJECT_INFO` fields ZoneHash, Unknown3-4 and the slot bounding boxes (Flags, AliasHash and nBroken are mesh attributes);
- texture formats (DXT1/3/5, raw) and mip counts are only in the original data (TGA/DDS are written);
- triangle strips are rebuilt (element draw mode, strip order).

## 6. Names and hashes

Almost every identifier in the game files is `GetHashValue(name)`; the names are not stored. Rules verified with the
WorldEdit logs:
- room and RMX node hash = `GetHashValue(name)` **as written** (lower case, e.g. `carviers__room2`);
- ZONE mesh hash, EVX event group hash, effect template hash, GMX file hash = `GetHashValue(UPPERCASE name)`;
- the dictionary `AoD_Names.txt` stores names only; the hash is recomputed when it is loaded.
For the importer: when a scene name contains an original name, its hash must be recomputed from it with the right case
rule; when it contains a hex hash, the hex value is the hash.

## 7. Mismatches between current TRAODLI and current TRAODLE output

1. Layer names: TRAODLI expects `<LEVEL>_Z##_ROOMS` / `_OBJECTS` (exact, upper case), TRAODLE writes
   `<LEVEL>_Z##_Rooms`, `_Objects`, plus `_Interactive`, `_Fakes`, `_Unused_Items` (`_Objects` hidden by default), `_Object_Collisions`.
2. Collision layers: TRAODLI tests `find("COLLISIONS")` / `"COLLISIONS_OCTREE"` (upper case); TRAODLE writes
   `<LEVEL>_Collisions` and `<LEVEL>_Collisions_octree`.
3. Materials: TRAODLI looks for `_MATERIAL_` in the surface shader name; TRAODLE writes `_Material_`.
4. Room hash: `Export_ROOMS` takes the room hash from the hex suffix of the room group name. TRAODLE now writes the
   original room name there when known (e.g. `PARIS1B_Z00_ROOM_0_carviers__room2`). Fix: compute
   `GetHashValue(name)` when the suffix is not 8 hex digits, or (better) let TRAODLE write a locked `roomHash`
   attribute and read that.
5. ~~`TRAODLI/TRAOD/ZONE/ZONE_Struct.h` and `RMX_Struct.h` are old copies~~: done (October 2026), every struct is now an
   identical copy of TRAODLE's (`Tools/check_sync.py`).

Suggested direction: make TRAODLE write every value the importer needs and cannot derive (hashes, raw unknown fields,
original file order) as locked attributes, so that a round trip export -> import reproduces the original files.

## 8. Facts that are easy to get wrong

- RMX: node hash at `+100`, type at `+104` of each node; list `i` of a room has nodes of type `i`; node size rounded
  to 16; offsets inside a room are relative to the room start. Room fields: Room_ID `+100`, BB `+128/+144`, node
  lists `+184` (first/last pair per type), ZoneList `+304/+308`, room mask `+320/+324`.
- `RMX_OBJECT.ZoneSlot` (`+368`) = ZONE slot of the interactive object; `ObjectIndex` (`+370`) = Object Template index.
- `RMX_MSG` = {NM_* message received by the node, index of the EVX event group to start}. Node tails: objects `+528`,
  triggers after the actions (`416 + 12*nActions`), water `+432` (16 bytes each), emitters `+416`.
- Emitters: `EffectHash` = hash of the effects.fsc template name; LINE emitters store start (= position) and end point
  in BoxMin/BoxMax.
- ZONE slot command list: `-2` push, `-3` pop, `-4` + 6 floats (translate, rotate XYZ degrees, relative), `n >= 0`
  mesh n + 3 zero floats, `-1` end. Slots are numbered level-wide (shared by all zones).
- Zones of a level share the slot numbering; `nSlots` is the same in every zone ("Num groups (global)").
- Animated objects: CHR "NODE" nodes = Maya transforms with pivots; CAL track i animates node i (absolute translation,
  quaternion /16383, scale /255). Mesh of a node as the game finds it (`mapFindAliasMesh`): in the slot of the RMX_OBJECT
  linked to the CHR (EVX object template whose `AnimFileName` = CHR name), the mesh whose hash = GetHashValue(UPPERCASE
  node name) or with ZONE_MESHFLAG_ALIAS (0x8) and AliasHash = that hash; otherwise the first mesh with that hash in the
  whole level (`mapFindMeshFromHash`), e.g. the CS_6_21A gong takes beam and chains from slot 222.
- CAL keys: frame = low 16 bits of `CAL_TRACK_KEY.time` (the game compares `(short)time`); the high 16 bits are audio
  flags (0x0100 footstep, 0x0600 foot, 0x4000 not cued, 0x8000 updated every frame).
- Fakes: a room's FakeVisibility mask has bit i for the Fake with UserPad i; words needed for the level's Fake indices,
  padded with zeros to 16 bytes (only padding in levels without Fakes).

## 9. Materials (24-byte list, same layout in ZONE and CHR) as the PC game reads them

Verified in `TRAOD_P4.exe` (`SYS_DRAW_ROOM_BATCHES_VS_PS_MATERIALS::BatchRuns` and
`SYS_DRAW_CHAR_BATCHES_VS_PS_MATERIALS::BatchRuns`). Runtime layout = file layout: dword `TextureMode | DoubleSided << 16`,
`Unknown1` = number of texture slots (always 4), then slots +8 Diffuse, +12 ShadowMap (lightmap), +16 BumpSpec, +20 Fur
(4th slot, also the iridescence texture), -1 = none.

Blend index = `(TextureMode & 3) | (DoubleSided & 1) << 2` (`GetBlendIndex`, `Draw_RoomFogBlend`): 0 opaque (mesh
culling), 1 alpha blend + alpha test > 0, 2 additive, 3 alpha test > 128 (cut-out), 4 subtractive, 5 opaque. Every index
except 0 is drawn with culling disabled (`Blend_FBOperations`), so "DoubleSided" is really a blend bit: index 5 (0x?5 +
DoubleSided 1, 692 ZONE materials) = opaque two-sided. TextureMode bits 8-15 must be 0 or 0x100 for characters.

Type = `TextureMode & 0xFC`, **interpreted differently by the room and the character renderers**:

| Type | Rooms / ZONE objects | Characters (CHR) |
|---|---|---|
| 0x04 / 0x08 / 0x0C | Diffuse / Bump / DiffuseBump | same |
| 0x10 (+0x04/0x08/0x0C) | Lightmap (shadow map slot, UV set 2) | not supported (falls back to Diffuse) |
| 0x20 | ignored | Specular: 0x24 DiffuseSpec, 0x2C DiffuseBumpSpec (most common CHR type) |
| 0x40 | Env (reflection): 0x44, 0x4C, 0x54, 0x5C | Env: 0x44 DiffuseEnv, 0x4C EnvBump, 0x64 DiffuseEnvSpec, 0x6C DiffuseEnvBumpSpec |
| 0x80 | Unknown | Iridescence (0x81/0x83: diffuse + bump + 4th slot) |
| 0x84 / 0x8C / 0x9C | Fur / Metal / Glass | same |
| 0x88 | - | Hair |
| 0x90 | Unknown | Skin (diffuse + bump; falls back to DiffuseBumpSpec / Diffuse) |
| 0x94 | SelfIlluminating | DiffuseBumpSelf |
| 0x98 | Snow | - |
| other | Unknown | Diffuse |

Quality options and device caps can mask bits 0x08/0x20/0x40 at run time (fallbacks inside each `Add_*`). TRAODLE still
exports CHR materials with the room table (to be fixed): the importer must keep `TextureMode` and `DoubleSided` raw.

## 10. Plan for TRAODLI (agreed direction)

1. Port the current TRAODLE structs (`*_Struct.h`) and shared helpers (GetHashValue, AOD_Names) into TRAODLI.
2. GMX writer (directory of hashed names, 2048 alignment, file order of the original) and a byte-level round-trip test:
   read an original GMX, write it back unchanged, compare.
3. One writer per format, each validated by round trip (TRAODLE export -> TRAODLI import -> compare with the original
   file, field by field where bytes cannot match): CLN (exists), ZONE (rooms, objects, materials, textures, fakes,
   minimal PS2 part), RMX (rooms, portals, visibility masks, all node types and their attributes), EVX, CBH, CAM, CSS,
   TXT, POS/XXX, CHR/CAL/TMT/TMS when needed.
4. Small 2.x compiler that rebuilds every SCX from TRAODLE's decompiled `.p` with the original data layout (see the
   note in TRAODLI `CLAUDE.md`).
5. Where TRAODLE loses information the importer needs, add it to TRAODLE as locked attributes or text files first.

Progress (October 2026): steps 1 and 2 done. Structs ported; GMX reader/writer byte-identical on PARIS1B, PRAGUE4,
CS_6_21A; level-folder import (`Import_Level`) rebuilds an equivalent GMX with the resident rule and the extended
`reGMX_filelist` (all hashed strings, read back by TRAODLE's `AOD_AddLevelNames`); see TRAODLI `CLAUDE.md`. Step 3
uses the format table `LEVEL_GetFormat`: TXT, CSS, CBH, EVX, CLN, RMX, CHR (animated objects and characters), TMT and ZONE (phase 1: extracted zone without PS2 geometry) are rebuilt (equivalent to the originals,
which contain garbage bytes, a rebuilt CLN octree or, for RMX, a different block layout) on PARIS1B, PRAGUE4,
CS_6_21A, PARIS2H and PARIS3; the other formats (ZONE, SCX, CAM, POS, XXX, CAL, TMS, ...) are still copied
from the extracted files. RMX: the Rooms scene is the source of every node, including interactive objects; reading
object/static-object placements edited in the ZONE scenes is still to do (with the ZONE writer). TRAODLE changes made for this: exact float text
(`MA_Float`), `numCameras`, `<LEVEL>_TEMPLATES.txt` (EVX object + door templates), the `chr*` attributes of the
character scenes and the TMT nodes (`CHR_MorphNode`: `<CHR>_TMT_<TMT>` in the character scene, `<ns>_TMT` in the
cutscene animation scenes). Collision materials are kept merged
by game-relevant combination (user decision); degenerate collision triangles are not exported.

