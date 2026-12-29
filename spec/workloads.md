# Application fixtures v1

[F03](../roadmap/01-foundation.md#f03-freeze-the-observable-examples-and-failure-rules) fixes three small correctness traces. The [Blood reference model](../engine/outcomes_tests.blood) has no dependency on a database or running app. Copy the relevant records and actions into an independent test in each app. Compare observations using the [outcome rules](outcomes.md). The physical schema, local primary keys, session identifiers and URLs may vary.

## Seed 1

Use fixture version 1, seed 1 and a frozen clock starting at Unix second `1735689600` (2025-01-01 00:00:00 UTC). The seed is a fixed list. It needs no random generator. All initial records have logical creation time +0. Use fresh, isolated state per trace. Everyone is a fictional adult.

| Member ID | Name | Age |
| --- | --- | --- |
| 11 | Mira | 31 |
| 22 | Sol | 29 |
| 33 | Ren | 34 |

- **Nightwire** starts with story 7 by Ren, [A field guide to the bats above our rooftops](https://www.nps.gov/subjects/bats/index.htm), and story 42 by Mira, [The Moon, mapped in a year of changing light](https://science.nasa.gov/moon/). There are no votes or comments.
- **Coven** starts with Mira’s friends-only post 42, “Meet at moonrise”. Mira invited both other members. Pair (11,33) is accepted and (11,22) is pending. A relationship always uses the smaller ID first and preserves the requester separately.
- **Fangmates** starts the race with no decisions, matches or messages. For recovery only, prepare a separate copy by committing `MiraLike` before issuing `SolLike`. Never preload Mira’s like into the race.

## Action format

Each action has a fixed request key, logical second relative to the epoch, actor, verb and target. A key is local to one fixture run and binds the entire row including its payload. A retry keeps that key and timestamp. A repeated key with different input is invalid. A driver may encode the key in a request ledger or map it to a stable business key. Reset all observations between runs.

| Key | Second | Actor | Verb and target |
| --- | ---: | ---: | --- |
| Vote | +1 | 22 | Upvote story 42 |
| SecondVote | +2 | 22 | Upvote story 42 again as a separate action |
| Accept | +3 | 22 | Accept the pending invitation from 11 |
| Remove | +4 | 11 | Remove friend 22 |
| MiraLike | +5 | 11 | Like member 22 |
| SolLike | +5 | 22 | Like member 11 |
| Send | +6 | 11 | Send message 1, `Hi <Mira>`, to (11,22) |
| Intrude | +7 | 33 | Attempt to send to (11,22) without membership |

The clock describes the request payload. Observation order follows the steps below. In particular, submit the two likes together from independent sessions, irrespective of the order in which they finish. The pure reference enumerates both valid commit orders. A backend test must still exercise actual concurrency.

## Nightwire

1. Read pages one and two, one story per page, ordered by score descending then ID ascending. Expect `[7, 42]`. Lookup 7 returns author 33 and score 0. Lookup 42 returns author 11 and score 0.
2. Submit `Vote` twice using the same identity. The requests may overlap. Read one vote (22,42) and one logical `ScoreChanged` event.
3. Submit `SecondVote`. Its new request key still targets the same unique vote. Pages now read `[42, 7]`. Story 42 has score 1, story 7 has score 0. The vote and event counts both remain one.

## Coven

Read all three visitors’ feeds, counts and direct lookups after every step. A visible post means feed `[42]`, count 1 and HTTP 200 with the original body at `/posts/42`. A hidden post means feed `[]`, count 0 and HTTP 404 with no body from that post. Mira and Ren always see the post.

| Step | Pair (11,22) | Sol sees 42 | Additional event |
| --- | --- | --- | --- |
| Initial read | Pending | No | None |
| Commit Accept | Accepted | Yes | Accepted |
| Stage Remove, force rollback | Accepted | Yes | None |
| Commit Remove, recheck previously warm views | Absent | No | Removed |
| Replay Remove | Absent | No | None |

Only (11,33) remains accepted. The post itself still exists. No feed query, cached count or direct lookup may reveal it to Sol.

## Fangmates

1. Release both like requests at the same barrier. After the first commit there is one directed like, no pair, no accessible conversation and no public event. The second transaction adds the reverse like and the match together.
2. Repeat both keys. Expect exactly two directed likes, (11,22) and (22,11), one match (11,22) and one `Matched` event. Both members access the same initially empty conversation. Ren gets 404 for reading or posting to it.
3. Submit `Send` and replay it. Both members read exactly message 1 from 11 with the original text. Only one `Message` event is added. Attempt `Intrude` and check that all records and events are unchanged.

For the recovery variant, try a known rollback and both missing-reply cases against separate copies with only `MiraLike` committed. See [reconciliation](outcomes.md#reconciliation). A resolved successful retry leaves exactly one pair and one `Matched` event. This variant stops before messaging.
