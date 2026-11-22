# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

TRAODLI (Tomb Raider: The Angel of Darkness Level Importer) is a Windows console tool (Visual C++) that does the reverse of its sister project **TRAODLE** (`D:\AoD\C++\VISUAL C++\TRAODLE`, the Level Exporter): it reads a Maya ASCII scene (`.ma`, path in `argv[1]`, usually drag-and-drop onto the exe) and writes game level files. Code comments and commit messages are in Italian.

Input (`argv[1]`, recognized by `TRAODLI_IO_InitLevel.cpp` / `TRAODLI_IO_Init.cpp`):
(The level folder also holds the level project `Project\<LEVEL>.PRJ` written by TRAODLE and saved by the level editor
(`TRAOD/PRJ/PRJ_Project.*`, shared with TRAODLE and the editor, `check_sync.py`; for levels exported before it existed:
`mayapy Tools/make_project.py <level folder>`): text file with the list of the scenes, the editor settings and text sections
`events` (= `Scripts\<LEVEL>_EVENTS.txt`), `templates` (= `_TEMPLATES.txt`) and `script <name>.p` (decompiled sources). It is the
working copy of those texts: when it exists `EVX_Write` and `EVX_GroupHashes` read events and templates from its sections
(`PRJ_LevelSection`), otherwise from the files in `Scripts\`. `Import_Level` skips `.MA`, `.PRJ`, `.BAK`, `.TMP` files: they are
not game files.)
- **level folder** `<LEVEL>\` written by TRAODLE (game files + scene/text subfolders) -> `Import_Level`
  (`TRAOD/LEVEL/`): every game file in the folder is rebuilt by its writer (`LEVEL_GetFormat`, table by extension) or
  copied as extracted; each rebuilt file is compared with the extracted original and reported as identical, equivalent
  or DIFFERENT; the GMX is written to `<LEVEL>_TRAODLI\<LEVEL>.GMX` (rebuilt files saved there too) and compared file by
  file with `<LEVEL>.GMX` next to the folder when it exists (`GMX_Compare`, equivalent files are not errors). Add a
  format to `LEVEL_GetFormat` only when its writer passes the round trip. Writers must compute every hash with
  `AOD_Hash` / `AOD_NodeHash` (`AOD_HashNames.h`), which record the hashed string for the `reGMX_filelist`.
  `LEVEL_FORMAT.compare` (optional) is a field-level comparison for formats whose originals contain bytes that cannot
  be reproduced (memory garbage of the original tools, runtime pointers, `[GARBAGE]` fields): it checks only what the
  game reads. Without it the rebuilt file must be byte-identical.
  Writers so far (validated on PARIS1B, PRAGUE4, CS_6_21A, PARIS2H, PARIS3: all equivalent):
  - **TXT** (`TRAOD/CSS/TXT_Write.cpp`) from `Cameras\<CUTSCENE>_SWITCHES.txt` (comment lines skipped, CRLF, zero padding
    to 2048); originals are 2048 bytes of text + extra blank lines + editor garbage: `TXT_Compare` parses both like
    `CS_Initialise`.
  - **CSS** (`TRAOD/CSS/CSS_Write.cpp`) from `Subtitles\<CUTSCENE>.txt` (Start, Length, Text ID, flags; End and times
    are informative); the padding of all 22 originals is garbage: `CSS_Compare` checks header + lines.
  - **CBH** (`TRAOD/CAM/CBH_Write.cpp`) from `Cameras\<LEVEL>_GAME_CAMERAS.MA`: eye = group translation, target =
    `<group>_Target` locator (editable in Maya; attributes targetX/Y/Z only as fallback), FOV = `fov` attribute unless
    the focal length of `<group>_CameraShape` was changed (then derived from it), the rest from the attributes,
    `numCameras` on the root group; the group rotation is derived and ignored. `CBH_Compare` skips W components, pads,
    runtime pointers, empty entries (a deleted camera may keep NextRailIndex -1) and the 400-byte tail.
  - **EVX** (`TRAOD/EVX/EVX_Write.cpp`) from `Scripts\<LEVEL>_EVENTS.txt` (groups in file order: the index is used by
    the RMX nodes; hashes from the `0x..` in the labels, `<self>` = EVX_MSG_SELF) and `Scripts\<LEVEL>_TEMPLATES.txt`
    (object templates + door templates `EVX_DOORTEMPLATE`, decoded from Debug.elf `mapBindTemplateFile`). Layout:
    groups, zeros to 16 (= Size), templates, zero padding; `EVX_Compare` checks everything up to the end of the door
    templates (the tail of 54/57 originals is garbage). The NM_* table is the shared `TRAOD/EVX/EVX_Messages.h`.
  - **CLN** (`TRAOD/CLN/CLN_Write.cpp`) from `Collisions\<LEVEL>_collisions.MA` (old `MA_Parse`, layer
    `<LEVEL>_Collisions`): same code as the `.ma` mode (`CLN_BuildFromScene`), octree rebuilt, so `CLN_Compare`
    compares the triangle sets (vertices within 0.1, every triangle reachable from the octree; slivers with min
    altitude < 1 matched on the two stored coordinates). Degenerate triangles (zero area, `CLN_IsDegenerate`) are
    not exported (user decision: useless; some originals contain them) and are excluded from the comparison.
    Attributes: TRAODLE deliberately merges the attribute values that make no difference in game (STONE1-3 -> stone,
    wall/ceiling composition, ...) into one `ColMat_<name>` material with a texture for every combination the game
    uses (user decision, do not make the materials exact); `CLN_Compare` compares attributes after the same reduction
    (`CLN_GetAttributeName` of TRAODLE, shared file, then `CLN_GetAttributeFromMaterial`) and reports how many exact
    values were merged.
    Collision sets (user, PARIS3): the "padding" field of the CLN_TLIST is the collision set (bit tested in `gcolEnableSet` by `colOctreeLine` and the other queries; only set 0 is enabled by `colInitialise`, the others by
    `colEnableSet` / `colDisableSet`, which `mapFlipRoom` calls with the `Collision_set` of the room and of its flip room). TRAODLE exports one mesh per set, `<LEVEL>_CollisionMap_Set<N>` (layer `<LEVEL>_Collisions`); TRAODLI takes the set
    from the mesh name (`CLN_SetOfMesh`, no suffix = 0), sorts the triangles by (set, attribute), writes one TLIST group per (set, attribute) with the set in `padding`, and `CLN_Compare` also compares the set (among identical triangles of
    different sets it prefers the one with the same set). PARIS3: 20 sets (0-6, 8-21), equivalent after the round trip.
    Octree (`CLN_Write_Collisions`, parameters measured on the originals of PARIS1B, PARIS3, PARIS4, PARIS5_1, PRAGUE1/2, CS_6_21A, CS_10_8): a node is split only if it has more than 32 triangles and
    the shortest side of its children stays >= 256 (nodes are exact halves of the root box = bounding box of the triangles); depth is a consequence (5-7), not a limit. With the earlier values (30, largest side > 260)
    the octree had 2.4x the nodes and the file was 40% larger; now the octant count and the size match the originals (PARIS3 5019 vs 5026 octants, 1.83 vs 1.86 MB).
  - **RMX** (`TRAOD/RMX/RMX_Write.cpp`) from `Rooms\<LEVEL>.MA` (+ the group hashes of `Scripts\<LEVEL>_EVENTS.txt`
    for the RMX_MSG event indices). The Rooms scene is the complete RMX source: every node has `rmxType`
    (RMX_NODE_TYPE; 4 = portal mesh, 12 = room group) and `nodeHash` ("name (0x<hash>)"), position/rotation/scale come
    from the Maya transform (exact text), the rest from attributes; nodes are written in scene order and assigned to
    the room of their parent group. Interactive objects (RMX_OBJECT, list 0) are locators `<LEVEL>_ROOM_<r>_OBJECT_<n>`
    (layer `<LEVEL>_objects`, all node data, also the 82 objects whose slot is empty in every zone); the `_IOBJ_` /
    `_OBJ_` groups of the ZONE scenes are only the geometry (not read yet). Header: group `<LEVEL>_RMX`
    (defaultZone, defaultReverb). Water: data on the `_BOX` mesh, position = `_UNK1` locator, half size = `_UNK2`,
    box = min/max of the `_BOX` vertices. Triggers/emitters: box = -/+ nodeScale (emitter: pos -/+ scale, line: pos ->
    lineEnd) unless `boxMin`/`boxMax` are given (66 triggers); emitters BOX/POINT always write BoxMin = pos - nodeScale, BoxMax = pos + nodeScale (`nodeScale` = half size; derived from Position and Half size only, TRAODLE no longer exports `boxMin`/`boxMax` for emitters and the writer ignores them). Flip rooms: no masks, iFlipRooms all 0.
    Rooms (`RMX_IsRoom` / `RMX_RoomLabel` / `RMX_RoomBox`, also used by the ZONE writer): box = min/max of the world
    vertices of the `<room>_Bounding_Box` mesh (8 welded vertices with exact values and pivot at the centre, editable in
    Maya; old scenes: `bbMin`/`bbMax`), position = box centre (no `roomPosition`: the original position differs by at most 0.005, 96 of 517 rooms,
    rounding of the original tool; `RMX_Compare` accepts that difference). The game puts a point in the first non-flip room
    whose box contains it (`mapGetRoomFromPoint`): boxes must not overlap (warning; true in all originals except PARIS1,
    flip rooms excluded), ZONE room meshes outside their box are counted (sky domes go out by tens of thousands).
    New rooms (group with a `_Bounding_Box` mesh, no `roomIndex`): appended in scene order, hash from the group name
    without `<LEVEL>_ROOM_<x>_`, reverb = defaultReverb; without `visibleRooms` they see and are seen by every room
    (almost every original room sees all the others; `visibleRooms` is hand made, user decision: per-room flags in the
    future editor), without `fakeVisibility` the OR of the other rooms, without `zones` the zone scenes containing the
    group (none if no room of the level has a ZoneList). Portals: the portal meshes of the room (TRAODLE exports every
    RMX portal as it is, `rmxType` 4; or any quad with `_PORTAL_` in the name: destRoom/portalAxis derived when
    missing). Only for a pair of non-flip rooms whose boxes touch on a face (distance <= 0.1, overlap on the other
    axes) and with no portal from one to the other, TRAODLI adds the automatic portal (`RMX_AutoPortal.cpp`, TRAODLI
    only, user decision) = contact rectangle on the face of the source room, axis 0-5 = +-X/+-Y/+-Z, vertex order of the
    originals, unless the room lists the destination in `closedRooms` (wall). The rule reproduces 646/752 original
    portals bit-exactly; in the originals every touching pair of non-flip rooms has its portals. Game
    (`SYS_DRAW_CRP::Calculate`): the portal quad is projected to a screen rectangle and the destination room is added
    only if visible from the camera room's mask; the axis is not read; Unknown1 & 3 enables, Unknown2 = number of
    destinations, destination -1 = mirror (`AddMirror`). `RMX_Compare` compares portals as a set (order varies in the
    originals).
    Layout: fixed (header, offsets, rooms: RMX_ROOM, lists in type order, room mask + Fake mask aligned to 16,
    portals, ZoneList); `pRef` of static objects, water and emitters (`mapBindMapNode` of TRAOD_P4.exe adds the address
    of the FIRST room and uses it as a pointer: 0 crashed PARIS1B in game) = offset from the first room of the node
    itself, or of its first copy in an earlier room when the same node (type, hash, position) is in several rooms
    (all originals, 2565 copies); the originals use varying block orders and gaps, so `RMX_Compare` is structural (room
    fields without offsets, masks, portals and nodes per list without BegPrev/BegNext, padding and [GARBAGE]; waypoints
    only pos/hash/type/links).
  - **CHR "NODE"** (animated objects, `TRAOD/CHR/CHR_Write.cpp`) from `Characters\<NAME>.MA`: groups with `chrNode`
    (index), `chrNodeName`, `chrNodeHash`, `chrNodeFlags`, optional `chrNodeRaw` (name buffer bytes: in 736 nodes the
    hash is the one of an older, longer name still in the buffer after the 0; 2 names have no terminator) and
    `rotateOrient` (exact matrix, only when not exactly the identity); pivots from `.rp .sp .rpt .spt`. Header Size =
    absolute end of the nodes (the struct comment said 12 + Size); `CHR_Compare` compares up to there (the rest of
    the 2048-byte block is builder garbage).
  - **CHR characters** (Magic 0, `TRAOD/CHR/CHR_Character.cpp`) from the same scene. Root group `<NAME>`: `chrSlots`
    (CHR_HEADER.Unknown1 = number of CHR_ATTACH_GROUP entries, empty ones included), `chrMaterials` (7 ints per
    material), `chrTextures` (DXT, ColourBumpShadow, Unknown1, Mips per texture), `chrEmptyMeshes` (MESH2 without
    triangles, e.g. ID 0 and 0 vertices in LARA*). Bones = joints in depth-first scene order (hierarchy bits rebuilt
    canonically, as in all 92 originals) with `chrBone`, `chrBoneFlags` (Hierarchy without bits 0-1), `chrBoneName`,
    `chrBoneMatrix` (exact local matrix, used when it matches Maya's S*RA*R*JO*T), `chrBoneInvBind` (only for the 5%
    of bones where it is not the inverse of the global), `chrBoneSphere`. Attached objects: groups with `chrAttach`,
    `chrAttachSlot`, `chrAttachFlags`, `chrAttachName`, `chrAttachQuat` (used when it matches `.r`), `rotateOrient`.
    Meshes: one Maya mesh per element (`chrMesh` 0 = MESH1 / m+1 = MESH2 m, `chrElement`, `chrMeshId`,
    `chrMeshVertices`, `chrMaterial`, MESH2 `chrMeshFlags`/`chrMeshBone`/`chrMeshAnim`) read from the `Orig` shape;
    `chrVertices` = CHR index of every Maya vertex, which merges the vertices shared by the elements. Vertex order
    (user rules): MESH1 keeps only the vertices used by triangles, single-bone vertices first by ascending bone (from
    HIP), then two-bone vertices by ascending bone pair with the lower bone as Bone1 (as in the originals); MESH2 keep
    the original order (vertices of a mesh whose count changed in Maya are appended); the TMT writer takes the face
    vertices from the same code (`CHR_FACE`), so TMT and CHR always agree. Bones/weights from the skinCluster.
    Materials (`BuildMaterials`, module `TRAOD/MAT/`): the material list is rebuilt from the Maya materials assigned
    to the elements (one material per mesh: a mesh with several shadingEngines, e.g. per-face assignment, is an error
    and the CHR is not rebuilt; user rule, not for CLN), only the used ones (exported `<LEVEL>_<NAME>_Material_<n>` by n, then new materials with any
    name); standard materials (diffuse, bump, light/shadow map, env, transparency) are derived from the node network
    (`MAT_ReadNetwork`, Hardware 2.0 and Arnold networks of TRAODLE plus hand-made links); for an exported material
    the original TextureMode is kept when the network has the same slots (bit 0x20, blend 1, DoubleSided), blend 3 is
    set/removed with the transparency; special materials (0x80+, e.g. 0x83, 0x90, 0x94: TRAODLE does not export their
    CHR networks yet, user decision to handle them later) keep the exported values and textures. In CHRs DoubleSided
    does not change culling (always double sided): kept, 0 for new materials, 1 for subtract. User decision: the two MESH1
    positions are both derived from the Maya bind-pose point (in 1.3% of the original vertices they differ: slightly
    different deformation in animation); tangents/binormals are recomputed from the UVs (the originals are not
    reproducible). Strips: one strip per element at an even offset (`MA_StripTriangles`, `MA/MA_Strip.cpp`: Striper;
    non manifold elements, which the Striper rejects, are split into manifold groups - down to single triangles if
    needed - joined by degenerate triangles with the right parity; the result is always decoded and checked), triangle
    list (draw mode 4) only when no valid strip exists; every strip is padded as in the originals (first index twice in front, last index twice at the end, parity unchanged) so that adjacent elements joined in one draw call (the PC game does it for zones, `SYS_DRAW_BATCH::Merge`) have only degenerate triangles at the junction, and `WriteElements` checks all the strips of a mesh decoded as one; face meshes with a TMT
    (`tmtMesh` of a TMT node) are always triangle lists, as in all 114 original faces whose TMT is in the level (the
    game would draw strips too: the morph only rewrites the vertex buffer). Textures from
    `Characters\<NAME>_Textures\Originals` (DDS un-flipped: TRAODLE's DXT flip is an involution for these square
    textures with mips >= 4 pixels; ARGB BMP: TRAODLE writes only level 0, mips recomputed with a 2x2 average) when the
    slot uses a single file (with its own alpha) that is the exported TGA of texture t and equals the decoded original
    (`OriginalTexture`: decided by the file, never by node names: every Maya node is treated the same, user rule); otherwise the slot image is composed
    (`MAT_ComposeImage`: RGB of one file node, alpha of another one or of its luminance: transparency of the diffuse,
    reflection mask of the bump) from the files (TGA, PNG, BMP, JPEG, TIFF, GIF, DDS DXT1-5/BC4/BC5/uncompressed/DX10,
    `TEXTURE/`) and compressed with an automatic format (`MAT_ChooseFormat`: no alpha DXT1, sharp alpha DXT3, smooth
    alpha - more than 1% of the pixels between 16 and 239 - DXT5; DXT5 is supported by the game, which passes the
    format to Direct3D, but never used in the shipped files), resized to powers of 2 if needed, mips as the exported
    texture of the same node (same size) or down to 4 pixels. Special materials keep the original format (`BuildTexture`).
    One texture per image (user rule): file nodes using the same file are the same input (the first one met), and a request without
    alpha reuses the alpha version of the same image requested by another material (an opaque material reads only the
    color), so the same diffuse is never stored as DXT1 + DXT3. Game raw rows are the displayed image upside down (`TEX_FlipVertical`). BC6H/BC7 DDS are not
    read. `CHR_CompareCharacter`: header, attached objects, bones, MESH1 vertices matched by content (bones and weight,
    bind-pose position within 0.1, normal, UV; vertex order rule checked) and triangles through the matching, MESH2
    headers/vertices (+-1 unit), materials by content (record + slot textures, through the triangles that use them:
    unused original materials/textures do not count); ignores tangents, original vertices without a valid bone (COP_A)
    and vertices used only by their triangles, ARGB mips.
  - **TMT** (`TRAOD/CHR/TMT_Write.cpp`) face blend shapes, from the node with `tmtName` = file name written by TRAODLE
    (`CHR_MorphNode`: `tmtId`, `tmtMesh` = BaseId, `tmtTargets`, `tmtBase`): `Characters\<CHR>.MA` (node
    `<CHR>_TMT_<TMT>`, the TMT applied to the character) or `Animations\<TMT>\*.ma` (cutscene TMT, node `<ns>_TMT` with
    `tmtCharacter`: targets = blendShapes of the character scene replaced by the `.ipt`/`.ict` reference edits).
    Vertices = the MESH2 `tmtMesh` as `CHR_WriteCharacter` builds it (`CHR_FACE`); base = mesh position/normal in bone
    space + the `tmtBase` differences (index + 6 floats per vertex: the original TMT base differs from the MESH2 beyond
    quantization in 68 of 129 TMTs, up to 1.17 units); targets = blendShape offsets (`.ipt` points of the `.ict`
    components, or a target mesh connected to `.igt` minus the base) rotated to bone space. The game reads only base
    position/normal and target position offsets (`DrawChar_StreamVectors_Morph_Char`): target normals are recomputed
    (welded vertex normals of the deformed mesh minus the base), UVs are the mesh UVs. `TMT_Compare`: header, base
    within 0.04 / normal 0.025, target offsets within 0.001; ignores target normals and UVs. A TMT with no scene (face
    mesh not in a CHR of the level, vertex count mismatch) is copied.
  - **SCX** (`TRAOD/SCX/SCX_Write.cpp`) scripts: the extracted `<LEVEL>.SCX` (same scripts, hashes and symbol table) with
    the scripts whose source changed recompiled by the Small compiler (below). Source = section `script <name>.p` of the project
    PRJ (working copy of the editor) or `Scripts\<LEVEL>_SCRIPT_<NN>_<name>.p`; a script is modified when its text differs from the
    exported file (project section) or from the decompilation of the original AMX (file), ignoring the header line and the
    block of hash names; unmodified scripts keep the original bytes, if none is modified the SCX is identical to the original
    (verified on PARIS1B with and without PRJ; changing `SetState(arg0, 800)` to 801 in CARVIER changes one byte of that AMX).
    A modified script that does not compile is an error (the file is then copied). `SCX_Compare`: same scripts, hashes and
    symbols; rebuilt scripts are reported.
  - **ZONE** (`TRAOD/ZONE/ZONE_Write.cpp`), phase 1: the extracted zone rewritten without the PS2 geometry (more than
    half of the file; GMX of PRAGUE4 61.3 -> 46.6 MB), to check in game that the PC version does not need it before
    rebuilding zones from Maya. What TRAOD_P4.exe reads (`mapZoneBindResidentZone`): header field 0 (0x20) = offset of
    the PS2 room table, still scanned by `mapZoneBindRooms` (written with one empty PS2 header per room, same order);
    object section (`mapBindMeshFile` / `mapBindMesh`: slot table, ZONE_OBJECT_INFO, command lists, collisions relocated
    by `colFixupObjectCollision`; PS2 batches of object meshes set to 0, DATA_PTR -> a 0 word); materials/textures and PC
    geometry have no absolute offsets (copied); Fakes linked list rebuilt. `ZONE_Compare` compares only PC data.
    Verified: TRAODLE re-export of the repacked PARIS1B gives an identical zone scene. PARIS1B with it crashed in game
    (2026-10-23): being isolated with the debug GMX variants (see below). Phase 2 (`ZONE_Scene.cpp`, when
    `Zones\<LEVEL>_Z<nn>.MA` exists): rooms, materials and textures from Maya. Rooms = Rooms-scene rooms (`roomHash`,
    the position = box centre, the values the RMX writer uses) whose group exists in the zone scene (name = room name or ending
    with `_<name>`); one element per mesh (one material per mesh, error otherwise); vertices in room space (world minus
    the room position), one per point/UV/color/normal combination, normals keep their length (original bytes), tangents and
    binormals recomputed from UV set 0, no vertex color -> white; one strip per element (always strips, even length,
    even offsets), vertex range and bounding box measured. Every element strip is padded like the originals (first index repeated twice in front, last index
    repeated twice at the end: `ZONE_BuildBlock`): the PC game draws adjacent runs with the same render states in ONE call (`SYS_DRAW_BATCH::Merge`: looks at the last 5 runs,
    same states, draw mode 4 / 5, index ranges adjacent, merged vertex range < 0xFFFE), so without the padding the junction between two elements made
    triangles between far vertices (seen in PARIS2D, rooms and objects); with two indices in front the parity of the strip does not change. `ZONE_BuildBlock` also
    decodes all the strips of the block as one and reports an error if its triangles differ from the sum of the elements (it detects the missing padding). Materials/textures built from scratch with only the used ones
    (`MAT_TEXTURES`, `MAT_TextureList.cpp`: one texture per image, originals reused by file); DoubleSided from the mesh
    `.ds` (material split per single/double sided): opaque single 0/0, opaque double blend 1 + DoubleSided 1 (most
    common in originals), transparency 3/0, additive 2/0, subtract 0/1; special materials recognized: SelfIlluminating
    0x94 (`.gi` <- file, TRAODLE's GLOW), Glass 0x9C (Arnold `transmission`, blend 2 = 68 of 107 originals). Rooms'
    materials and textures are merged by content with the objects' ones (`ZONE_MATLIST`). `ZONE_Compare` compares rooms
    as triangle sets (vertex position/normal/color exact, UVs with relative tolerance 1e-6 because TRAODLE
    writes them with 7 digits, material by content: record + slots used by the type). Remaining differences come from
    TRAODLE's export: DXT1 1-bit alpha transparency (blend 3) is not exported, Glass is a DiffuseBumpEnv network in
    Hardware 2.0 and has empty-source connections in Arnold, SelfIlluminating is not exported in Arnold, DiffuseEnv
    without env texture has no reflection link, blend 1 single sided cannot be told from 1/1. PRAGUE4.Z02 is equivalent.
    Fakes (`tagMAP_SCENERY`) from the groups with `fakeIndex` + `objectSlot` in scene order: position/scale from the
    transform, UserPad = `fakeIndex`, MeshN = `objectSlot` (must be a non-empty slot), NodeFlags 8 with `followCamera`
    else 4, Hash from `nodeHash` (TRAODLE), Min/Max = world box of the group's meshes without the `_Object_Collisions`
    layer (as in the originals); pRef 0. The PC game reads only pPrev/pNext, UserPad, pos, scl, NodeFlags bit 8 and
    MeshN (`mapZoneBindFakes`, `SYS_DRAW_CRP::CalculateFakes`), not rotation (warning if rotated), hash, box, pRef.
    `ZONE_Compare` ignores pRef and the sign of rot.y (0 / -0.0), box within 0.01. PARIS1C.Z00: 39 fakes identical.
    Objects (`ZONE_Objects.cpp`, shared code in the internal header `ZONE_Scene.h`): rebuilt from the zone scenes when
    they have TRAODLE's object mesh attributes (`meshIndex`; older scenes keep the original objects with a warning).
    Level-wide slot registry: every zone writes its non-empty slots of the extracted file plus the slots of its scene,
    each read from the first instance (root group with `objectSlot`: `_OBJ_`, `_IOBJ_`, `_FAKE_`, `_ITEM_`) in its own
    scene, otherwise in the scene of another zone of the level (TRAODLE exports each instance in one zone only; in the
    originals the copies of a slot in several zones have the same structure, geometry and info, only the vertex colors -
    zone lighting - of 156 meshes and some double sided materials differ). Groups without meshes = nodes (-2, -4 only
    with `.t`/`.r`, scale ignored with a warning), meshes grouped by `meshIndex` under the same node, ordered by
    `slotMesh` (the game addresses the meshes of a slot by position: `mapGetMeshLocalTrans`, `mapMeshGetNumNodes`),
    `meshHash`, `meshFlags`, `aliasHash` (only with ALIAS, else 1: `mapFindAliasMesh`), `nBroken`, `collisionMesh`
    + `collisionHash` (CollisionIndex: by meshIndex in the same source scene, also across slots - PARIS1C doors 55-63 use
    the collision of slot 54 -, otherwise a collision with that hash written in the zone, same slot first: the copies of
    a slot in different zones link different copies of the same collision, PRAGUE4 slot 70), `_EMPTY` groups with `meshBox` (23 meshes with PS2 geometry only, kept for the positions).
    Collisions: meshes in the `_Object_Collisions` layer, triangles in node space with the attribute of the face
    material (per-face `.iog[0].og[k].gcl`), sorted by attribute, TLIST one group per attribute (as in all 1629
    originals). Info box = vertices (collisions: triangles), copies (`BaseIndex`) for meshes whose PC block equals one
    already written (PC `AddMesh` draws the base), pPCData/pad 0 (pPCData is overwritten by `mapPlatformBindZoneData`).
    Slot box = union of the transformed info boxes, W of min = has collisions, W of max = collisions << 16 | meshes
    (all verified on the 11387 originals). Meshes outside the slots (`_ITEM_MESH_`) written after them.
    `ZONE_Compare` compares objects per slot: box and W, meshes in command order with their node transform, info
    (Hash, Flags, AliasHash with ALIAS, nBroken, box within 0.5, linked collision by content), geometry (through the base
    for copies) and collision triangles (within 0.1, reduced attributes); differences are classified as materials only,
    vertex colors only (counted, not an error: slot from another zone) or both. PARIS1C.Z00 objects identical;
    PARIS2G Z00/Z01 and PRAGUE4 (5 zones, Z02 equivalent): only the known material losses (Glass, DS) and a few
    meshes with another zone's vertex colors. Normal byte 0 (null normals of some originals) is kept (`NormalByte`).
    Debug options (environment variables): `TRAODLI_ONLY` / `TRAODLI_SKIP` = comma separated extensions to rebuild /
    not rebuild (`Z` = all zones); `TRAODLI_ZONE` = `repack` (phase 1 only, no Maya scene), `keeprooms` (keep the rooms' PS2 geometry) or `keepobjects` (keep the
    objects' PS2 geometry, relocated).
  Waypoint links (`links` of the `rmxType` 5 locators, the curves of the graph are ignored): `RMX_CompleteWaypointLinks` writes every link in both directions (union, only between existing waypoints; log with the number added) because the game completes the one-way links itself without a cost for the reverse link (`mapPathFinder::BindScriptFile`); more than 14 links in a waypoint is a warning (the format allows 1-14). `RMX_Compare` compares the links of each waypoint as a set completed in both directions (`WP_REF`).
  The scenes are read with `MA_SCENE` (`MA/MA_Scene.h`: generic reader of nodes, parents, every setAttr, connectAttr),
  not with the old `MA_Parse` (which does not read custom attributes). TRAODLE writes transform/locator TRS, mesh
  vertices and float attributes with `MA_Float` (shortest exact text, 7-9 digits), so floats read back are exact.
  Shared files kept identical to TRAODLE by `Tools/check_sync.py`: all `*_Struct.h`, `GetHashValue.cpp`,
  `hash_Functions.h`, `TRAOD/EVX/EVX_Messages.h`, `TRAOD/CLN/CLN_GetAttributeName.cpp`.
- **`<LEVEL>.GMX`** -> `GMX_RoundTrip` (test of the GMX reader/writer: read, rewrite to `<LEVEL>_TRAODLI\`, compare).
- **`.ma`** -> the scene flow below.
Output of the first two goes to `<LEVEL>_TRAODLI\` next to the input (e.g. in `TRAODLE\Release`).
Non-interactive modes for the level editor (no console prompt, no `pause`, no comparison, nothing written to `<LEVEL>_TRAODLI`): `TRAODLI.exe --build <level folder> <output>` (`Build_Level` -> `Import_Level(output)`): rebuilds every game file in the folder with its writer, copies the others, fails if `<LEVEL>.RMX` / `.EVX` cannot be rebuilt, writes the GMX, or the `.GMX.CLZ` when the output ends with `.CLZ` (`CLZ_Compress`, `TRAOD/CLZ/CLZ_Write.cpp`: uint32 size + zlib stream written by our own deflate - LZ77 + fixed Huffman, ~55% on INVENT, checked with Python `zlib`); `TRAODLI.exe --make <level folder> RMX EVX ...` (`Make_LevelFiles`) writes those game files into the level folder from the scenes / PRJ (a new project has only the sources).

GMX (`TRAOD/GMX/`, details in `GMX_Classes.h`): version always 3.6; file order is free except that the **resident**
files must come first, contiguous from offset 0, with Size rounded to 2048 (`sysWadLoadResident` in Debug.elf reads
sum(Size) bytes in one go and `sysWadFileLoadFile` returns pointers into that block). `GMX_IsResident` reproduces the
originals' choice (verified on all 2242 files of the 49 unmodified GMX): level RMX/SCX/CLN/EVX/CBH + character and object
CAL/TMT; not CHR, ZONE, cutscene files (`<ACTOR>_<CUTSCENE>`, cutscene = name of a CAM/POS/XXX), `_DLG`, `.N`, `.3`.
The GMX also gets the hidden `reGMX_filelist` (XOR "GMXReGMX", one string per line, exact size, last entry): file names
plus every string hashed by any writer, read back by TRAODLE (`AOD_AddLevelNames`) to recover the names. 8 GMX in
`TRAODLE\Release` (PARIS1, PARIS2E/2G/2_1/2_2/2_3, PRAGUE3, CS_10_8, `nResident` 0 or unaligned offsets) were repacked
by a modding tool: not byte-reproducible, the writer rewrites them in the standard layout. Verified: GMX mode byte-identical
on PARIS1B/PRAGUE4/CS_6_21A; level mode equivalent; TRAODLE re-export of the rebuilt PARIS1B gives identical scenes.

Scene flow (see `TRAODLI.cpp`): `MA_Parse` reads the scene into `MA_IMPORT`, `MA_LinkNodes` resolves the hierarchy, then every Maya **layer** is dispatched by name:
- `MSH_*` -> `Export_MSH` (AoD Remastered mesh)
- `<LEVEL>_Z##_ROOMS` -> `Export_ROOMS` (room geometry of a ZONE, `<LEVEL>.Z##.Rooms`)
- `<LEVEL>_Z##_OBJECTS` -> `Export_OBJECTS`
- layers containing `COLLISIONS` (name `<LEVEL>_Collisions`) -> `Export_COLLISIONS` (`<LEVEL>.CLN`, octree rebuilt by `CLN_Write_Collisions`)
- layers containing `BOUNDING_BOXES` / `COLLISIONS_OCTREE` are skipped.
Level names are validated against the list in `TRAOD/ZONE/isValidZoneName.cpp`. Output goes to `<LEVEL>_TRAODLI\`
next to the level folder when the `.ma` is in a subfolder of a TRAODLE level (`<LEVEL>\Collisions\<LEVEL>_...MA` with
`<LEVEL>.RMX`/`.CLN` in `<LEVEL>\`), otherwise to a folder named after the `.ma` next to it. The old parser upper-cases
every name. Pass paths with backslashes to the `.ma` mode (`TRAODLI_IO_Init` splits on `\`).

**Goal**: a complete importer, i.e. rebuild playable AoD levels (`.GMX` with all its files: RMX, ZONE, CLN, EVX, SCX,
CBH, CAM, ...) from the scenes and text files exported by TRAODLE, so that levels can be edited in Maya and put back in
the game. The plan, in order, is in section 10 of `HANDOFF_TRAODLE.md` (port structs -> GMX writer with byte round
trip -> one writer per format validated by round trip -> Small compiler for the scripts). A future level editor would be
built on top of TRAODLI's readers/writers (WorldEdit has no sources: functional reference only).

**Read `HANDOFF_TRAODLE.md` before changing the importer**: it lists how TRAODLE writes the Maya scenes (names, layers, attributes, units), what information is lost or raw in the export, and the current mismatches between TRAODLI's expectations and TRAODLE's output.

## Relationship with TRAODLE (authoritative format knowledge)

TRAODLE is the reference for every file format. All 16 `TRAODLE/TRAOD/<FMT>/<FMT>_Struct.h` (plus `GetHashValue.cpp`,
`hash_Functions.h`) are kept here as **identical copies at the same relative paths**: never edit them in TRAODLI; change
them in TRAODLE and copy them again (`Tools/check_sync.py` lists the files that differ, `--copy` updates them). Data
that only TRAODLI needs goes in TRAODLI classes (e.g. `CLN_TLIST_BUILD` in `CLN_Write_Collisions.cpp`). Also in TRAODLE:
- `CLAUDE.md`: export flow, Maya/FBX conventions, testing notes.
- `TRAODLE/TRAOD/Reference/Tools/`: original developers' tool sources (AnimAPI, EditorToGame, GMX Masher, ScriptProducer, CollisionProducer, map_msg.h, effects.fsc, ...) cited by the `[SRC]` tags.
- `TRAODLE/Resources/AoD_Names.txt`: original names of rooms, nodes, meshes, event groups, object templates and effect templates (hash = `GetHashValue` of the name), looked up through `AOD_Names.h`.
- `TRAODLE/TRAOD/Reference/ProView/Debug.elf` (PS2 dev build with types) and `TRAODLE/TRAOD/Reference/PC/TRAOD_P4.exe` +
  `.PDB` (PC game with symbol names): the ground truth for how the game reads the data. `TRAODLE/Tools/Analysis/`
  has the scripts to dump types and disassemble functions (see its `README.txt`).
- `TRAODLE/Release/<LEVEL>.GMX` (original levels), `TRAODLE/Release/<LEVEL>\` (extracted files and TRAODLE's scenes) and
  `TRAODLE/Release/<LEVEL>.log` (original WorldEdit export logs): the test data.
Never depend on `TRAODLE/TRAOD/CHR/Reference_TRAODAE/` (git-ignored, may be deleted); everything useful from it was
copied into `TRAODLE/TRAOD/Reference/`.
TRAODLE's FBX output is currently disabled (`DISABLE_FBX_EXPORT` in `TRAODLE.cpp`): the **MA files are the reference**
scenes for the importer.

## Build

Single-project solution `TRAODLI.sln` -> `TRAODLI/TRAODLI.vcxproj`. There are no tests or linters.

```
MSB=$("/c/Program Files (x86)/Microsoft Visual Studio/Installer/vswhere.exe" -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | head -1)
MSYS2_ARG_CONV_EXCL='*' "$MSB" TRAODLI.sln /p:Configuration=Release /p:Platform=x86 /m /v:minimal
```

- Toolset v141 for all configurations; only **Release|Win32** has `_CRT_SECURE_NO_WARNINGS` and the absolute include dir `D:\AoD\C++\VISUAL C++\TRAODLI\TRAODLI`.
- Every `.cpp` must `#include "stdafx.h"` first (PCH created by `TRAODLI.cpp`).
- New source files must be added to both `TRAODLI.vcxproj` and `TRAODLI.vcxproj.filters`: from `TRAODLI\`, run
  `mayapy ../Tools/add_to_project.py <paths>` (filter chosen from the path, missing filters created).
- The exe is `Release\TRAODLI.exe`; it ends with `system("pause")`, so run tests with stdin from `/dev/null` (log file
  in the current directory: run from `Release\` and delete it). TRAODLE asks mode and renderer on stdin:
  `printf '1\n1\n\n' | TRAODLE.exe 'D:\...\X.GMX'` (backslash path); a full level export takes a few minutes.
- `Striper/` is a third-party triangle stripifier (keep as is).

## Working rules (same as TRAODLE)

- Talk to the user in **Italian**; code comments and commit messages in Italian too.
- **Never commit** (git) without the user's explicit permission. Don't keep log files in the project.
- Don't run long regressions on all levels unless asked: test on a few levels (e.g. PARIS1B, PRAGUE4, CS_6_21A).
- When TRAODLE has to change to export something the importer needs, change TRAODLE (same rules) and update its
  `CLAUDE.md` and `HANDOFF_TRAODLE.md`.

- **Encoding**: many sources are ISO-8859-1 (Latin-1) with Italian accents in comments, all with CRLF. Tools that write UTF-8 corrupt the accents into U+FFFD: check `file <path>` before/after editing; edit Latin-1 files with a script that reads/writes `latin-1` and CRLF, or with `sed -b`. New files: plain ASCII + CRLF. Watch for a missing final CRLF (`git ls-files --eol` shows `w/-text`). Never use
  `sed -i` (msys sed rewrites CRLF files as LF, vcxproj included): use a Python (mayapy) script that reads and writes
  bytes. The Write tool creates LF files without the final newline: convert them to CRLF afterwards.
- In the Bash tool, here-docs and `\\` escapes may be altered: write helper scripts to files instead of inline here-docs when they contain backslashes or `\n`.
- **Testing**: run test exports/imports only on drive D: (e.g. `TRAODLE\Release` and `TRAODLI\Release`), never copy levels to the C: scratchpad (SSD). TRAODLE's `Release` folder holds the extracted test levels (`<LEVEL>\`) and the original game files (`<LEVEL>.GMX`).
- **Round-trip check**: the best validation is export with TRAODLE -> import with TRAODLI -> compare the produced file with the original (byte or field level) or re-export it with TRAODLE.
- Maya 2016 and 2025 are installed: `"C:/Program Files/Autodesk/Maya2025/bin/mayapy.exe"` can open MA/FBX headless (load `mtoa` first for ZONE scenes with Arnold materials). mayapy is also the Python available for helper scripts (there is no standalone Python).

## Script compiler (Small 2.x, `TRAOD/SCX/SMALL_*.cpp`)

The user decided that TRAODLI recompiles scripts from the decompiled `.p` written by TRAODLE
(`TRAODLE/TRAOD/SCX/AMX_Decompile.cpp`), not from the `.amx`/`.asm`, with a Small 2.x compiler written here (the source of
the original compiler is not available: the code generation was rebuilt from the patterns of the 131 shipped scripts, 98
distinct `.amx`). The `.p` contains every data cell (2D arrays `g_X[rows][cols]`, `// unreferenced` variables, exact floats,
`#pragma ctrlchar '^'`, `!` packed strings); types are deduced, see its disclaimer. The data section is laid out exactly
like the original (globals `g_XXXX` at the address in their name, string literals in the gaps in order of appearance,
packed strings MSB first with a terminator cell, 2D arrays = row offset vector (offset relative to the vector cell itself)
+ rows), because scripts pass data addresses as plain numbers: a layout shift breaks them silently.
- `SMALL_Parse.cpp`: lexer + recursive descent parser of the dialect printed by the decompiler (native with `&aN` reference
  parameters, const, globals/locals, `public`/`func_XXXX`, if/while/do/for/switch/break/return, `!!x`, parenthesised
  `&&`/`||` kept as separate chains: `SM_EXPR.paren`). `SMALL_Compile.cpp`: int/float type inference by unification
  (float operators become calls to the natives floatadd/floatsub/floatmul/floatdiv/floatcmp), data layout, code generation,
  peephole optimizer (rules calibrated on the originals, see comments: push/pop fusion, compare+jzer fusion, `lidx`,
  `push.c`/`push.s`/`push.adr`, `zero.s`, ...) and AMX assembler (compact flags 4, publics sorted by name, natives in order
  of first use, `halt 0` first, code padded to 16 bytes, `stp` = `hea` + 2048). Natives with reference parameters (printf and
  similar variadics, SelectNearestWaypoint, ...) receive the address of the variable or a temporary `heap` cell for values.
  Known conventions copied from the originals: `while (true)` has no test, do-while = test, `jzer exit`, `jump top`; `x[i] = x[i]
  op const` reuses the address in PRI; constant row of a 2D array = `const.pri base; push.pri; load.i; pop.alt; add`, variable
  row = `idxaddr; move.alt; load.i; add`.
- `SMALL_Test.cpp` (debug, `TRAODLI.exe <script>.p`): compiles the `.p`, compares tables, data and code with the `.amx` next to
  it (`TRAODLI_SMALL_VERBOSE=1` prints the first difference with context) and decompiles the result again to compare it with
  the `.p` (round trip); `TRAODLI.exe <script>.amx` rewrites the `.p` with the current decompiler (names from the existing
  `.p`). Results on the 131 scripts of TRAODLE\Release: data section byte-identical in 127, code identical in 88, round trip
  identical in 93; no compile errors. The other differences are in the long tail of code generation details (second
  implicit epilogue after a final if/else, some operand orders) and in the decompiler output itself (e.g. small integers
  printed with a wrong type, a declared but unused array): the recompiled code is equivalent
  but not byte-identical.
- **Used by the SCX writer** (`TRAOD/SCX/SCX_Write.cpp`), which recompiles only the scripts whose source changed, so the
  imperfections above never touch unmodified scripts.
- The decompiler (shared file, TRAODLE) was changed to make the `.p` recompilable: `return 0;` printed only for the
  `zero.pri; stack N; retn` form, `!!x` kept (conversion to bool), `do { } while` recognized (a `while (true)` loop ending
  with `if (!x) break;`), pending call results held by `move.alt` are not flushed as statements, `zero`/`zero.s` flush pending
  calls first, native prototypes mark reference parameters with `&aN`.
- Not supported yet: `continue`, compound assignments, reference parameters of user functions that are never written (the
  decompiler prints `&argN` only for written ones). The 24 camera scripts (flags 0, not compact in the originals) are
  compiled in the compact format like the others.
- References: `TRAODLE/TRAOD/Reference/Tools/Libs/SmallC` (AMX runtime, opcodes, header) and `Tools/ScriptProducer` (how the SCX
  is built), TRAODLE's `TRAOD/SCX/` (AMX reader, disassembler, decompiler, natives).


## Architecture

- `MA/`: Maya ASCII parser (`MA_Parse*`, nodes: transform, mesh, camera, layer, material, shadingEngine, groupId/groupParts, connectAttr) and mesh processing (triangulation, strips, tangents, vertex optimization).
- `TRAOD/<FMT>/`: structs (copies from TRAODLE) and writers per game format (`CLN`, `MSH`, `ZONE` from the MA scenes;
  `GMX` reader/writer/compare; `LEVEL` level import and writer table).
- `AOD_HashNames.*`: `AOD_Hash(name, uppercase)` = `GetHashValue` + registration of the string for the `reGMX_filelist`.
- `TEXTURE/`: image loading (TGA, DDS, PNG/BMP/JPEG/TIFF/GIF through Windows Imaging Component), DXT1/DXT3/DXT5
  compressor and decoder (decoder formulas identical to TRAODLE's `Texture_DXT1toRGB`/`Texture_DXT3toRGBA`), resize
  and mipmaps. Used by the CHR writer, meant for the ZONE writer too.
- `TRAOD/MAT/`: game materials from Maya node networks, shared by the CHR and ZONE writers (`MAT_Network.cpp` reads the
  networks, `MAT_Texture.cpp` composes/encodes images and reads TRAODLE's original textures - `MAT_ReadOriginal`: DDS
  with TRAODLE's header convention, X size at offset 12; `MAT_OriginalTexture` - and `MAT_TextureList.cpp` holds the
  one-texture-per-image list)
  (`MAT_Functions.h`: game material types from the TRAOD_P4.exe dispatcher, blend index, texture types, the networks
  TRAODLE writes). For ZONE files the material and texture lists must be built from scratch with only the used ones,
  and DoubleSided comes from the Maya mesh (`.ds`; a material shared by single and double sided meshes is split; single
  sided = blend 0 and DoubleSided 0, see TRAODLE's `CheckDoubleSided`) (user decisions).
- `MATH/`: vector helpers. Globals and IO class in `Classes.h` / `TRAODLI_IO_Init.cpp`.
- Logging: `msg(msg::TGT::FILE_CONS, msg::TYP::WARN) << ...` (`OutMsgInterface.h`), like TRAODLE.

## Zones and collision sets through the PRJ (2026-11-05, user decision)
The level project `<LEVEL>\Project\<LEVEL>.PRJ` has `zone <id>|<scene>|<group>|<loaded>` and `colset <id>|<scene>|<group>|<loaded>` lines (`PRJ_LINK`, `PRJ_PROJECT::zones` / `col_sets`, `TRAOD/PRJ/PRJ_Project.*` identical in TRAODLE / TRAODLI / editor): the ID is bound to a scene and a group of that scene, whatever its name. TRAODLE exports each zone as a group `<LEVEL>_Z<nn>` (rooms, objects, fakes and items inside it) and each collision set as a group `<LEVEL>_CollisionMap_Set<N>` with the mesh `<LEVEL>_CollisionMap_Set<N>_Mesh` as child, and writes the links at the end of the export (`Export_LevelProject`). TRAODLI builds the CLN (`CLN_Write`) and the zones (`ZONE_Scene.cpp`, `ZONE_Objects.cpp`, `RMX_Write.cpp`) only from these links: nothing outside the linked groups enters the level; no fallback to the old name based detection (levels must be re-exported). See the editor's CLAUDE.md for the editor side.

## Zone from scratch (2026-11-05, user request)
`ZONE_Write` no longer needs `<LEVEL>.Z<nn>`: without the file (`scratch`) it starts from an empty `ZoneFile` (header `ZONE_ID` 0x20) and takes everything from the scene linked to the zone in the PRJ (`ZONE_FromScene`: rooms, materials / textures, PC geometry, fakes); with no original data (`orig_meshes` empty) the zone has NO objects (object section with 0 slots, 0 meshes: `out.objects` true, empty). `Build_Level` (`Import_Level`, build mode) adds to the file list `<LEVEL>.Zxx` of every assigned zone link and `<LEVEL>.CLN` when a collision set is assigned, even if the files are not on disk, so `--build` writes them (checked on a new project: GMX of 4 files RMX, EVX, CLN, Z00 without the two files on disk; the Z00 re-exported by TRAODLE gives 1 room, 6 meshes, 2 materials: floor and ceiling share the same cyan texture, merged by content). `--make <folder> Z00` also works. Not done: objects / fakes / slots numbering across zones (a zone from scratch has none), the playing character (CHR / CAL stay the user's files).

- `--build`: for every `Characters\*.MA` of the project `<NAME>.CHR` is built from the scene even if the file is not in the level folder (`Import_Level`).

- `TRAODLI.exe --chr <level folder> <NAME> <file.CHR>`: writes the CHR of `Characters\<NAME>.MA` (used by the editor to give TRAODLE the skeleton for the CAL export).
- `<LEVEL>.SCX` from scratch (`SCX_WriteScratch`, `SCX_Write.cpp`): when the level folder has no `<LEVEL>.SCX` but has script sources, `--build` / `--make SCX` writes one: sources = `Scripts\*.p` plus the project sections `script <name>.p` (the project text wins), sorted by name; each is compiled with the Small compiler, the SCX_ENTRY hash is `AOD_Hash` of the full script name, the block is the AMX followed by `stp` zero bytes, and each script gets symbols {owner hash, entry hash}: the owners listed in the PRJ section `script_owners` (names or 0xHASH) or, without a line, the hash of the script name (the part after `_SCRIPT_<NN>_`, e.g. CARVIER = the `script` attribute of the nodes). A source that does not compile is an error. Checked on PARIS1B (SCX deleted, Scripts copied): same size (36864 bytes), same entry sizes and same owners as the original with the index; the entry hashes differ (the originals are not derivable). `Import_Level` adds the SCX to the build when the level has sources.

- Compact AMX only when smaller (user report: any edit of PARIS5_4_SCRIPT_03_zone5_master__lava_cam_1_trig, a camera track with 9000 data cells, made the script stop working in the game; found 2026-11-08): `COMPILER::Assemble` always wrote compact AMX (flags 4), but for data with many 32 bit floats the compact image is BIGGER than the expanded one (44199 vs 38004 bytes); the game's loader expands the compact encoding in place from the end of the expanded memory, so a compact image larger than `hea` overwrites the header and the script is corrupt. The originals use flags 0 (size = hea) in 24 of the 150 scripts checked, mostly camera / flyby scripts. Now the compact encoding is used only if it is smaller than the expanded image: flags and `size` match the original in all the scripts compared and the unmodified lava_cam_1_trig compiles byte-identical to the original AMX (the one change `playLockOutControlAMX(1, 0)` -> `(0, 0)` differs in exactly one instruction).
- Water (2026-11-08): the `_UNK1` / `_UNK2` locators are no longer read; `RMX_WATER` position (`Xpos`) and scale (`Xscal`) = centre and half size of the `_BOX` vertices (after the `_BOX` t / s). `RMX_Struct.h` fields renamed as in TRAODLE (X1..Z2 -> Xpos..Zscal). Checked on PARIS3: all 42 waters = box; originals differed from the box in 6.

## AWD audio library (2026-11-11, `TRAOD/AWD/AWD_Audio.*`, used by the level editor; not yet by TRAODLI.exe)
`AWD_Read / AWD_Write / AWD_Pack` (the .AWD.CLZ uses an own inflate for reading and `CLZ_Compress` for writing), ADPCM `AWD_DecodeMono / Stereo`, `AWD_EncodeMono / Stereo`, `WAV_Read / WAV_Write`, `AWD_Extract` (AWD -> WAV files + text) and `AWD_Rebuild` (files + text -> archive parts). Format and the PRJ section "audio": see the header and TRAODLE's CLAUDE.md (AWD sections). Verified: extract + rebuild is byte identical for PARIS1, PARIS1A, PARIS1B. Scratch test harnesses: D:\AoD\_claude_tmp\awdlib (t_awd.cpp, t_edit.cpp).
AWD library, update (2026-11-11): the project files are WAV with the ORIGINAL ADPCM (private tag 0xAD01, no `_original` folder; `WAV_WriteAdpcm`, `WAV_ReadAdpcm`, `AWD_ReadSound`, `AWD_DecodeFile`, `AWD_ImportWav`), PRJ section `TRAODAUDIO 2`; external PCM WAVs are converted with `AWD_ImportWav`. Extract + rebuild still byte identical for the three levels.

- 2026-11-19: the RMX_PS2_ROOM_OBJ nodes (list 10, static objects of the ZONE) and their `_OBJ_<slot>_<n>` groups are no longer exported / imported: the PC game does not render them (same meshes are baked in the room meshes: 2965 of 2965 static object meshes of 6 levels are contained in a room mesh; TRAOD_P4.exe draws only rooms, Fakes, RMX_OBJECT objects, characters; confirmed in game on PARIS1B). TRAODLE: `RMX_Read.cpp` (no PS2OBJ locators, no `_PS2_room_objects` layer), `ZONE_Read_Instances` (static instances only counted, slot kept "used"). TRAODLI: `RMX_Write.cpp` skips `rmxType` 10, `ZONE_BuildObjects` writes the original slots found in no scene empty (warning only for slots of RMX_OBJECT nodes). The slot numbering of the interactive objects and the Fakes does not change (empty slots keep their index).
- Portals (user decision 2026-11-20, supersedes the sentences above about the automatic portal and `closedRooms`): TRAODLI does NOT create portals any more and no longer reads `closedRooms`: `RMX_Write` writes only the portal nodes of the Rooms scene (`rmxType` 4 / `_PORTAL_` quads). `RMX_AutoPortal` stays as a function used by the Level Editor (Add new node on the Portals tab, Auto-generate portals), which creates the portal nodes in the scene. A new room without portals has none in the RMX until the editor creates them.
