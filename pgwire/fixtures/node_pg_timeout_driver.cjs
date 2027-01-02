// N13 node-postgres startup GUC and statement_timeout live differential script.
// Runs against PostgreSQL 18 (with password) and hc_pgwire (trust) with identical assertions.
// Args: <stage_dir_with_node_modules_pg> <port> <user> <database> <password_or_empty> <slow_sql>
const path = require('path')
const stage = process.argv[2]
const port = Number(process.argv[3])
const user = process.argv[4]
const database = process.argv[5]
const password = process.argv[6] || undefined
const slowSql = process.argv[7]
const { Client } = require(path.join(stage, 'node_modules', 'pg'))

async function main() {
  const cfg = {
    host: '127.0.0.1',
    port,
    user,
    database,
    ssl: false,
    connectionTimeoutMillis: 10000,
    query_timeout: 0,
    statement_timeout: 10,
    idle_in_transaction_session_timeout: 8000,
    application_name: 'node_pg_timeout_n13',
  }
  if (password) cfg.password = password

  const client = new Client(cfg)
  await client.connect()
  try {
    const show = await client.query('SHOW statement_timeout')
    const st = show.rows[0].statement_timeout
    if (st !== '10ms') throw new Error('expected statement_timeout startup 10ms, got ' + JSON.stringify(st))

    const showIdle = await client.query('SHOW idle_in_transaction_session_timeout')
    if (showIdle.rows[0].idle_in_transaction_session_timeout !== '8s') {
      throw new Error('unexpected startup idle_in_transaction_session_timeout: ' + JSON.stringify(showIdle.rows[0]))
    }

    // statement_timeout = 10 from startup option -> slow statement must fail 57014 with PG's exact timeout message.
    let code = '', msg = ''
    try {
      await client.query(slowSql)
    } catch (e) {
      code = e.code || ''
      msg = e.message || ''
    }
    if (code !== '57014' || msg !== 'canceling statement due to statement timeout') {
      throw new Error('expected 57014 statement timeout, got code=' + code + ' msg=' + JSON.stringify(msg))
    }
    const showAfter = await client.query('SHOW statement_timeout')
    if (showAfter.rows[0].statement_timeout !== '10ms') throw new Error('statement_timeout not retained after timeout')
    await client.query('SET statement_timeout = 0')
    const after = await client.query('SELECT 1')
    if (!after || after.rows.length !== 1) throw new Error('session unusable after timeout')

    // statement_timeout = 0 disables timeout: timeout check of startup GUC via RESET/SET
    await client.query('SET statement_timeout = 5000')
    const fast = await client.query('SELECT 1')
    if (fast.rows.length !== 1) throw new Error('unexpected fast query result')

    // Explicit BEGIN timeout inside transaction aborts tx ('E') until ROLLBACK (57014 on both)
    await client.query('SET statement_timeout = 0')
    await client.query('BEGIN')
    await client.query('SET statement_timeout = 10')
    let txCode = ''
    try {
      await client.query(slowSql)
    } catch (e) {
      txCode = e.code || ''
    }
    if (txCode !== '57014') throw new Error('expected 57014 inside BEGIN, got ' + txCode)
    await client.query('ROLLBACK')
    const postRb = await client.query('SHOW statement_timeout')
    if (postRb.rows[0].statement_timeout !== '0') {
      throw new Error('expected statement_timeout GUC reverted to pre-BEGIN 0 on ROLLBACK, got ' + postRb.rows[0].statement_timeout)
    }

    await client.end()
    console.log('NODE_PG_TIMEOUT_DRIVER_OK startup_10ms=true timeout_57014_msg_exact=true tx_abort_and_recovery=true')
  } catch (e) {
    try { await client.end() } catch (_) {}
    throw e
  }
}

main().catch(e => { console.error('NODE_PG_TIMEOUT_DRIVER_FAIL', e && e.stack || e); process.exit(1) })
