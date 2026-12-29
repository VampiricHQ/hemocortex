# Ordered pages

The experimental `PageTree` uses [journal batches](wal.md) and [checkpoint generations](format.md#checkpoint-generations). Its contents are independent of the logical SQL journal. Files are experimental and have no promised upgrade path.

## Payloads

All integers are unsigned and little-endian. The page envelope protects identity, generation, page number, payload length and integrity. The inner decoder rejects trailing bytes.

| Page | Encoding |
| --- | --- |
| 1 | `HCXTREE1` followed by six 64-bit words for fanout, root, height, next unused page, free list head and live record count |
| Node | `HCXNODE1`, 32-bit level, 32-bit entry count, ordered entries |
| Retired | `HCXFREE1` followed by the next retired page number as a 64-bit word, or zero |

A key is a 16-bit length and 1–96 bytes. Keys are unique and ordered by unsigned byte sequence, with a prefix before its extensions. At level zero each key precedes a 16-bit value length and 0–384 bytes. At higher levels it precedes a 64-bit child page number and equals that child’s maximum key. Each child descends one level. The root and height are both zero for an empty tree. All other nodes have 1 to 8 entries subject to the persisted fanout of 3–8. The height limit is 24.

## Edits and reads

`put` replaces or inserts. Overflow splits at the midpoint and propagates both high keys to the parent. Deleting the last key unlinks a child, and unary roots collapse. Sparse siblings stay separate. A missing delete returns `NotFound` and aborts the batch. An `apply` accepts 1–1,024 operations. It stages the allocator and up to 63 distinct modified nodes or free pages, returning `Busy` if the pages cannot fit alongside the header in one commit. Readers see the full batch only after publication.

The clean cache retains 1–256 pages, default 32. Descent owns a bounded copy of each decoded node. Cache eviction cannot invalidate a borrowed parent. A journal pin preserves a committed view across edits and one checkpoint. Up to 32 pins bypass the hot cache. Allocation draws from the free list only when no reader is pinned. A second checkpoint that would displace a pinned generation returns `Busy`. Close readers promptly.

`get` returns an optional copy. `range` scans in ascending order, including its start and excluding its end. Either bound may be empty. Request up to 4,096 results. A zero token reads the latest commit. A nonzero token selects a pinned view.

## Verification

Run `BLOOD_NO_VERDICT_CACHE=1 blood test --engine native -k S05`. The [consistency walk](../engine/check_store.blood) reads authoritative pages directly. It verifies child levels, global order, exact high keys, entry counts, absence of free-list cycles and complete accounting of every allocated page. The tests include a shared child, a wrong high key and a cyclic free list inside checksummed pages.

The [ordered reference tests](../engine/btree_tests.blood) include 500 deterministic edits and ascending, descending and shuffled insertions with fanout three. The [cut sweeps](../engine/tree_crash_tests.blood) checked the logical records and tree twice after each simulated power loss.

| Operation | Old state | Committed, reply lost | Commit acknowledged | Checkpoint acknowledged |
| --- | ---: | ---: | ---: | ---: |
| Root split | 344 | 40 | 16 | 0 |
| Reuse and checkpoint | 344 | 40 | 608 | 16 |

The last two columns are disjoint. A negative control keeps a structurally valid tree but omits the expected replacement. The record verifier rejects it. These simulated cuts complement the [process crash tests](failure-matrix.md).
