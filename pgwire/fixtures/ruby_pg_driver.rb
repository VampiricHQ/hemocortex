# Real Ruby pg gem journey against a loopback hc_pgwire server.
# Run with: ruby -rpg ruby_pg_driver.rb <port>. Fictional data only.
require 'pg'

port = Integer(ARGV.fetch(0))
failures = []

def check(cond, msg, failures)
  failures << msg unless cond
end

def sqlstate_of(e)
  e.result ? e.result.error_field(PG::Result::PG_DIAG_SQLSTATE) : nil
end

c = PG.connect(host: '127.0.0.1', port: port, user: 'alice', dbname: 'appdb', sslmode: 'prefer')
begin
  check(c.status == PG::CONNECTION_OK, 'connection status ok', failures)
  check(c.protocol_version == 3, 'protocol version 3', failures)
  check(c.server_version == 160000, "server_version 160000, got #{c.server_version}", failures)
  check(c.parameter_status('hemocortex_engine') == 'hemocortex', 'hemocortex_engine status', failures)
  check(!c.parameter_status('hemocortex_version').to_s.empty?, 'hemocortex_version status', failures)
  check(!c.ssl_in_use?, 'no TLS in use', failures)

  c.exec('CREATE TABLE rdrv_items (id INTEGER PRIMARY KEY, name TEXT NOT NULL, price REAL, ok BOOLEAN, data BYTEA)')
  # Bytea bound through OID 0 INSERT column mapping; null for second row.
  c.exec_params('INSERT INTO rdrv_items VALUES ($1, $2, $3, $4, $5)', [1, 'alpha', 1.25, true, %q(\x0010ff)])
  c.exec_params('INSERT INTO rdrv_items VALUES ($1, $2, $3, $4, $5)', [2, 'beta', 2.5, false, nil])

  r = c.exec_params('SELECT id, name, price, ok, data FROM rdrv_items WHERE id = $1', [1])
  oids = (0...r.nfields).map { |i| r.ftype(i) }
  check(oids == [20, 25, 701, 16, 17], "exec_params OIDs #{oids.inspect}", failures)
  check(r[0]['name'] == 'alpha' && r[0]['data'] == %q(\x0010ff), "bytea/text row #{r.to_a.inspect}", failures)
  check(r.ftype(4) == 17, 'bytea OID 17', failures)

  null_bytea = c.exec_params('SELECT data FROM rdrv_items WHERE id = $1', [2])
  check(null_bytea.ftype(0) == 17, "NULL-only bytea column ftype 17, got #{null_bytea.ftype(0)}", failures)

  empty = c.exec_params('SELECT id, name, price, ok, data FROM rdrv_items WHERE id = $1', [999])
  eoids = (0...empty.nfields).map { |i| empty.ftype(i) }
  check(eoids == [20, 25, 701, 16, 17], "empty exec_params OIDs #{eoids.inspect}", failures)

  # Prepared statement and re-prepare after DEALLOCATE.
  c.prepare('r_by_id', 'SELECT id, name FROM rdrv_items WHERE id = $1')
  2.times do
    rp = c.exec_prepared('r_by_id', [2])
    check(rp.values == [['2', 'beta']], "exec_prepared row #{rp.values.inspect}", failures)
  end
  c.exec('DEALLOCATE r_by_id')
  c.prepare('r_by_id', 'SELECT name FROM rdrv_items WHERE id = $1')
  check(c.exec_prepared('r_by_id', [1]).values == [['alpha']], 're-prepare after DEALLOCATE', failures)

  # Ruby transaction block commits.
  c.transaction do |tx|
    tx.exec("INSERT INTO rdrv_items VALUES (10, 'tx_block', 1.0, true, NULL)")
  end
  check(c.transaction_status == PG::PQTRANS_IDLE, 'after transaction block idle', failures)

  # Savepoint recovery on real SQLSTATE 23505 and canary redaction.
  c.exec('BEGIN')
  c.exec('SAVEPOINT sp_rb')
  begin
    c.exec("INSERT INTO rdrv_items VALUES (1, 'CANARY_RUBY_SECRET_99', 0, false, NULL)")
    failures << 'duplicate insert did not raise'
  rescue PG::UniqueViolation => e
    check(sqlstate_of(e) == '23505', "unique SQLSTATE #{sqlstate_of(e)}", failures)
    check(!e.message.include?('CANARY_RUBY_SECRET_99'), "error leaked canary: #{e.message}", failures)
  end
  check(c.transaction_status == PG::PQTRANS_INERROR, 'INERROR after duplicate in tx', failures)
  c.exec('ROLLBACK TO SAVEPOINT sp_rb')
  check(c.transaction_status == PG::PQTRANS_INTRANS, 'INTRANS after rollback to savepoint', failures)
  c.exec("INSERT INTO rdrv_items VALUES (11, 'kept', 1.5, true, NULL)")
  c.exec('RELEASE SAVEPOINT sp_rb')
  c.exec('COMMIT')
  check(c.transaction_status == PG::PQTRANS_IDLE, 'idle after commit', failures)

  # Failed explicit transaction COMMIT -> ROLLBACK tag.
  c.exec('BEGIN')
  begin
    c.exec("INSERT INTO rdrv_items VALUES (1, 'dup', 0, false, NULL)")
  rescue PG::UniqueViolation
  end
  rc = c.exec('COMMIT')
  check(rc.cmd_status == 'ROLLBACK' && c.transaction_status == PG::PQTRANS_IDLE, "COMMIT on failed tx -> #{rc.cmd_status}", failures)

  # Live cancellation on extended async query via Ruby pg cancel (separate socket).
  # rdrv_items is tiny, so build a bigger table for a reliably long scan.
  c.exec('CREATE TABLE rbig (id INTEGER PRIMARY KEY, v TEXT NOT NULL)')
  vals = (1..1600).map { |i| "(#{i}, 'abcdefghij')" }.join(',')
  c.exec("INSERT INTO rbig VALUES #{vals}")

  slow_join = 'SELECT COUNT(*) FROM rbig a JOIN rbig b ON length(a.v) > 1000000'
  [false, true].each do |extended|
    err = nil
    t0 = Time.now
    th = Thread.new do
      begin
        if extended
          c.async_exec_params(slow_join, [])
        else
          c.async_exec(slow_join)
        end
      rescue => e
        err = e
      end
    end
    sleep 0.03
    begin
      c.cancel
    rescue => ce
      failures << "c.cancel raised #{ce.class}: #{ce.message}"
    end
    th.join(25) or failures << 'cancelled thread timed out'
    while (extra = c.get_result)
      # drain any remaining results
    end
    st = sqlstate_of(err) if err
    check(err.is_a?(PG::QueryCanceled) || st == '57014', "live cancel (#{extended ? 'extended' : 'simple'}) class=#{err.class} sqlstate=#{st}", failures)
    check(c.transaction_status == PG::PQTRANS_IDLE, 'idle after live cancel', failures)
    check(c.exec('SELECT COUNT(*) FROM rbig').values == [['1600']], 'query usable after live cancel', failures)
  end

  # Idle cancels must never affect subsequent simple or extended queries.
  3.times { c.cancel }
  check(c.exec('SELECT COUNT(*) FROM rbig').values == [['1600']], 'simple query after idle cancels not cancelled', failures)
  check(c.exec_params('SELECT v FROM rbig WHERE id = $1', [7]).values == [['abcdefghij']], 'extended query after idle cancels not cancelled', failures)

  run_discard = c.exec('DISCARD ALL')
  check(run_discard.cmd_status == 'DISCARD ALL', 'DISCARD ALL command tag', failures)
ensure
  c.close
end

if failures.any?
  warn "RUBY DRIVER FAILED (#{failures.size}):\n" + failures.join("\n")
  exit 1
end
puts "RUBY_PG_DRIVER_OK libpq=#{PG.library_version}"
