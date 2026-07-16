# seiscomp-slab2-plugin

A [SeisComP](https://github.com/SeisComP) plugin that provides a **Slab2 depth-lookup backend** using USGS Slab2.0 depth-contour BNA files. It implements the `DepthLookup` interface introduced in seiscomp/common and can be used by any SeisComP module that supports that interface (e.g. scautoloc).

Inside a Slab2 zone the plugin returns the interpolated slab depth. Outside all zones it falls back to a configurable constant depth. For dual-seismicity regions (shallow crustal layer above a subducting slab) the plugin returns both depths as candidates so the locator can evaluate each independently.

## Requirements

- SeisComP ≥ 5.x with the `DepthLookup` interface available in seiscomp/common
- C++17 compiler
- CMake ≥ 3.14

## Building

```bash
git clone https://github.com/comoglu/seiscomp-slab2-plugin.git
cd seiscomp-slab2-plugin
mkdir build && cd build
cmake .. -DSEISCOMP_ROOT=/opt/seiscomp
cmake --build .
cmake --install .
```

`SEISCOMP_ROOT` defaults to `/opt/seiscomp` if not set.

The build installs:
- `$SEISCOMP_ROOT/share/plugins/slab2depthlookup.so`
- `$SEISCOMP_ROOT/etc/descriptions/global_slab2depthlookup.xml`

## Data

The plugin reads USGS Slab2.0 depth-contour BNA files organised as:

```
<directory>/<depth_km>/<zone>.bna
```

For example: `.../020/sunda.bna`, `.../040/sunda.bna`, …

The recommended location is `$SEISCOMP_ROOT/share/spatial/vector/slab2`, which is also used for slab display in scolv and scmv — so no duplicate data is required if the display files are already installed.

Slab2.0 data (Hayes et al., 2018) at 20 km intervals covering 30 subduction zones is available from the SeisComP spatial data package.

**Important**: BNA polygon vertex counts must be positive. If your BNA files have negative counts in the header (e.g. `"sunda 020 km","rank 1",-3566`) run:

```bash
find /path/to/slab2 -name "*.bna" \
  -exec sed -i 's/,-\([0-9]*\)$/,\1/' {} \;
```

Negative counts cause `GeoFeature::contains()` to always return false.

## Configuration

### global.cfg

```ini
plugins = ${plugins}, slab2depthlookup

depths.slab2.directory = @DATADIR@/spatial/vector/slab2
depths.slab2.fallback  = 10    # depth (km) outside all slab zones
```

### scautoloc.cfg

```ini
autoloc.depthLookup = Slab2
```

### Config parameters

| Key | Type | Default | Description |
|-----|------|---------|-------------|
| `depths.slab2.directory` | path | — | Root directory of Slab2 BNA files (required) |
| `depths.slab2.fallback` | double | 10 | Default depth (km) outside all slab zones |
| `depths.slab2.maxFallback` | double | 1000 | Max depth (km) outside all slab zones |

## How it works

On startup the plugin scans `depths.slab2.directory` for subdirectories named by depth (e.g. `020`, `040`, …) and loads each BNA file as a depth-contour polygon. At query time it searches from the deepest contour inward to find the slab depth at a given location.

```
Query (lat, lon)
  ├── Inside a Slab2 contour zone?
  │     └── YES → return slab depth
  └── NO  → return depths.slab2.fallback
```

Log output on startup:
```
[info/DepthLookupSlab2] DepthLookup/Slab2: loaded 531 BNA files across 30 zones from /opt/seiscomp/share/spatial/vector/slab2
```

Log output at query time (debug verbosity):
```
[debug/DepthLookupSlab2] DepthLookup/Slab2: (40.90, 142.68) → zone 'kuril' at 40 km
[debug/DepthLookupSlab2] DepthLookup/Slab2: (40.90, 142.68) maxDepth → zone 'kuril' 640 km
```

## References

Hayes, G.P., Moore, G.L., Portner, D.E., Hearne, M., Flamme, H., Furtney, M., & Smoczyk, G.M. (2018). Slab2, a comprehensive subduction zone geometry model. *Science*, 362(6410), 58–61. https://doi.org/10.1126/science.aat4723

## License

GNU Affero General Public License v3.0 — see [LICENSE](LICENSE) for details.
