# Limit application access to an embedded journal

Use the [session API](../engine/app_access.blood) inside a trusted Blood host. The host authenticates people and decides which operations each request may run. It keeps the raw store, SQL provider, role grants and membership editor private. An application session is a local handle. It cannot authenticate HTTP requests. This experimental API covers the logical journal and its history recorder. Other entry points, including direct SQL and the page store, retain their existing authority.

## Set up the application

Install `hemocortex.ACCESS_SCHEMA` once through the owner in an explicit migration. It defines `hc_role_members` and `hc_read_shares`. An example role and table follow.

```sql
INSERT INTO hc_role_members VALUES (8,1,3,1),(8,2,3,1);
INSERT INTO hc_read_shares VALUES (8,1,2);
CREATE TABLE notes (
    project INTEGER NOT NULL, owner INTEGER NOT NULL,
    id INTEGER NOT NULL, revision INTEGER NOT NULL,
    title TEXT NOT NULL, private_note TEXT,
    PRIMARY KEY(project,owner,id)
);
```

Here project 8 has two members of role 3. Principal 1 shares reads with principal 2, in that direction only. The share covers each table that explicitly enables it. A trusted host can issue the following handle after authenticating principal 1 and resolving its current role and epoch.

```blood
let grants = [hemocortex.TableGrant {
    role: 3, table: "notes", visible: ["id","title","revision"],
    editable: ["title"], shared_read: true, create: true
}]
let who = hemocortex.AppPrincipal { project: 8, principal: 1, role: 3, epoch: 1 }
let session = store.app_session(who, grants)?
defer hemocortex.AppSession.close(move session)
let created = store.change_as(session, hemocortex.AppChange {
    operation: .Create, table: "notes", id: 1, expected: 0,
    fields: [("title",.Text("Moon"))]
})?
let page = store.query_as(session, "SELECT id,title,revision FROM notes WHERE id=?", [.Int(1)])?
```

The first result contains the ID, title and revision 1. The other principal can read this note through its own session. It cannot change the shared note. A principal can reuse an ID in its own scope, so include `owner` as a visible column when clients must distinguish shared rows with the same ID.

## Read owner-scoped primary keys

Use `store.key_reader` to read a table keyed by language and slug or another scoped primary key. The table needs required integer columns `project`, `owner` and `revision`. Include both scope columns and one to four required text, integer, `BOOLEAN` or `BYTEA` fields in the primary key. Exclude `revision`, real numbers, generated identities and integer columns mapped to Booleans with `CHECK (column IN (0,1))`. The [recovery operator](operations.md#binary-and-boolean-keys) applies extra size and visibility checks when copying a key.

```blood
let reader = store.key_reader(who, [hemocortex.TableGrant {
    role: 3, table: "stories", visible: ["language","slug","title"]
}])?
defer hemocortex.AppSession.close(move reader)
let stories = store.query_as(reader, "SELECT title FROM stories WHERE language=?", [.Text("en")])?
```

Omit editable fields and leave create and remove disabled on every grant. The handle rejects writes even for joined tables that have integer IDs. Apply `shared_read` only where the app permits it. Membership, share and column checks run on each query. The [reader tests](../engine/key_reader_tests.blood) cover revocation, hidden filters and joins. The [recovery exercise](operations.md#recover-rows-without-integer-ids) uses this API to verify a repaired copy. Keep using `app_session` for integer-ID mutations.

## Enforce access on each operation

- The engine checks the current committed membership for the exact project, principal, role and epoch. It snapshots allowed columns and owned or shared rows before binding SELECT expressions. Hidden fields are absent from wildcards, joins, filters, aggregates and sorting. Each read builds a bounded input and uses the reference scan. Keep queries and cost limits under host control.
- [Typed changes](../engine/app_change.blood) set the project, owner, row ID and revision. Supply a positive ID and at least one editable field for creation or update. Use the current revision for updates and removals. Removals need the separate `remove` grant and an empty field list. A stale revision fails. Only the visible fields are returned.
- Writable tables require the primary key above. Additional unique keys must include project and owner. Foreign keys in either direction, identity columns, arbitrary mutations, transfers, upserts and multi-statement sessions are outside this API. Use a trusted owner migration for schema changes. Maintain independent controls on every other path to the database.
- Delete the corresponding share to revoke shared reads on the next request. Advance the membership epoch when changing a role or grant set. Never reuse a previous epoch when re-enrolling a principal. Close old handles and discard cached results after these changes. A read already in progress uses its original snapshot.

## Recover safely

The [history owner](../engine/history_access.blood) exposes the same three operations through `HistoryDb`. A successful edit advances recorded history when capture is healthy. Check the history receipt and gap indicator separately. A rejected edit contributes no change.

A restored journal has a different file identity. Old handles are refused. Membership and sharing rows themselves return to the selected time. Before admitting users, reconcile them against current authoritative permissions, advance epochs and issue fresh sessions only after authentication. Never reopen the recovered owner as an app credential.

### Replace the complete access catalog

Keep the restored journal private throughout this operation. The [recovery API](../engine/recover_access.blood) replaces **all projects** in `hc_role_members` and `hc_read_shares`. Omitted members lose access and omitted shares disappear. It leaves application rows, including rows belonging to removed principals, intact. Use a complete decision from the trusted host's current authority. Never infer new permissions from the backup.

For example, the following decision gives principal 1 role 4 and principal 2 role 3 in project 8. It withdraws all shares, including the example's earlier grant to principal 2.

```json
{
  "version": 1,
  "epoch": 12,
  "members": [
    {"project": 8, "principal": 1, "role": 4},
    {"project": 8, "principal": 2, "role": 3}
  ],
  "shares": []
}
```

- Choose an epoch above **every epoch ever issued** by the host and the maximum in the restored database. The engine can check only the restored rows. Persist the high-water mark outside the backup, even when clearing all members. An empty catalog has no epoch row.
- Both arrays are required. Explicit empty arrays revoke all access. Each array and each existing table can contain up to 1,024 entries across the entire database. All IDs and the epoch must be positive signed 64-bit integers.
- Each project and principal pair can appear once. Each share names a project, owner and reader. Both principals must be members of that project and must differ. A directed share can appear once. The replacement can clear old shares whose participants have already left.

For an offline backup, [prepare a new directory with the operator](operations.md#restore-current-memberships-and-shares). It binds the replacement to the backup and the destination, then verifies the result before publishing the copy.

With a trusted `RecoveryAuthority` value and a fresh private target, review and approve the exact replacement before applying it. Keep the approved review and authority together.

```blood
let review = provide { hemocortex.Open(path) } {
    hemocortex.review_access(authority)?
}
// Apply only after the host approves this review for this restored journal.
provide { hemocortex.Open(path) } {
    let _ = hemocortex.recover_access(authority, review)?
}
provide { hemocortex.Open(path) } {
    hemocortex.verify_recovered_access(authority)?
}
```

Review reports counts, the restored maximum epoch, the requested epoch and digests of both sets. Input order does not affect the digests. The host must bind approval to the destination and backup separately. Keep reviews private. They omit individual rows but their digests can reveal whether two sets match.

Apply rechecks the review in an immediate transaction, replaces both tables and verifies every resulting row before commit. Missing tables, unexpected columns, defaults, identity columns and foreign keys into or out of either policy table block recovery. Additional constraints can still reject an insert and roll back both tables. After reopening, verify the exact decisions again before issuing new sessions. On an uncertain commit, verify first and keep the target isolated if verification fails.

The host still owns authentication, current table grants and every other authorization path. The replacement leaves network credentials, Studio sessions and external access controls unchanged. See the [recovery tests](../engine/recover_access_tests.blood) for stale approvals, same-file session revocation, share withdrawal and rollback.

For a [deleted child linked to a retained parent](operations.md#recover-a-related-sql-row), the operator uses the fresh membership and trusted table grants to rehearse one insert on a separate copy. The [engine checks](../engine/related_row_tests.blood) require matching project and owner keys, visible IDs and revisions, and permission to create and edit the complete child payload. Ordinary `change_as` operations still refuse tables with foreign keys.

To [find incoming links](operations.md#find-incoming-links-before-selecting-rows), pass only the parent and child grants the host permits. The [reader](../engine/recovery_incoming.blood) checks current membership, looks up primary keys within the specified project and owner and discloses only matching row IDs, revisions and numbered links. Historical read shares cannot authorize a search.

For [several linked rows](operations.md#recover-a-graph-of-related-rows), the host supplies the complete list of earlier IDs and current grants for one project, owner and role. Only a retained row can omit permission to create or edit its data. Every link and both identity fields must remain visible. A missing parent requires explicit authorization to restore it. The [engine tests](../engine/recovery_graph_tests.blood) cover revoked membership, hidden links, changed schemas, conflicts and rollback. [Receipt checks](../engine/recovery_identity_tests.blood) apply across both repair commands.

[Session tests](../engine/app_access_tests.blood) cover two projects with overlapping IDs, hidden columns, grants, withdrawal, stale changes and replay. The [live recovery test](../engine/history_access_tests.blood) compares allowed and denied changes across an earlier restore.
