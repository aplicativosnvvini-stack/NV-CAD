# NV-CAD roadmap

Native C++/Qt6 engine; English commands; ZWCAD/AutoCAD contextual aliases and options; exact UTM coordinates. No command declared complete without behavioral tests.

1. Command UX: aliases, contextual options, keyboard confirmation, history, F12 dynamic input, complete PLINE/LINE/CIRCLE/ARC, OSNAP, selection windows and grips.
2. CAD editing: OFFSET/TRIM/EXTEND, MOVE/COPY/ROTATE/MIRROR/SCALE, FILLET/CHAMFER, PEDIT/JOIN/EXPLODE, COPYBASE/PASTEORIG, undo/redo.
3. Documents: DXF read/write, layers, properties, colors, line types, blocks, text, dimensions, hatch, tabs, autosave, PDF plotting and layouts. DWG later.
4. UI: compact ribbon, auto-hide palettes, configurable aliases, F2/F3/F7-F12, splash.
5. NV-TOPO after core CAD validation: TXT/CSV points, SIRGAS2000 UTM, KML, vertex labels, analytical arc areas/perimeters, azimuths, radius/development, subdivision/unification, coordinate tables, memorials, plants.

Each stage: geometry and interaction regression tests, Windows build, user validation. Existing partial functionality is not full compatibility.
