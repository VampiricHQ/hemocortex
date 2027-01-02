# N11 Ruby pg (libpq 19) COPY qualification against hc_pgwire on loopback.
require 'pg'

port = Integer(ARGV.fetch(0))
conn = PG.connect(host: '127.0.0.1', port: port, user: 'alice', dbname: 'appdb', sslmode: 'prefer')

conn.exec('CREATE TABLE rb_copy (id INTEGER PRIMARY KEY, body TEXT, qty INTEGER, flag BOOLEAN, score REAL, data BYTEA, note TEXT NOT NULL DEFAULT \'dflt\')')

# 1. COPY FROM STDIN text via Ruby pg copy_data block API.
conn.copy_data('COPY rb_copy (id, body, qty, flag, score, data) FROM STDIN') do
  conn.put_copy_data("1\talpha\\tbeta\\n\\\\gamma\t\\N\tt\t1.5\t\\\\x00ff\n")
  conn.put_copy_data("2\t\t7\tf\t-2.25\t\\N\n")
end

# 2. COPY TO STDOUT text via get_copy_data: byte-for-byte PostgreSQL COPY text format.
out = +''
conn.copy_data('COPY rb_copy (id, body, qty, flag, score, data) TO STDOUT') do
  while (chunk = conn.get_copy_data)
    out << chunk
  end
end
expected = "1\talpha\\tbeta\\n\\\\gamma\t\\N\tt\t1.5\t\\\\x00ff\n2\t\t7\tf\t-2.25\t\\N\n"
raise "unexpected COPY TO text: #{out.inspect}" unless out == expected

# Verify typed values and default note for omitted columns.
rows = conn.exec('SELECT id, body, qty, flag, score, data, note FROM rb_copy ORDER BY id')
raise 'row count' unless rows.ntuples == 2
r0 = rows[0]
raise "r0 body #{r0.inspect}" unless r0['body'] == "alpha\tbeta\n\\gamma"
raise 'r0 qty null' unless r0['qty'].nil?
raise 'r0 bool' unless r0['flag'] == 't'
raise 'r0 bytea hex' unless r0['data'] == '\\x00ff'
raise 'r0 note default' unless r0['note'] == 'dflt'
r1 = rows[1]
raise 'r1 body empty' unless r1['body'] == ''
raise 'r1 qty' unless r1['qty'] == '7'

# 3. Omitted column COPY list gets column default on server.
conn.copy_data('COPY rb_copy (id, body) FROM STDIN') do
  conn.put_copy_data("3\tdefaulted\n")
end
n3 = conn.exec("SELECT note FROM rb_copy WHERE id = 3").getvalue(0, 0)
raise "default note got #{n3}" unless n3 == 'dflt'

# 4. COPY CSV via Ruby pg copy_data.
conn.copy_data('COPY rb_copy (id, body, note) FROM STDIN WITH (FORMAT csv)') do
  conn.put_copy_data("10,\"comma, and \"\"quote\"\"\nline\",csvnote\n")
end
csv_v = conn.exec('SELECT body FROM rb_copy WHERE id = 10').getvalue(0, 0)
raise "csv body #{csv_v.inspect}" unless csv_v == "comma, and \"quote\"\nline"

# 5. Transactional COPY rollback on outer ROLLBACK (row 11 and 12 must vanish).
conn.exec('BEGIN')
conn.copy_data('COPY rb_copy (id, body) FROM STDIN') do
  conn.put_copy_data("11\ttx_a\n12\ttx_b\n")
end
mid = conn.exec('SELECT COUNT(*) FROM rb_copy WHERE id = 11').getvalue(0, 0).to_i
raise "tx visibility #{mid}" unless mid == 1
conn.exec('ROLLBACK')
after_rb = conn.exec('SELECT COUNT(*) FROM rb_copy WHERE id = 11').getvalue(0, 0).to_i
after_rb2 = conn.exec('SELECT COUNT(*) FROM rb_copy WHERE id = 12').getvalue(0, 0).to_i
raise 'tx rollback leaked rows' unless after_rb == 0 && after_rb2 == 0

# 6. Duplicate key in COPY: 23505, canary not echoed, whole block discarded on rollback.
begin
  conn.transaction do
    conn.copy_data('COPY rb_copy (id, body) FROM STDIN') do
      conn.put_copy_data("12\tgood_text\n")
      # Intentional duplicate PK id=1 with canary value
      conn.put_copy_data("1\tCANARY_DUP_VALUE_SHOULD_NOT_LEAK\n")
    end
  end
  raise 'expected duplicate key error'
rescue PG::UniqueViolation => e
  code = e.result ? e.result.error_field(PG::Result::PG_DIAG_SQLSTATE) : nil
  raise "sqlstate #{code}" unless code == '23505'
  raise 'canary leaked in ruby error' if e.message.include?('CANARY_DUP_VALUE_SHOULD_NOT_LEAK')
end
conn.exec('ROLLBACK') if conn.transaction_status != PG::PQTRANS_IDLE
left = conn.exec('SELECT COUNT(*) FROM rb_copy WHERE id = 12').getvalue(0, 0).to_i
raise 'partial COPY leaked in failed tx' unless left == 0

# 7. Raising inside copy_data block triggers CopyFail on server -> partial row discarded, session reusable.
begin
  conn.copy_data('COPY rb_copy (id, body) FROM STDIN') do
    conn.put_copy_data("20\tpartial_before_fail\n")
    raise RuntimeError, 'CANARY_RUBY_ABORT_77'
  end
  raise 'expected RuntimeError'
rescue RuntimeError => e
  raise 'wrong exception' unless e.message == 'CANARY_RUBY_ABORT_77'
end
# Drain any pending server results if pg left them queued (copy_data handles this internally in pg).
conn.exec('ROLLBACK') if conn.transaction_status != PG::PQTRANS_IDLE
partial = conn.exec('SELECT COUNT(*) FROM rb_copy WHERE id = 20').getvalue(0, 0).to_i
raise "CopyFail partial row persisted: #{partial}" unless partial == 0
healthy = conn.exec('SELECT COUNT(*) FROM rb_copy').getvalue(0, 0).to_i
raise "unexpected final count #{healthy}" unless healthy == 4 # ids 1, 2, 3, 10

conn.close
puts "RUBY_PG_COPY_OK pg_version=#{PG::VERSION} libpq=#{PG.library_version} text_csv=true tx_rollback=true copyfail_rollback=true"
