ATM exporter for 3ds Max
------------------------

`atm_export_max.py` exports geometry from 3ds Max straight to an `.atm` model (see ATMFormat.md at the repo root).
It needs 3ds Max 2022 or later (Python 3 and pymxs; the dialog uses PySide6, or PySide2 on older versions).
It was written against the format and the engine's loader without a copy of Max to hand, so **treat the first few
exports as a test**: open them in ModelConverter and check they look right before relying on it.

### Running it

Scripting > Run Script..., pick `atm_export_max.py`. A dialog opens; choose the file, tick what you want, press Export.
The options are remembered between runs. Warnings (missing textures, unsupported formats, odd materials) are shown when
the export finishes and also printed in the MAXScript Listener.

To put it on a toolbar, make a macro whose body is `python.ExecuteFile @"<path>\atm_export_max.py"`.

### What it exports

- **Objects:** the selected geometry (or all visible geometry), with modifiers applied, merged into one model.
  Bones, biped parts and particle systems are skipped.
- **Sub-models by name:** objects whose names end `_LOD1` become the medium level of detail, `_LOD2` the low one,
  and `_Collision` (or `_Col`) the collision model. Everything else is the main model. The two LOD distances in
  the dialog say where the game switches to each (in game units, i.e. after the scaling below).
- **Normals:** Max's own (smoothing groups and Edit Normals).
- **UVs:** map channel 1. **Vertex colours** (optional): map channel 0, with alpha from channel -2.
- **Materials:** one per Multi/Sub-Object sub-material actually used (at most 255). Standard and Physical materials
  are understood: diffuse/base colour and map, opacity (an opacity or cutout map gives cut-out alpha, a plain opacity
  below 100% gives see-through alpha), two-sided, self-illumination/emission, specular level and glossiness, a
  Normal Bump map's normal map, and a specular level / reflectivity map. Objects with no material use their wire colour.
- **Textures** are embedded in the model (png, jpg, tga, dds or bmp - the formats the game can load). Several
  materials using the same diffuse texture share one copy.
- **Compression:** zlib, as ModelConverter's 'compress' option.

### Coordinates

The engine is Z-up, like Max. By default positions are converted to metres from the scene's system units and X is
mirrored with the triangle winding reversed - exactly what ModelConverter's FBX import does, so a model exported from
ModelConverter as FBX, edited in Max and exported with this comes back the same size and way round. 'Unchanged, as
the old .3ds import' writes Max's coordinates as they are instead (note the old .3ds import also scaled by 0.0035).
'Pivot of the first object' puts the model's origin at that object's pivot, in its orientation.

### Not exported

Animation (keyframes or skinning), turrets, wheels, attach points, effects and lighting channels. Load the exported
model into ModelConverter to add those and save it again from there.

### Testing without Max

`test_atm_writer.py` writes test models, reads them back with a reader that follows the engine's loader, and runs
the Max-side code against a stand-in for pymxs. Any Python 3 will do:

    python test_atm_writer.py <output folder> [existing .atm files to check the reader against]
