// Bun.SQL (non-libpq PostgreSQL client) journey against loopback hc_pgwire.
// Run with: bun run bun_driver.js <port>. Fictional data only.
const port = process.argv[2];
if (!port) {
  console.error("usage: bun run bun_driver.js <port>");
  process.exit(2);
}

const sql = new Bun.SQL(`postgres://alice@127.0.0.1:${port}/appdb?sslmode=disable`);
const failures = [];
function check(cond, msg) {
  if (!cond) failures.push(String(msg));
}

try {
  await sql.unsafe("CREATE TABLE bdrv_items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, price REAL, ok BOOLEAN)");

  await sql`INSERT INTO bdrv_items VALUES (${1}, ${'alpha'}, ${1.25}, ${true})`;
  await sql`INSERT INTO bdrv_items VALUES (${2}, ${'beta'}, ${2.5}, ${false})`;

  const r1 = await sql`SELECT id, name, price, ok FROM bdrv_items WHERE id = ${1}`;
  check(Array.isArray(r1) && r1.length === 1, `expected 1 row, got ${JSON.stringify(r1)}`);
  if (r1.length === 1) {
    // Bun.SQL maps PostgreSQL int8 (OID 20) to JS string to preserve 64-bit precision.
    check(r1[0].id === "1", `int8 id decoded as string "1", got ${typeof r1[0].id} ${r1[0].id}`);
    check(r1[0].name === "alpha", `name alpha, got ${r1[0].name}`);
    check(r1[0].price === 1.25, `float8 price 1.25, got ${r1[0].price}`);
    check(r1[0].ok === true, `bool ok true, got ${r1[0].ok}`);
  }

  for (const [id, want] of [[1, "alpha"], [2, "beta"], [2, "beta"]]) {
    const rows = await sql`SELECT name FROM bdrv_items WHERE id = ${id}`;
    check(rows.length === 1 && rows[0].name === want, `param loop id=${id} -> ${JSON.stringify(rows)}`);
  }

  // Interactive transaction commits.
  await sql.begin(async (tx) => {
    await tx`INSERT INTO bdrv_items VALUES (${10}, ${'tx_ok'}, ${1.0}, ${true})`;
    const inside = await tx`SELECT id FROM bdrv_items WHERE id = ${10}`;
    check(inside.length === 1, `row visible inside tx, got ${JSON.stringify(inside)}`);
  });
  const afterCommit = await sql`SELECT id FROM bdrv_items WHERE id = ${10}`;
  check(afterCommit.length === 1, "committed tx row visible after commit");

  // Transaction rolls back when callback throws.
  let threw = false;
  try {
    await sql.begin(async (tx) => {
      await tx`INSERT INTO bdrv_items VALUES (${99}, ${'rollback_me'}, ${0.5}, ${false})`;
      throw new Error("deliberate_bun_rollback");
    });
  } catch (e) {
    threw = String(e.message).includes("deliberate_bun_rollback");
  }
  check(threw, "sql.begin rethrew callback error");
  const afterRb = await sql`SELECT id FROM bdrv_items WHERE id = ${99}`;
  check(afterRb.length === 0, `rolled back row absent, got ${JSON.stringify(afterRb)}`);

  // SQLSTATE 23505 exposed by Bun.SQL as error.errno; message redacted.
  let dupCaught = false;
  try {
    await sql`INSERT INTO bdrv_items VALUES (${1}, ${'BUN_CANARY_SECRET_42'}, ${0}, ${false})`;
  } catch (e) {
    dupCaught = true;
    check(String(e.errno) === "23505", `expected errno 23505, got ${e.errno} (${e.code})`);
    check(String(e.message).includes("duplicate key"), `duplicate message: ${e.message}`);
    check(!String(e.message).includes("BUN_CANARY_SECRET_42"), "server message leaked canary");
  }
  check(dupCaught, "duplicate insert raised error");

  // Connection still healthy after error.
  const countRows = await sql`SELECT COUNT(*) FROM bdrv_items`;
  check(countRows.length === 1, `count query after error returned ${JSON.stringify(countRows)}`);
} catch (e) {
  failures.push(`unexpected top-level error: ${e && (e.stack || e.message)}`);
} finally {
  await sql.close();
}

if (failures.length > 0) {
  console.error("BUN DRIVER FAILED:\n" + failures.join("\n"));
  process.exit(1);
}
console.log("BUN_SQL_DRIVER_OK");
