# Transaction outcomes v1

Apply these rules to the [version 1 fixtures](workloads.md). A caller observes one of four results. Capture the request key, result, visible records, counts and ordered logical notifications at every observation point. Compare records by logical key, ignoring physical insertion order. Preserve ordering for pages, feeds, messages and event sequences.

| Outcome | Durable application state | Notification policy | Caller action |
| --- | --- | --- | --- |
| Rejected | No changes or success receipt. For example, Ren cannot write into another pair’s conversation. | None | Correct the request or stop. |
| RolledBack | No changes or success receipt, even if writes were staged. | Discard staged events. | Retry the original identity only after a proven rollback if appropriate. |
| Committed | All writes and the matching success receipt are durable together. | Release each resulting event once after the outer commit succeeds. | Reuse the saved result on replay. |
| Unknown | A missing commit reply leaves the complete old or complete new state possible. | Hold publication until the result is established. | Retain the key, block replay and reconcile. |

A committed no-op can have a receipt and zero events. A repeated successful key returns the existing result without creating a second receipt, applying another change or delivering another event. A failed notification never reverses a commit or justifies running its writes again. Event counts in these examples refer to a single logical change within the intended audience. A delivery mechanism may fan it out to several authorized recipients.

## Reconciliation

After a disconnect, wait for the old writer to finish or stop. Reopen or recover authoritative state and consult the action result and related records together. A stale read or a temporarily unreachable server cannot establish rollback. For `SolLike` in the recovery trace, require exactly one of these answers.

| Observation after recovery | Resolution |
| --- | --- |
| Only Mira’s original like and receipt, no pair | A proven rollback allows one retry under `SolLike`. |
| Both directed likes, both receipts and exactly one pair (11,22) | Resolve as committed, release the held `Matched` event once and return the saved result on replay. |

A missing acknowledged write, orphaned pair, duplicate pair, isolated reciprocal like or disagreement between a receipt and its records fails verification. If the outcome cannot be determined, keep it unknown and withhold the retry. The model uses a copy of the board to represent staged writes, a receipt list to represent confirmed actions and an independent notification list. It makes no claims about physical recovery, cross-process scheduling or event transport.

These rules extend the [Vampiric database contract](https://github.com/maplepreneur/vampiric-web/blob/main/framework/web/database_tests.blood), where a rolled-back reply stays absent even as an outer update succeeds. The application examples additionally check visibility, replays and lost replies.

## Verify

From the Hemocortex workspace root with Blood 0.0.24, run the following.

```sh
blood check --frozen
blood lint
blood test -k F03
blood test --engine native -k F03
```

[Five tests](../engine/outcomes_tests.blood) repeat both commit orders, cover failure and recovery, and inject three independent errors. Each negative test passes only if the verifier reports its specific fault.

| Corruption | Required fault |
| --- | --- |
| Add a second copy of pair (11,22) | `MatchCount` |
| Reverse the tied pages even though the lower ID wins | `TieBreak` |
| Return the old post to Sol after removal, even just a stale count or direct response | `WithdrawnPost` |

These are correctness checks. They do not measure throughput or certify a provider.
