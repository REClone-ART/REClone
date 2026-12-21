# Command guide

Start with the [build steps](../../README.md#requirements). Run examples from the repository root. See [offline resources](OFFLINE_METADATA.md) for the bundled options and examples without downloads.

For local assets, see [legacy skeletal meshes](LEGACY_SKINNING.md), [RE3 RT meshes and materials](RE3_RT_MODELS.md), [RT shader directories](RE3_RT_MODELS.md#inspect-a-master-material) and [directory inspection](LEGACY_DIRECTORIES.md). For RE3 RT animation, see [standalone motion](RE3_RT_MODELS.md#sample-a-standalone-motion) and [list slots and multipart poses](RE3_RT_MODELS.md#sample-a-list-slot-and-pose-parts). For motion, rendering and audio lookups, see the [asset inspection guide](ASSET_TABLES.md).

See [static model inspection](RE2_STATIC_MODELS.md) for legacy RE2 and RE3 mesh and material pairs. Use [TEX.34 documents](RE2_TEXTURES.md#tex34-arrays-and-companions) to check arrays, compare companions and replace encoded levels.

### Display help

On Linux

```bash
./build/apps/cli/reclone --help
```

Windows with a single-configuration Ninja build

```powershell
.\build\apps\cli\reclone.exe --help
```

### Compare game formats and verify installed files

```bash
reclone resource formats
reclone resource formats --game re3rt
reclone reference verify --bundled
reclone reference inspect --bundled --game re4 --lookup via.Transform
```

See [format profiles](FORMAT_PROFILES.md) for all 18 keys, unresolved versions, available tables and the limits of binary support.

### Identify game candidates and inspect rendering inputs

```bash
reclone metadata games
reclone metadata config --game RE3
reclone metadata identify --resource-version 1905100741
reclone metadata identify sample.clip.34
reclone metadata render --game RE3 --pass ADeferredSkinning
```

See [game resources](GAME_RESOURCES.md) for header checks, ambiguous versions and game-specific behavior, enum and timeline lookups.

### Inspect a scene

```bash
reclone scene inspect sample.scn.20 --profile re3-legacy --bundled --json
reclone scene inspect sample.scn.20 --profile re3-legacy --fields
reclone scene inspect sample.scn.20 --profile re3-legacy --graph
reclone resource inspect sample.scn.20 --profile re3-legacy --stm /path/to/stm --scene --fields
```

Use `--bundled` for [class and CRC checks](RE3_SCENES.md). Use `--fields` to run those checks and [read the values stored in the scene](RE3_SCENE_FIELDS.md).

### Inspect the bundled RE3 references

```bash
./build/apps/cli/reclone reference inspect --bundled --profile re3-legacy --lookup via.Transform
```

See the [offline import instructions](RE3_REFERENCES.md) for the ZIP and expected results.

### Inspect a mounted resource

```bash
./build/apps/cli/reclone resource profiles
./build/apps/cli/reclone resource deps path/to/animation.motbank.3 --profile re3-legacy --stm /path/to/natives/stm
./build/apps/cli/reclone resource list --profile re3-legacy --stm /path/to/natives/stm --limit 10
./build/apps/cli/reclone resource inspect escape/userdata/system/gamerankparameterdata.user.2 --profile re3-legacy --stm /path/to/natives/stm
```

See the [resource guide](RESOURCE_MOUNTS.md) for PAK mounting,
candidate names, digest checks, dependency tracing and output restrictions.

### Inspect a standalone USER resource

```bash
./build/apps/cli/reclone user inspect /path/to/file.user.2 --profile re3-legacy --json
```

Omit `--json` for text. Add `--catalog validation` after downloading the
[four RE3 snapshots](RE3_USER.md#compare-the-four-re3-snapshots).
The profile selects USER.2 explicitly. The tool reads the inner RSZ version from the file.
For game-rank files, add `--rank-fields validation/reasy/schemas/rszre3.json`
after [verifying the pinned REasy schema](RE3_RANK_FIELDS.md).

For a new output file, use the [separate export and undo workflow](RE3_RANK_EXPORT.md).
The inspect command never edits the resource.

### Display version

```bash
reclone --version
```

### List schema profiles

```bash
reclone schema profiles
```

### Inspect schema metadata

```bash
reclone schema inspect validation/schemas/rszre2.json
```

### Full REasy inspection

```bash
python3 tools/rsz/download_schemas.py --manifest tools/rsz/reasy_manifest.json --schema re3-legacy
reclone schema inspect validation/reasy/schemas/rszre3.json --format reasy --resolution-details
```

The default format is `re-rsz`. The REasy adapter accepts the
`unspecified` profile only. The RE3 example has 14 unknown field
occurrences. Strict inspection rejects this input as expected.

### Strict inspection

```bash
reclone schema inspect validation/schemas/rszre2.json --strict
```

Strict mode rejects unknown serialized field tokens.

### Explicit schema profile

```bash
reclone schema inspect validation/schemas/rszre2.json --strict --profile re2-legacy-re-rsz-56f45a8 --resolution-details
```

This command displays detailed provisional type
interpretations for the selected RE2 legacy profile.

### Available diagnostic information

- Selected document format, declared parent links and missing targets.
- Registered class count.
- Serialized field count.
- Recognized and unknown field counts.
- Original field metadata.
- Reported-only fields.
- Candidate corrections.
- Conflicting metadata.
- Opaque Data fields.
- Unresolved fields.
- Detailed resolution diagnostics.

The examples using `reclone` assume the executable
is available through PATH or its full build path.

Strict inspection does not certify binary compatibility.

## Research Tools

The research tools use Python's standard library.

Python is not required by the C++ core library.

### Download pinned schemas

```bash
python3 tools/rsz/download_schemas.py
```

Schema files are verified against the manifest before
being published to the local schema directory.

The downloader writes the following files and directory.

```text
validation/schemas/
validation/schema-downloads.json
```

### Audit field types

```bash
python3 tools/rsz/audit_schema_types.py validation/schemas/rszre2.json validation/schema-type-audit.csv
```

The audit groups fields by serialized token, original
engine type, size, alignment and serialization flags.

### Compare schemas

```bash
python3 tools/rsz/compare_schemas.py
```

The default report directory is shown below.

```text
validation/comparison/
```

The comparison produces these reports.

```text
schema-summary.csv
token-matrix.csv
metadata-matrix.csv
metadata-examples.csv
original-type-variations.csv
schema-comparison.json
```

### Validate native C++ schema loading

```bash
python3 tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --require-complete-recognition
```

The validator verifies schema integrity, invokes the
compiled REClone CLI, checks regression statistics and
generates per-schema inspection reports.

The default report directory is shown below.

```text
validation/loader/
```

To check just one schema, pass its identifier.

```bash
python3 tools/rsz/validate_schema_loader.py --cli build/apps/cli/reclone --schema re4
```

On Windows, provide the appropriate executable path.
