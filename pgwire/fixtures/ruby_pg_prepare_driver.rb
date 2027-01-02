# frozen_string_literal: true

# N14 Ruby pg live driver contract for SQL PREPARE / EXECUTE on hc_pgwire.
require "pg"

port = Integer(ARGV.fetch(0), 10)
c = PG.connect(host: "127.0.0.1", port: port, user: "alice", dbname: "appdb", connect_timeout: 10)

def check(cond, msg)
  raise "N14 Ruby pg check failed: #{msg}" unless cond
end

def sqlstate_of(e)
  e.result ? e.result.error_field(PG::Result::PG_DIAG_SQLSTATE) : nil
end

def expect_sqlstate(sqlstate, label)
  begin
    yield
  rescue PG::Error => e
    got = sqlstate_of(e)
    raise "#{label}: expected SQLSTATE #{sqlstate}, got #{got.inspect} (#{e.message})" unless got == sqlstate
    return got
  end
  raise "#{label}: expected PG::Error SQLSTATE #{sqlstate}, but statement succeeded"
end

r = c.exec("CREATE TABLE rb_n14 (id INTEGER PRIMARY KEY, label TEXT NOT NULL, qty INTEGER)")
check(r.cmd_status == "CREATE TABLE", "create tag")
c.exec("INSERT INTO rb_n14 VALUES (1, 'ruby-one', 10)")
c.exec("INSERT INTO rb_n14 VALUES (2, 'ruby-two', 20)")

# Basic PREPARE / EXECUTE via simple Query.
r = c.exec("PREPARE rb_sel (INTEGER) AS SELECT id, label FROM rb_n14 WHERE id = $1")
check(r.cmd_status == "PREPARE", "PREPARE tag got #{r.cmd_status}")
r = c.exec("EXECUTE rb_sel(2)")
check(r.cmd_status == "SELECT 1", "EXECUTE select tag got #{r.cmd_status}")
check(r.to_a == [{ "id" => "2", "label" => "ruby-two" }], "EXECUTE rows #{r.to_a.inspect}")

# Literal-only coercions and errors with exact SQLSTATEs.
check(c.exec("EXECUTE rb_sel('1')").to_a == [{ "id" => "1", "label" => "ruby-one" }], "string int literal")
check(c.exec("EXECUTE rb_sel(NULL)").to_a == [], "NULL literal")
expect_sqlstate("42P05", "duplicate PREPARE") { c.exec("PREPARE rb_sel AS SELECT 1") }
expect_sqlstate("26000", "missing EXECUTE") { c.exec("EXECUTE rb_missing_n14") }
expect_sqlstate("42601", "wrong arity") { c.exec("EXECUTE rb_sel(1, 2)") }
expect_sqlstate("22P02", "bad int literal") { c.exec("EXECUTE rb_sel('abc')") }

# Extended unnamed-statement execution of EXECUTE / PREPARE via exec_params (0 outer params).
r = c.exec_params("EXECUTE rb_sel(1)", [])
check(r.to_a == [{ "id" => "1", "label" => "ruby-one" }], "exec_params EXECUTE #{r.to_a.inspect}")
expect_sqlstate("08P01", "outer bind param count on EXECUTE") { c.exec_params("EXECUTE rb_sel($1)", ["1"]) }
expect_sqlstate("42P02", "unresolved $n inside EXECUTE with 0 outer params") { c.exec_params("EXECUTE rb_sel($1)", []) }
check(c.exec_params("PREPARE rb_ep (INTEGER) AS SELECT label FROM rb_n14 WHERE id = $1", []).cmd_status == "PREPARE", "exec_params PREPARE tag")
check(c.exec("EXECUTE rb_ep(2)").to_a == [{ "label" => "ruby-two" }], "exec_params prepared stmt")

# Shared namespace: SQL EXECUTE of wire-prepared statement and wire exec_prepared of SQL-prepared.
c.prepare("rb_wire", "SELECT id, label FROM rb_n14 WHERE id = $1")
expect_sqlstate("42P05", "SQL PREPARE over wire name") { c.exec("PREPARE rb_wire AS SELECT 1") }
check(c.exec("EXECUTE rb_wire(2)").to_a == [{ "id" => "2", "label" => "ruby-two" }], "SQL EXECUTE wire name")
check(c.exec_prepared("rb_sel", [1]).to_a == [{ "id" => "1", "label" => "ruby-one" }], "wire exec_prepared SQL name")
c.deallocate("rb_wire") if c.respond_to?(:deallocate)
c.exec("DEALLOCATE rb_wire")
expect_sqlstate("26000", "EXECUTE after DEALLOCATE") { c.exec("EXECUTE rb_wire(1)") }

# Non-transactional PREPARE survival and failed-transaction 25P02.
c.exec("BEGIN")
c.exec("PREPARE rb_survive AS SELECT label FROM rb_n14 WHERE id = $1")
c.exec("INSERT INTO rb_n14 VALUES (30, 'rolled-back', 30)")
c.exec("ROLLBACK")
check(c.exec("EXECUTE rb_survive(2)").to_a == [{ "label" => "ruby-two" }], "PREPARE survives ROLLBACK")
check(c.exec("SELECT COUNT(*) AS n FROM rb_n14 WHERE id = 30").to_a == [{ "n" => "0" }], "INSERT rolled back")

c.exec("BEGIN")
expect_sqlstate("23505", "duplicate pk aborts tx") { c.exec("INSERT INTO rb_n14 VALUES (1, 'dup', 1)") }
expect_sqlstate("25P02", "EXECUTE in failed tx") { c.exec("EXECUTE rb_sel(1)") }
expect_sqlstate("25P02", "PREPARE in failed tx") { c.exec("PREPARE rb_after_fail AS SELECT 1") }
c.exec("ROLLBACK")
check(c.exec("EXECUTE rb_sel(2)").to_a == [{ "id" => "2", "label" => "ruby-two" }], "healthy after ROLLBACK")

c.exec("DISCARD ALL")
expect_sqlstate("26000", "EXECUTE after DISCARD ALL") { c.exec("EXECUTE rb_sel(1)") }

c.close
puts "N14_RUBY_PG_OK"
