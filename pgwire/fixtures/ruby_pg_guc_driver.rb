# frozen_string_literal: true

# N15 Ruby pg (libpq 19) live GUC / ParameterStatus contract for hc_pgwire.
require "pg"

port = Integer(ARGV.fetch(0), 10)
c = PG.connect(host: "127.0.0.1", port: port, user: "n15user", dbname: "appdb", connect_timeout: 10)

def check(cond, msg)
  raise "N15 Ruby pg GUC check failed: #{msg}" unless cond
end

def expect_sqlstate(code, label)
  begin
    yield
  rescue PG::Error => e
    got = e.result ? e.result.error_field(PG::Result::PG_DIAG_SQLSTATE) : nil
    raise "#{label}: expected SQLSTATE #{code}, got #{got.inspect}" unless got == code
    return got
  end
  raise "#{label}: expected error #{code}, but succeeded"
end

def show_val(c, sql)
  r = c.exec(sql)
  check(r.cmd_status == "SHOW", "tag for #{sql} was #{r.cmd_status}")
  r.getvalue(0, 0)
end

check(c.parameter_status("TimeZone") == "UTC", "startup TimeZone parameter_status")
check(c.parameter_status("IntervalStyle") == "postgres", "startup IntervalStyle parameter_status")

r = c.exec("SHOW timezone")
check(r.fields == ["TimeZone"] && r.getvalue(0, 0) == "UTC", "SHOW timezone label/value")
r = c.exec("SHOW intervalstyle")
check(r.fields == ["IntervalStyle"] && r.getvalue(0, 0) == "postgres", "SHOW intervalstyle label/value")
check(c.exec("SHOW server_encoding").getvalue(0, 0) == "UTF8", "server_encoding")
check(c.exec("SHOW integer_datetimes").getvalue(0, 0) == "on", "integer_datetimes")
check(c.exec("SHOW is_superuser").getvalue(0, 0) == "off", "is_superuser")

c.exec("SET TIME ZONE '+00:00'")
check(c.parameter_status("TimeZone") == "+00:00", "TimeZone ParameterStatus after SET")
check(show_val(c, "SHOW timezone") == "+00:00", "SHOW timezone after SET")

c.exec("BEGIN")
c.exec("SET LOCAL timezone = 'UTC'")
c.exec("SET intervalstyle = 'iso_8601'")
check(show_val(c, "SHOW timezone") == "UTC", "SHOW inside tx")
check(c.parameter_status("TimeZone") == "UTC", "parameter_status inside tx")
check(show_val(c, "SHOW intervalstyle") == "iso_8601", "intervalstyle inside tx")
c.exec("COMMIT")
check(show_val(c, "SHOW timezone") == "+00:00", "SET LOCAL reverted at COMMIT")
check(c.parameter_status("TimeZone") == "+00:00", "TimeZone ParameterStatus reverted at COMMIT")
check(show_val(c, "SHOW intervalstyle") == "iso_8601", "plain SET committed")
check(c.parameter_status("IntervalStyle") == "iso_8601", "IntervalStyle ParameterStatus committed")

c.exec("BEGIN")
c.exec("SET intervalstyle = 'sql_standard'")
c.exec("ROLLBACK")
check(show_val(c, "SHOW intervalstyle") == "iso_8601", "ROLLBACK restored intervalstyle")
check(c.parameter_status("IntervalStyle") == "iso_8601", "IntervalStyle ParameterStatus on ROLLBACK")

c.exec("RESET ALL")
check(show_val(c, "SHOW timezone") == "UTC" && show_val(c, "SHOW intervalstyle") == "postgres", "RESET ALL defaults")
c.exec("SET intervalstyle = 'iso_8601'")
c.exec("DISCARD ALL")
check(show_val(c, "SHOW intervalstyle") == "postgres", "DISCARD ALL resets intervalstyle")
check(c.parameter_status("IntervalStyle") == "postgres", "DISCARD ALL ParameterStatus")

expect_sqlstate("42704", "SHOW time_zone underscore") { c.exec("SHOW time_zone") }
expect_sqlstate("42704", "SET time_zone underscore") { c.exec("SET time_zone = 'UTC'") }
expect_sqlstate("55P02", "SET server_encoding") { c.exec("SET server_encoding = 'UTF8'") }
expect_sqlstate("22023", "SET invalid intervalstyle") { c.exec("SET intervalstyle = 'nope'") }

r = c.exec_params("SHOW intervalstyle", [])
check(r.fields == ["IntervalStyle"] && r.getvalue(0, 0) == "postgres", "exec_params SHOW intervalstyle")
check(c.transaction_status == PG::PQTRANS_IDLE, "final transaction status idle")

c.close
puts "N15_RUBY_GUC_OK"
