# N12 Ruby pg PG::BasicTypeMapForResults / PG::BasicTypeMapForQueries qualification.
port = Integer(ARGV.fetch(0))
conn = PG.connect(host: '127.0.0.1', port: port, user: 'alice', dbname: 'appdb', sslmode: 'prefer')

conn.exec('CREATE TABLE rb_types (id INTEGER PRIMARY KEY, label TEXT, qty INTEGER, ok BOOLEAN, ratio REAL, data BYTEA)')

# Both constructors run CoderMapsBundle's pg_type JOIN pg_proc query at init — must succeed cleanly.
btm = PG::BasicTypeMapForResults.new(conn)
btq = PG::BasicTypeMapForQueries.new(conn)
btmr = PG::BasicTypeMapBasedOnResult.new(conn)
raise 'btmr coder count' unless btmr.coder_maps_bundle.map_for(0, :encoder).coders.length == 15
conn.type_map_for_results = btm
conn.type_map_for_queries = btq

conn.exec_params('INSERT INTO rb_types (id, label, qty, ok, ratio) VALUES ($1, $2, $3, $4, $5)', [1, 'ruby one', 10, true, 1.5])
conn.exec_params('INSERT INTO rb_types (id, label, qty, ok, ratio) VALUES ($1, $2, $3, $4, $5)', [2, 'ruby two', nil, false, 2.25])

rows = conn.exec('SELECT id, label, qty, ok, ratio FROM rb_types ORDER BY id').values
raise "unexpected rows #{rows.inspect}" unless rows == [[1, 'ruby one', 10, true, 1.5], [2, 'ruby two', nil, false, 2.25]]
classes = rows[0].map { |v| v.class.name }
raise "unexpected classes #{classes.inspect}" unless classes == %w[Integer String Integer TrueClass Float]
row2_classes = rows[1].map { |v| v&.class&.name }
raise "nil class handling #{row2_classes.inspect}" unless rows[1][2].nil? && row2_classes[3] == 'FalseClass' && row2_classes[4] == 'Float'

# bytea typed result decoding via BasicTypeMapForResults on COPY-loaded bytea.
conn.copy_data('COPY rb_types (id, data) FROM STDIN') do
  conn.put_copy_data("10\t\\\\x00ff\n11\t\\N\n")
end
brows = conn.exec('SELECT id, data FROM rb_types WHERE id >= 10 ORDER BY id').values
raise 'bytea row shape' unless brows.length == 2
raise 'bytea decode mismatch' unless brows[0][0] == 10 && brows[0][1].is_a?(String) && brows[0][1].bytes == [0, 255] && brows[1][1].nil?
# Delete temp bytea-only rows so count checks stay clean.
conn.exec('DELETE FROM rb_types WHERE id = 10')
conn.exec('DELETE FROM rb_types WHERE id = 11')

# Prepared statements with type maps.
conn.prepare('rb_ins_t', 'INSERT INTO rb_types (id, label, ok, ratio) VALUES ($1, $2, $3, $4)')
conn.exec_prepared('rb_ins_t', [3, 'prepared row', true, 0.5])
r3 = conn.exec('SELECT id, label, ok, ratio FROM rb_types WHERE id = 3').values[0]
raise "bad prepared row #{r3.inspect}" unless r3 == [3, 'prepared row', true, 0.5] && r3[0].is_a?(Integer)

# Transaction rollback with type maps active.
conn.exec('BEGIN')
conn.exec_params('INSERT INTO rb_types (id, label) VALUES ($1, $2)', [40, 'rolled back'])
conn.exec('ROLLBACK')
n40 = conn.exec('SELECT COUNT(*) FROM rb_types WHERE id = 40').getvalue(0, 0).to_i
raise 'rollback leaked' unless n40 == 0

# Savepoint recovery from unique violation with maps active, canary redaction.
conn.exec('BEGIN')
conn.exec_params('INSERT INTO rb_types (id, label) VALUES ($1, $2)', [50, 'before_sp'])
conn.exec('SAVEPOINT sp_t')
begin
  conn.exec_params('INSERT INTO rb_types (id, label) VALUES ($1, $2)', [1, 'CANARY_RUBY_MAP_DUP'])
  raise 'expected unique violation'
rescue PG::UniqueViolation => e
  code = e.result ? e.result.error_field(PG::Result::PG_DIAG_SQLSTATE) : nil
  raise "sqlstate #{code}" unless code == '23505'
  raise 'canary leaked' if e.message.include?('CANARY_RUBY_MAP_DUP')
end
conn.exec('ROLLBACK TO SAVEPOINT sp_t')
conn.exec_params('INSERT INTO rb_types (id, label) VALUES ($1, $2)', [51, 'after_sp'])
conn.exec('COMMIT')

final = conn.exec('SELECT id FROM rb_types ORDER BY id').values.map { |r| r[0] }
raise "unexpected final ids #{final.inspect}" unless final == [1, 2, 3, 50, 51]

# A fresh connection without type maps still sees raw text values (isolation check).
c2 = PG.connect(host: '127.0.0.1', port: port, user: 'alice', dbname: 'appdb', sslmode: 'prefer')
raw = c2.exec('SELECT id, label FROM rb_types WHERE id = 1').values[0]
raise 'raw mode on second conn' unless raw[0] == '1' && raw[1] == 'ruby one'
c2.close
conn.close
puts "RUBY_TYPEMAP_DRIVER_OK pg_version=#{PG::VERSION} libpq=#{PG.library_version} classes=#{classes.join(',')} bytea_typed=true savepoint_recovery=true"
