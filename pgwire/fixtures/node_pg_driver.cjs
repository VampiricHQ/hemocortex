// Strict node-postgres (pg) Pool driver journey against loopback hc_pgwire.
// Usage: node node_pg_driver.cjs <stage_dir> <port>
const path = require('path');
const { createRequire } = require('module');
const req = createRequire(path.join(process.argv[2], 'package.json'));
const { Pool } = req('pg');
const pgVersion = req('pg/package.json').version;

const failures = [];
function check(cond, msg) { if (!cond) failures.push(String(msg)); }

async function main() {
  const port = Number(process.argv[3]);
  const pool = new Pool({
    host: '127.0.0.1', port, user: 'node_pg', database: 'appdb',
    max: 4, connectionTimeoutMillis: 10000, idleTimeoutMillis: 30000,
    application_name: 'node_pg_driver',
  });
  try {
    const r0 = await pool.query('CREATE TABLE nd_items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, price REAL, ok BOOLEAN)');
    check(r0.command === 'CREATE', `create command ${r0.command}`);
    await pool.query("INSERT INTO nd_items VALUES (1, 'alpha', 1.25, true), (2, 'beta', 2.5, false)");
    const r = await pool.query('SELECT id, name, price, ok FROM nd_items ORDER BY id');
    check(r.rows.length === 2, `expected 2 rows, got ${r.rows.length}`);
    check(String(r.rows[0].id) === '1' && r.rows[0].name === 'alpha' && r.rows[0].price === 1.25 && r.rows[0].ok === true, `row0 values ${JSON.stringify(r.rows[0])}`);
    check(r.fields.map(f => f.dataTypeID).join(',') === '20,25,701,16', `field OIDs ${r.fields.map(f => f.dataTypeID)}`);

    const r1 = await pool.query('SELECT id, name, ok FROM nd_items WHERE id = $1', [2]);
    check(r1.rows.length === 1 && r1.rows[0].name === 'beta' && r1.rows[0].ok === false, `param row ${JSON.stringify(r1.rows)}`);

    // Named prepared statement reuse on same client via pg statement cache
    const cNamed = await pool.connect();
    try {
      const a = await cNamed.query({ name: 'fetch_nd_named', text: 'SELECT id, name FROM nd_items WHERE id = $1', values: [1] });
      const b = await cNamed.query({ name: 'fetch_nd_named', text: 'SELECT id, name FROM nd_items WHERE id = $1', values: [2] });
      check(a.rows[0].name === 'alpha' && b.rows[0].name === 'beta', `named reuse ${JSON.stringify(a.rows)} ${JSON.stringify(b.rows)}`);
    } finally { cNamed.release(); }

    // 20 concurrent queries through Pool(max=4)
    const results = await Promise.all(Array.from({ length: 20 }, (_, i) => pool.query('SELECT id FROM nd_items WHERE id = $1', [(i % 2) + 1])));
    check(results.every(r => r.rows.length === 1), `concurrent pool results not all 1 row`);
    check(pool.waitingCount === 0, `pool waitingCount ${pool.waitingCount}`);
    check(pool.totalCount <= 4 && pool.totalCount >= 1, `pool totalCount ${pool.totalCount}`);

    // Borrowed client tx savepoint recovery, GUC cleanup on release via DISCARD ALL
    const c = await pool.connect();
    try {
      await c.query('BEGIN');
      await c.query('SAVEPOINT s1');
      let dupCode = '';
      let canaryLeaked = false;
      try {
        await c.query("INSERT INTO nd_items VALUES (1, 'CANARY_NP_SECRET_55', 0, false)");
      } catch (e) {
        dupCode = e.code || '';
        canaryLeaked = String(e.message).includes('CANARY_NP_SECRET_55');
      }
      check(dupCode === '23505' && !canaryLeaked, `expected 23505 redacted, got ${dupCode} leaked=${canaryLeaked}`);
      await c.query('ROLLBACK TO SAVEPOINT s1');
      await c.query("INSERT INTO nd_items VALUES (3, 'gamma', 3.5, true)");
      await c.query('COMMIT');

      // SET LOCAL semantics through node-postgres
      await c.query('BEGIN');
      await c.query("SET LOCAL application_name = 'pg_local_tmp'");
      await c.query('COMMIT');
      const showLocal = await c.query('SHOW application_name');
      check(showLocal.rows[0].application_name === 'node_pg_driver', `SET LOCAL leaked after commit: ${JSON.stringify(showLocal.rows)}`);

      await c.query("SET application_name = 'borrower_tmp'");
      await c.query('DISCARD ALL');
      const s = await c.query('SHOW application_name');
      check(s.rows[0].application_name === '', `DISCARD ALL did not reset app: ${JSON.stringify(s.rows)}`);
    } catch (e) {
      failures.push('tx/savepoint error: ' + e.message);
      try { await c.query('ROLLBACK'); } catch (_) {}
    } finally { c.release(); }

    // Catalog query boundary fails cleanly with SQLSTATE and pool recovers
    let catCode = '';
    try {
      await pool.query('SELECT oid FROM pg_type LIMIT 1');
    } catch (e) { catCode = e.code || ''; }
    check(catCode === '42703' || catCode === '42601' || catCode === '0A000', `pg_type expected catalog error code, got ${catCode}`);
    const after = await pool.query('SELECT COUNT(*) AS c FROM nd_items');
    check(String(after.rows[0].c) === '3', `count after error expected 3, got ${JSON.stringify(after.rows)}`);
  } catch (e) {
    failures.push('top-level pg error: ' + (e.stack || e.message));
  } finally {
    await pool.end();
  }

  if (failures.length > 0) {
    console.error('NODE_PG_DRIVER_FAILED:\n' + failures.join('\n'));
    process.exit(1);
  }
  console.log(`NODE_PG_DRIVER_OK pg_version=${pgVersion} pool_max=4`);
}

main().catch(e => { console.error('FATAL', e); process.exit(1); });
