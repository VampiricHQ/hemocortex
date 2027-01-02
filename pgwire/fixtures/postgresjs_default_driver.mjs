// N12 postgres.js driver suite using DEFAULT options (fetch_types omitted -> default true).
// Stage path passed as argv[2] (contains node_modules/postgres), hc_pgwire port as argv[3].
import { pathToFileURL } from 'node:url'
import path from 'node:path'

const stage = process.argv[2]
const port = Number(process.argv[3])
const mod = await import(pathToFileURL(path.join(stage, 'node_modules/postgres/src/index.js')).href)
const postgres = mod.default

for (const prepare of [true, false]) {
  const sql = postgres({
    host: '127.0.0.1',
    port,
    user: 'alice',
    database: 'appdb',
    ssl: false,
    prepare,
    max: 4,
    idle_timeout: 5,
    connect_timeout: 5,
    // fetch_types intentionally omitted -> default true
  })
  try {
    if (sql.options.fetch_types !== true) throw new Error('expected fetch_types default true')
    const tbl = prepare ? 'pjs_def_p' : 'pjs_def_u'
    await sql.unsafe(`CREATE TABLE ${tbl} (id INTEGER PRIMARY KEY, label TEXT, qty INTEGER, ok BOOLEAN, ratio REAL)`)

    // Pool multiplexing across 12 concurrent template queries (max: 4)
    const concurrent = await Promise.all(
      Array.from({ length: 12 }, (_, i) => sql`SELECT ${i + 10} AS v`)
    )
    if (concurrent.length !== 12 || concurrent.some(r => typeof r[0].v !== 'string')) {
      throw new Error('unexpected concurrent int8 results: ' + JSON.stringify(concurrent[0]))
    }

    const ins = await sql`INSERT INTO ${sql(tbl)} (id, label, qty, ok, ratio) VALUES (${1}, ${'alpha'}, ${10}, ${true}, ${1.5}), (${2}, ${'beta'}, ${null}, ${false}, ${2.25})`
    if (ins.count !== 2) throw new Error('unexpected insert count ' + ins.count)

    const rows = await sql`SELECT id, label, qty, ok, ratio FROM ${sql(tbl)} ORDER BY id`
    if (rows.length !== 2 || rows[0].id !== '1' || rows[0].label !== 'alpha' || rows[0].qty !== '10' ||
        rows[0].ok !== true || rows[0].ratio !== 1.5 || rows[1].qty !== null || rows[1].ok !== false) {
      throw new Error('unexpected typed rows: ' + JSON.stringify(rows))
    }

    // Transaction commit + rollback on throw via sql.begin
    await sql.begin(async tx => {
      await tx`INSERT INTO ${tx(tbl)} (id, label) VALUES (${3}, ${'committed_tx'})`
    })
    try {
      await sql.begin(async tx => {
        await tx`INSERT INTO ${tx(tbl)} (id, label) VALUES (${4}, ${'rolled_back_tx'})`
        throw new Error('force rollback')
      })
      throw new Error('expected rollback error')
    } catch (e) {
      if (e.message !== 'force rollback') throw e
    }

    // Nested sql.begin (savepoints)
    await sql.begin(async tx => {
      await tx`INSERT INTO ${tx(tbl)} (id, label) VALUES (${5}, ${'outer_keep'})`
      try {
        await tx.begin(async inner => {
          await inner`INSERT INTO ${inner(tbl)} (id, label) VALUES (${6}, ${'inner_discard'})`
          throw new Error('inner rollback')
        })
      } catch (e) {
        if (e.message !== 'inner rollback') throw e
      }
    })

    // Duplicate error code 23505 with canary redaction
    const canary = 'CANARY_PJS_DEFAULT_DUP_77'
    let dupCode = ''
    let dupMsg = ''
    try {
      await sql`INSERT INTO ${sql(tbl)} (id, label) VALUES (${1}, ${canary})`
    } catch (e) {
      dupCode = e.code || ''
      dupMsg = e.message || ''
    }
    if (dupCode !== '23505' || dupMsg.includes(canary)) throw new Error('bad dup error ' + dupCode)

    const survivors = await sql`SELECT id, label FROM ${sql(tbl)} ORDER BY id`
    const ids = survivors.map(r => r.id)
    if (ids.join(',') !== '1,2,3,5' || survivors[3].label !== 'outer_keep') {
      throw new Error('unexpected survivors: ' + JSON.stringify(survivors))
    }
    await sql.end({ timeout: 3 })
    console.log(`PJS_DEFAULT_MODE_OK prepare=${prepare} fetch_types=true`)
  } catch (e) {
    console.error(`PJS_DEFAULT_FAIL prepare=${prepare} code=${e.code} msg=${e.message}`)
    try { await sql.end({ timeout: 1 }) } catch {}
    process.exit(1)
  }
}
console.log('POSTGRESJS_DEFAULT_DRIVER_OK postgres_version=4.4.0 fetch_types_default=true prepare_both=true')
