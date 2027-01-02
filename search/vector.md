# Exact vector and hybrid search

Use `hc_search.nearest` with a local journal or `hc_search.nearest_history` with a history owner. Both use one authorized `query_as` call per request. They rank published stories from [the text search schema](README.md#connect-an-application) and their permitted embeddings. The host supplies local vectors. For several embeddings per story, see [block refresh jobs and passage ranking](blocks.md). The library has no built-in model, network calls, scheduler or approximate index.

## Pin a model and prepare data

Install [`hc_search.VECTOR_SCHEMA`](vector.blood) once as a host-controlled migration. It creates `story_vectors` with one embedding per project, owner, story ID, model and dimension count. The revision is the exact source story revision. Treat embeddings as private application data in storage, backups and exports. Grant writes only to a trusted local producer.

The host selects a versioned model ID and a fixed width from trusted configuration. `Space.approve` accepts 1–256 dimensions and a name of 1–64 lowercase ASCII letters, digits, underscores, periods or hyphens beginning with a letter. It validates the declaration. The host is responsible for vetting the named model, authorizing its use and changing the ID when the model or preprocessing changes. Keep that choice independent of the request.

This producer example assumes the host has already authorized the source, verified its publication state and computed a vector for the body. The three numbers are fictional. Replace the source stamp and text together with the actual inputs.

```blood
namespace example

pub fn insert_local_vector() needs { sql.Db } fails { sql.Error } {
    let space = hc_search.Space.approve("local-v1", 3)?
    let source = hc_search.Source { project: 8, owner: 1, id: 2, revision: 1 }
    let bytes = hc_search.encode_embedding(space, source, .Body,
        "Blue water", "A quiet harbor", [0.0, 1.0, 0.0])?
    let _ = sql.Db.run(.Auto, .Exec,
        "INSERT INTO story_vectors(project,owner,id,revision,model,dimensions,embedding)
         VALUES (8,1,2,1,'local-v1',3,?)", [.Bytes(move bytes)], 0)?
}
```

For updates, check the current source revision and publication permission in the same transaction that replaces a vector. Discard superseded work. Retire obsolete vectors on withdrawal or deletion. This library controls retrieval and leaves physical deletion, refresh and backup retention to the host.

The `HSV1` payload stores a title or body tag, a SHA-256 fingerprint of the source and model, then finite little-endian binary32 components. The fingerprint covers project, owner, story ID, revision, block tag, model, dimensions, title and body. A different text on a restored branch invalidates an embedding even if the revision number was reused. This is a freshness check. Only trusted writers may supply vectors.

## Read permitted stories

Grant access to the required columns of **both** tables. Omit editable fields from the vectors grant. Set sharing independently on each table. This example enables same-project read shares for both.

```blood
namespace example

pub fn related(store: hemocortex.Store, who: hemocortex.AppPrincipal)
    -> Vec<hc_search.Neighbor> needs { std.sys.Fs } fails { sql.Error } {
    let stories = hemocortex.TableGrant { role: 3, table: "stories", shared_read: true,
        visible: ["project","owner","id","revision","title","body","published"] }
    let vectors = hemocortex.TableGrant { role: 3, table: "story_vectors", shared_read: true,
        visible: ["project","owner","id","revision","model","dimensions","embedding"] }
    let session = store.app_session(who, [stories, vectors])?
    defer hemocortex.AppSession.close(move session)
    let space = hc_search.Space.approve("local-v1", 3)?
    let query = hc_search.VectorQuery { model: "local-v1", values: [1.0,0.0,0.0],
        metric: .Cosine, text: "quiet harbor", mode: .Phrase, k: 5 }
    hc_search.nearest(store, session, space, query)?
}
```

Use an empty `text` for vector search alone. With text, lexical matching uses the same [terms, phrase or typo rules](README.md#match-and-page) as ordinary search. A missing, stale or unshared vector leaves the story eligible for a text match. Hidden and unpublished stories never enter either ranking. A missing table or column grant fails the request. Recheck current policy and revision before loading a hit. Issue a new app session after restore.

A result carries the project, owner, ID and revision in `source`. The `block` field identifies the vector's source as `.Title` or `.Body`. A lexical contribution has its own `highlight` with the matched field and byte range. This version supports one embedding per story and model width. It does not split rich text into arbitrary blocks.

## Ranking rules and bounds

- Each input must contain exactly the configured number of finite `f32` values. Model and width mismatches fail before reading the database. The stored model, dimension count and revision must match the story and the selected space. A malformed matching payload fails the request.
- The [distance implementation](vector.blood) accumulates products in `f64`. L2 is Euclidean distance. Cosine distance is one minus the dot product divided by the product of the two norms, clamped to the interval 0–2. Zero vectors are valid for L2. A zero cosine query fails. A zero candidate has no cosine rank and can still match text.
- The [exhaustive scan](hybrid.blood) orders vector results by increasing distance. It orders text results by decreasing lexical score. Each list resolves ties by owner and then story ID, both ascending. Each rank starts at 1. A missing rank is 0 and contributes nothing.
- Hybrid search sums `1 / (60 + rank)` for each present rank. It compares these fractions by exact integer cross multiplication, orders by decreasing sum and breaks ties by owner then ID. The first `k` results come from the complete fused ranking. `k` defaults to 10 and accepts 1–50.
- The scan admits up to 1,024 published, authorized stories with at most 1 MiB of combined title and body bytes. Each title is limited to 2,048 bytes and each body to 32,768 bytes. Hybrid requests also use the [text and token limits](README.md#limits-and-checks). Engine limits on authorized inputs and join work can reject a read earlier, including when many model versions coexist. No result is returned on a budget failure.

## Reference comparison

The [native fixture](vector_tests.blood) matched the finite distances within `1e-12` and the ordered IDs below on disposable PostgreSQL 17.11 with pgvector 0.8.2. No index was installed. This comparison covers seven three-dimensional vectors, separate from the PostgreSQL 18.6 text similarity fixture. Different floating-point accumulation can change near ties. No general pgvector compatibility or approximate recall is claimed.

```sql
CREATE TEMP TABLE permitted(owner integer, id integer, embedding vector(3));
INSERT INTO permitted VALUES
  (1,1,'[1,0,0]'),(1,2,'[0,1,0]'),(1,3,'[0,1,0]'),
  (2,1,'[1,1,0]'),(2,2,'[2,0,0]'),(2,3,'[-1,0,0]'),(2,4,'[0,0,0]');
SELECT owner,id,embedding <-> '[1,0,0]' AS distance FROM permitted ORDER BY distance,owner,id;
SELECT owner,id,embedding <=> '[1,0,0]' AS distance FROM permitted ORDER BY distance,owner,id;
```

| Metric | Ordered owner/ID pairs |
| --- | --- |
| L2 | 1/1, 2/1, 2/2, 2/4, 1/2, 1/3, 2/3 |
| Cosine | 1/1, 2/2, 2/1, 1/2, 1/3, 2/3. PostgreSQL additionally placed 2/4 last with `NaN`. |

The [access and recovery tests](vector_access_tests.blood) cover model changes, source divergence, missing grants, revoked shares, role epoch changes, interrupted refresh, withdrawal, deletion and point-in-time restore. Run `blood test --engine native --frozen search/*tests.blood` from the workspace root with Blood 0.0.24.
