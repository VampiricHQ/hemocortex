// Strict postgres.js (postgres@4) journey against loopback hc_pgwire on Node 26.
// Usage: node postgresjs_driver.mjs <stage_dir> <port>
import path from 'node:path';
import { pathToFileURL } from 'node:url';

const stageDir = process.argv[2];
const port = Number(process.argv[3]);
const mod = await import(pathToFileURL(path.join(stageDir, 'node_modules/postgres/src/index.js')).href);
const postgres = mod.default;

const failures = [];
function check(cond, msg) { if (!cond) failures.push(String(msg)); }

const sql = postgres({
  host: '127.0.0.1', port, username: 'pgjs', database: 'appdb',
  ssl: false, max: 4, fetch_types: false, prepare: true, idle_timeout: 20,
});
const sqlSimple = postgres({
  host: '127.0.0.1', port, username: 'pgjs', database: 'appdb',
  ssl: false, max: 2, fetch_types: false, prepare: false, idle_timeout: 20,
});

try {
  await sql`CREATE TABLE pj_items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, price REAL, ok BOOLEAN)`;
  await sql`INSERT INTO pj_items VALUES (${1}, ${'alpha'}, ${1.25}, ${true}), (${2}, ${'beta'}, ${2.5}, ${false})`;
  const rows = await sql`SELECT id, name, price, ok FROM pj_items ORDER BY id`;
  check(rows.length === 2, `expected 2 rows got ${rows.length}`);
  check(String(rows[0].id) === '1' && rows[0].name === 'alpha' && Number(rows[0].price) === 1.25 && rows[0].ok === true, `row0 ${JSON.stringify(rows[0])}`);

  const one = await sql`SELECT id, name FROM pj_items WHERE id = ${1}`;
  check(one.length === 1 && one[0].name === 'alpha', `param row ${JSON.stringify(one)}`);

  // Unprepared (prepare: false) client path
  const urows = await sqlSimple`SELECT id, name FROM pj_items WHERE id = ${2}`;
  check(urows.length === 1 && urows[0].name === 'beta', `prepare:false param row ${JSON.stringify(urows)}`);

  await sql.begin(async (tx) => {
    await tx`INSERT INTO pj_items VALUES (${3}, ${'tx_ok'}, ${1.0}, ${true})`;
  });
  let rbThrew = false;
  try {
    await sql.begin(async (tx) => {
      await tx`INSERT INTO pj_items VALUES (${99}, ${'rb_row'}, ${1.0}, ${false})`;
      throw new Error('deliberate_pgjs_rb');
    });
  } catch (e) { rbThrew = String(e.message).includes('deliberate_pgjs_rb'); }
  check(rbThrew, 'sql.begin rollback callback error not rethrown');
  const ids = (await sql`SELECT id FROM pj_items ORDER BY id`).map(r => String(r.id));
  check(ids.join(',') === '1,2,3', `ids after tx tests expected 1,2,3 got ${ids.join(',')}`);

  let dupCode = '', leaked = false;
  try {
    await sql`INSERT INTO pj_items VALUES (${1}, ${'PGJS_CANARY_77'}, ${0}, ${false})`;
  } catch (e) {
    dupCode = String(e.code || '');
    leaked = String(e.message).includes('PGJS_CANARY_77');
  }
  check(dupCode === '23505' && !leaked, `expected 23505 redacted, got code=${dupCode} leaked=${leaked}`);

  // Nested transaction uses savepoint
  await sql.begin(async (outer) => {
    await outer`INSERT INTO pj_items VALUES (${10}, ${'outer10'}, ${1.0}, ${true})`;
    await outer.begin(async (inner) => {
      await inner`INSERT INTO pj_items VALUES (${11}, ${'inner11'}, ${1.0}, ${true})`;
    });
  });
  const ids2 = (await sql`SELECT id FROM pj_items ORDER BY id`).map(r => String(r.id));
  check(ids2.join(',') === '1,2,3,10,11', `ids after nested sql.begin expected 1,2,3,10,11 got ${ids2.join(',')}`);
} catch (e) {
  failures.push('top-level postgres.js error: ' + (e.stack || e.message));
} finally {
  await Promise.allSettled([sql.end({ timeout: 5 }), sqlSimple.end({ timeout: 5 })]);
}

if (failures.length > 0) {
  console.error('POSTGRESJS_DRIVER_FAILED:\n' + failures.join('\n'));
  process.exit(1);
}
console.log('POSTGRESJS_DRIVER_OK postgres_version=4.4.0 prepare_both=true');
