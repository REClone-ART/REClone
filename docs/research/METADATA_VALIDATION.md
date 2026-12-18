# Two independently versioned RSZ catalogs

**Choose a snapshot by evidence.** The variant ID is local to a manifest. For example, `re3-legacy` in the two catalogs points to different inputs. Matching filenames, class IDs or CRCs cannot identify a game patch. Never copy definitions between registries during loading.

| Input | Upstream tree | Manifest | Default class file directory |
| --- | --- | --- | --- |
| RE_RSZ | [56f45a8](https://github.com/alphazolam/RE_RSZ/tree/56f45a82001a05d6fc9f6c2dc2b97f00a64acf6e) | [schema_manifest.json](../../tools/rsz/schema_manifest.json) | `validation/schemas` |
| REasy baseline | [51336e7](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/dumps) | [reasy_manifest.json](../../tools/rsz/reasy_manifest.json) | `validation/reasy/schemas` |
| REasy research | Same full-dump tree at `51336e7` | [reasy_research_manifest.json](../../tools/rsz/reasy_research_manifest.json) | `validation/reasy/research/schemas` |

Each pin identifies repository, full commit, repository path, Git blob SHA-1 and raw SHA-256. Git hashes the bytes prefixed by `blob `, decimal size and a NUL. Hash the **original bytes**, including whitespace, before parsing. For `rszmhwa.json`, the Git blob is a 134-byte Git LFS pointer. Verify its canonical v1 encoding against the tree, then check the downloaded object's 114,505,384 bytes and SHA-256 against that identity. The downloader checks both digests before publishing the local file. The inspector alone does no authentication. Keep the report, revision, relative path, hashes, game, variant and profile alongside a loaded registry. Never treat a profile name as proof of the selected input. For side-by-side revisions of the same producer, give each revision its own explicit cache and report paths.

[The local metadata catalog](../development/METADATA_CATALOG.md) covers local discovery, import, independent evidence review and the full 22-file REasy result. The following cross-source comparisons still use just the eight matched variants.

## Matched baselines

All eight RE_RSZ pins still load in strict mode with zero unknown tokens. Their **692,218** class and **401,252** field occurrences include **117,450** opaque Data occurrences. The RE2 legacy profile still reports **598** candidate corrections and **24** unresolved occurrences. See the [original RE2 study](rsz-re2-legacy-type-audit.md) and [extended tokens](rsz-extended-field-types.md). The two producers each have 28 within-catalog comparisons. Their respective counts of original-type variations are 935 and 1,082.

The following counts use unmodified REasy full input. Each direct parent is resolved by its exact name within the same registry. The comparison tool asks whether both the child and its parent also have matching numeric ID, exact name and CRC in RE_RSZ. It does **not** fill in any missing links. RE_RSZ declares zero parents in these eight pins. A successful endpoint comparison says nothing about agreement on field order, layout or actual inheritance in the other source.

| Variant | Classes | Fields | Unknown | Parents | Both endpoints match | One or both differ or are absent |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| re2-legacy | 56,763 | 37,863 | 6 | 38,491 | 33,059 | 5,432 |
| re2-rt | 80,239 | 46,612 | 1 | 42,434 | 41,982 | 452 |
| re3-legacy | 81,952 | 48,304 | 14 | 44,262 | 38,076 | 6,186 |
| re3-rt | 88,437 | 52,833 | 8 | 47,092 | 46,621 | 471 |
| re7-legacy | 48,451 | 40,778 | 0 | 34,975 | 34,975 | 0 |
| re7-rt | 79,447 | 48,471 | 19 | 43,286 | 42,953 | 333 |
| re8 | 114,898 | 51,684 | 12 | 71,907 | 71,836 | 71 |
| re4 | 163,462 | 87,500 | 72 | 86,588 | 77,227 | 9,361 |
| **Total** | **713,649** | **414,045** | **132** | **409,035** | **386,729** | **22,306** |

Within the eight REasy baselines, no missing targets or cycles were found. The full RE3 input is 22,099,685 bytes and matches the previously supplied dump byte for byte. Its SHA-256 is `7f4da94514619026e756a1a1313d5f24a0bf92def9d27a28ac5484ff1e402eb2`. The RE_RSZ RE3 input has 76,483 classes and 48,273 fields. Both counts are valid for their respective revisions.

## Loading contract

- `SchemaLoadOptions::format` defaults to `SchemaFormat::ReRsz`. For full REasy input set `SchemaFormat::Reasy` or use `--format reasy`. This permits an optional root `metadata` object. Seven pins include boolean `complete` and `resources_identified` and an empty `fields` array. RE7 legacy omits the header. The two flags remain available on the successful result as `reasy_metadata`. Keep original files to preserve any additional producer properties. Producer flags cannot establish compatibility.
- The header is excluded from counts. The zero class, when present, stays accessible by ID even if unnamed. All other root keys must parse as IDs. Duplicate JSON members and aliased numeric IDs always fail loading. The default name policy rejects duplicate nonempty names. The Python comparison utilities use the pinned spelling of one to eight hexadecimal digits.
- The additional pins opt into `--format reasy --research` (`SchemaLoadOptions::reasy_research`). A legacy header containing only a nonempty string `comment` and empty `fields` preserves the comment in `reasy_comment` and leaves the producer flags absent. A shared class name has no unique lookup. Every numeric ID stays available. `contains(name)` indicates presence, while `find_by_name(name)` returns a pointer only for a unique match. Direct links to shared names are counted separately from missing names. Both stop ancestry resolution.
- `SchemaProfile` controls interpretation. The only correction policy applies to the older RE2 RE_RSZ snapshot by explicit selection. REasy accepts only `unspecified`. Under permissive loading unknown tokens retain their original spelling and ordinal. `--strict` rejects them. The REasy manifest pins their histogram, so drift can fail validation even with unchanged totals.
- An absent `parent` means no declaration. An explicitly supplied value must be a nonempty string. Preserve the spelling, resolve it after all classes have registered, count unresolved direct links, and reject cycles without publishing a partial registry. An iterative traversal avoids recursive calls on deep graphs.
- `declared_relation(actual_id, expected_id)` distinguishes `Exact`, `Derived`, `NoDeclaredPath` and `Unresolved`. Missing classes and broken chains yield `Unresolved` unless a known ancestor has already been reached. `Cycle` guards a walk in a manually assembled registry. Require `inspect_parents()` before using a manually built graph. Interfaces and runtime assignment rules remain open questions.
- The full dump already contains inherited fields. Earlier comparison with [stripped records](https://github.com/seifhassine/REasy/tree/51336e71740970d350af1a2827ce82d8bdfaf2da/resources/data/dumps/stripped) reconstructed 48,304 RE3 field occurrences from 29,143 local and 19,161 inherited entries. Appending base fields again would shift ordinals. This adapter does no expansion. Only full dumps are pinned.

## What remains unresolved

Across these eight files the exact tokens are `RawBytes` (118), `Bits` (6), `MlShape` (3), `Uint4` (3) and `" Quaternion"` (2, with a leading space). RE3 contributes 12, 1, 0, 0 and 1 respectively. The 17,691 REasy `Data` occurrences are a separate opaque category. Only RE7 legacy currently passes strict inspection here. A manifest entry marked `validated` means the stored baseline was reproduced. The loader report still identifies the other seven as `loaded_with_unknown_tokens`.

The full 22-file validation reproduces 554 unknown occurrences across eleven spellings. The six other spellings were `C16`, `Sfix`, `Sfix2`, `Sfix3`, `Ray` and `Rect3D`. All eleven have synthetic regression coverage. A 610-case marker experiment included 28 array definitions at lengths zero, one and two. Applying first-element alignment to an empty array misplaced three `MlShape` markers. A corrected control preserved all markers in the tested reader. This does not resolve element semantics. The Resistance producer also warns that the dump needs regeneration for an array issue. Its 5,312 shared class names leave 22,807 direct links ambiguous. RE9 has one missing parent. No link is inferred from another source.

## Changing a pin

1. Add a new source key or advance one manifest on a review branch. Record the exact upstream revision and path. Compare the tree blob ID to an independent local digest. An LFS pointer requires a separate object identity and size check.
2. Keep the old manifest and its validation reports accessible. Recompute class and field totals, token histograms, parent counts, resolved targets and pairwise differences. Review changed ordered descriptors and reference targets even if the CRC stays the same.
3. Run the [validation commands](../development/VALIDATION.md#validation) for both producers. Investigate every difference before updating expectations. Avoid relaxing the original strict gate. A new interpretation needs binary evidence, regression cases and explicit scope.
