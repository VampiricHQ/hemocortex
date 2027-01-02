# Search published stories

The optional Blood 0.0.24 library `hc_search` searches titles and plain-text bodies in a local Hemocortex journal. Each page uses one fresh, authorized read of committed stories. Search writes no data and keeps no index, query history or copy of the text between calls. This scan suits small collections and provides a reference for future indexes.

If the application already has local embeddings, [exact vector and hybrid search](vector.md) can rank them on the same authorized snapshot. Ordinary text search requires no vector table.

To embed changed passages with a trusted local encoder, use [block refresh jobs and exact passage search](blocks.md). The optional host worker writes complete bundles through a journal history owner and can resume unfinished work after a restore.

## Connect an application

Include `engine` and `search` in the workspace. Add `Dep { name: "hc_search", caps: [.Clock, .Fs] }` alongside the app's existing Hemocortex and Blood SQL dependencies. The host installs `hemocortex.ACCESS_SCHEMA` and owns role membership and shares. The first version expects this table shape.

```sql
CREATE TABLE stories (
  project INTEGER NOT NULL, owner INTEGER NOT NULL, id INTEGER NOT NULL,
  revision INTEGER NOT NULL, title TEXT NOT NULL, body TEXT NOT NULL,
  published BOOLEAN NOT NULL,
  PRIMARY KEY (project, owner, id)
)
```

Use positive identifiers and revisions. Each edit should advance the revision. A trusted host resolves the authenticated principal and role. Keep the owner handle and grant definitions in the host. The example permits same-project shares for readers with role 3.

```blood
namespace example

pub fn find(store: hemocortex.Store, who: hemocortex.AppPrincipal, text: str, offset: u64)
    -> hc_search.Page needs { std.sys.Fs } fails { sql.Error } {
    let grant = hemocortex.TableGrant {
        role: 3, table: "stories", shared_read: true,
        visible: ["owner", "id", "revision", "title", "body", "published"]
    }
    let session = store.app_session(who, [grant])?
    defer hemocortex.AppSession.close(move session)
    let query = hc_search.Query { text: text.clone(), mode: .Phrase, limit: 10, offset }
    hc_search.search(store, session, query)?
}
```

With a `hemocortex.HistoryDb`, create the session through `db.app_session` and pass it to `hc_search.search_history(db, session, query)`. The [fixed query](scan.blood) runs through `query_as`. It requires all six visible columns and selects only published rows within the principal's project and current sharing permissions. Search text never enters SQL. The publication filter applies to these search functions. A host exposing arbitrary SQL with the same grants would also allow reading unpublished rows. Keep that session private.

Each call checks the physical journal, role, epoch and shares again. A restored journal needs a new session. A restore can bring back old memberships, shares and publication flags. Reconcile them with current policy before serving readers.

## Match and page

`Query.text` accepts plain text. Set `mode` to choose how the words match.

| Mode | Match | Score |
| --- | --- | --- |
| `.Terms` (default) | Every distinct query word must appear. Different words can appear in different fields. | 4 per title occurrence and 1 per body occurrence. Repeating a query word adds no weight. |
| `.Phrase` | All words in order with no intervening words, within one field. Punctuation between words is ignored. | 4 per title phrase and 1 per body phrase, including overlapping occurrences. |
| `.Typo` | A single query word against each word in the story. The best similarity must be at least 300,000 millionths. | Best word similarity in millionths. Equal matches prefer the title, then the earliest offset. |

`Page.total` counts all matching published stories in this authorized snapshot. `Page.hits` sorts by score descending, then owner and ID ascending. Use `offset` and `limit` for the next page. Order is repeatable on unchanged data. A new edit or changed permission can move results between pages. No continuation token pins old permissions.

Each hit contains the owner, ID, revision, score, field and half-open UTF-8 byte range `[start,end)` in the original field. Exact matches highlight the first contributing word or phrase, checking the title first. Recheck access and revision when loading a hit. Escape both the text and highlight when rendering HTML.

## Language and compatibility

`hc_search.VERSION` 1 uses Blood's Unicode 18.0.0 alphanumeric tables and simple case folding. Consecutive letters and numbers form a word. Combining marks in U+0300–U+036F stay attached to a preceding word. There is no language dictionary, stemming, stop list, script segmentation or Unicode normalization. For example, decomposed and precomposed accents can differ. Opt in with `fold_accents: true` for the precomposed groups `àáâãäå`, `ç`, `èéêë`, `ìíîï`, `ñ`, `òóôõö`, `ùúûü` and `ýÿ` after folding.

`hc_search.similarity(left, right)` compares two short texts. Each word gets two leading spaces and one trailing space. The score is the number of distinct shared trigrams divided by the size of their union, rounded to millionths. An empty union scores zero. This helper compares complete texts. Typo search instead calls the same scoring rule per word, so a long paragraph cannot dilute one good match.

The [17 reference pairs](scan_tests.blood) matched a disposable PostgreSQL 18.6 instance with `pg_trgm` 1.6 and its default threshold of 0.3. They include case, accented text, punctuation, repeated trigrams and empty input. To reproduce a pair in a disposable database with the extension installed, run

```sql
SELECT round(similarity('Moonrise', 'moonrse')::numeric * 1000000)::int AS score,
       'Moonrise' % 'moonrse' AS matches;
-- 545455 | true
```

PostgreSQL locale rules, floating-point rounding and multibyte trigram encoding can differ from the [scalar implementation](lexicon.blood). The library supplies its own word and phrase ranking. SQL `tsvector`, `tsquery`, `@@`, `ts_rank`, `unaccent`, arbitrary search expressions and indexed execution remain outside this version.

## Limits and checks

| Scope | Maximum |
| --- | --- |
| Query or either similarity input | 256 UTF-8 bytes, eight words, 64 Unicode scalars per word |
| Page | 1–50 hits, default 20. Offset 0–1,024 |
| Story | 2,048 title bytes, 32,768 body bytes, 4,096 words across both fields and 64 scalars per word |
| Published stories in the authorized read | 1,024 rows, 1 MiB of title and body text, 65,536 words |

A search needs at least one word. Exceeding a limit returns `.Usage` without partial counts. Missing columns fail binding. Invalid selected values or duplicate row keys return `.Decode`. The engine's underlying authorized-input and read workspace limits also apply, including when it assembles granted rows before the publication filter.

Run from the workspace root with Blood 0.0.24.

```sh
blood test --engine native --frozen search/*tests.blood
```

The tests use disposable journals. They exercise the last page, Unicode offsets, ties, hidden drafts, denied columns, revoked access, exact limits, rollback, publication withdrawal, deletion and [point-in-time restore](recovery_tests.blood).
