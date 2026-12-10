# Command compatibility audit — 2D native engine

References: Autodesk official LINE/CIRCLE training, RECTANG, COPY, MOVE, AREA and ZOOM command documentation. ZWCAD-specific comparison and interactive parity validation remain open.

| Command | 1.7 implementation | Remaining |
|---|---|---|
| LINE | chained lines, C/U, numeric distance | cursor/ortho distance validation, grouped undo |
| PLINE | mixed segments, A/C/U/L, angle/center/direction/radius/second point | widths, complete arc option combinations |
| CIRCLE | center radius, D, 2P, 3P | TTR, accurate alternate previews |
| RECTANG | opposite corners, D, R | area, chamfer, fillet, width, elevation/thickness |
| COPY | preselection, displacement, mode, multiple placement, exit/undo | array and detailed undo transaction tests |
| MOVE | preselection, displacement | selection methods, preview |
| ERASE | preselection and delete | window/crossing, selection keywords |
| ZOOM | extents, previous, window, center, relative scale | full realtime, object, dynamic, view history |
| AREA | polygon points | object, perimeter, add/subtract, curved analytical area |
| DIST | two points | delta, angle, multiple points |
| POINT | single point | point styles, repeated placement |
| OSNAP | settings and partial snap modes | remaining modes and curved intersections |
| GRID/ORTHO | toggles | settings, spacing |
| UNDO/REDO | snapshots | groups, marks, full command transactions |

Build success alone is not proof of command fidelity. Automated sequence tests and manual comparison required.
