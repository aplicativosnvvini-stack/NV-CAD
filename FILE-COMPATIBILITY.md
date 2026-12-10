# NV-CAD 2.3 file compatibility

- Open ASCII DXF directly; LINE, POINT, CIRCLE, ARC, LWPOLYLINE, legacy POLYLINE and basic TEXT/MTEXT. XY and point Z, line endpoint elevations, polyline vertex Z (native storage), bulges, layer colors and flags. 2D model space only. No CRS transformation.
- DWG import invokes the separate GNU LibreDWG dwg2dxf executable locally. Run Install-LibreDWG.ps1 using PowerShell or download the upstream Windows archive and extract to LibreDWG alongside NVCAD.exe. The converter is not linked into NV-CAD or redistributed in this package. Upstream: https://github.com/LibreDWG/libredwg/releases (GPLv3+).
- DXF and DWG originals are protected; save the imported geometry to a new .nvcad or .dxf. Imported drawings may omit entities; review the import report. Block INSERT, DIMENSION, SPLINE, HATCH, non-planar OCS, paper space, full MTEXT formatting, exact text alignment, binary DXF, custom linetypes and advanced properties are not fully supported. No DWG write. 3D polyline DXF round-trip is not supported yet; prefer native .nvcad to retain Z values.
- Test UTM round trip, polyline bulges, Z and invalid-file handling using --test-commands.
