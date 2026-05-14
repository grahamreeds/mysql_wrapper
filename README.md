# MySQL Wrapper — Usage Guide

## Overview

This wrapper provides a thin, exception-safe C++ layer over the MariaDB/MySQL C client API. The main classes are:

| Class | Purpose |
|---|---|
| `mysql` | Connection handle; execute queries |
| `mysql_result` | Buffered result set from a `SELECT` |
| `mysql_statement` | Prepared statement with `?` parameters |
| `mysql_batch` | Multi-row batch insert/update helper |
| `mysql_transaction` | RAII transaction (commit/rollback) |
| `mysql_exception` | Exception type thrown on any error |

---

## Connecting

```cpp
mysql db;
db.connect("localhost", "user", "password", "my_database");
// Optional: set options before connecting
unsigned int timeout = 5;
db.set_option(MYSQL_OPT_CONNECT_TIMEOUT, &timeout);
db.connect("localhost", "user", "password", "my_database", 3306);
```

or 

```ini
[control]
host=db
port=3306
user=my_user
password=my_hard_password1!
```
```cpp
mysql db;

db.set_option(MYSQL_READ_DEFAULT_FILE, "../db.conf");
db.set_option(MYSQL_READ_DEFAULT_GROUP, "control");

db.connect("", "", "", database);  // database comes from elsewhere
```

---

## Queries Without Results

Use `query()` for `INSERT`, `UPDATE`, `DELETE`, `CREATE`, etc. — anything that does not return rows.

```cpp
// Plain string
db.query("DELETE FROM Sessions WHERE expired = 1");

// std::format-style template (prefer this over manual string building)
db.query("UPDATE Players SET score={} WHERE player_id={}", new_score, player_id);
db.query("INSERT INTO Log (message, level) VALUES ('{}', {})", msg, level);
```

> **Note:** `query()` uses `std::format` directly — it does **not** escape values automatically. Use `db.escape()` or prepared statements for untrusted user input.

---

## Queries With Results

Use `query_result()` to get a `mysql_result` you can iterate over.

### Fetching a single expected row

```cpp
auto result = db.query_result(
    "SELECT alliance_id FROM Alliances WHERE gamenumber={}", gamenumber);

auto row = result.fetch();
if (!row)
{
    throw std::runtime_error("No alliance found for game " + std::to_string(gamenumber));
}

int alliance_id = std::stoi(row[0]);          // Access by column index (0-based)
// or
int alliance_id = std::stoi(row("alliance_id")); // Access by column name
```

### Fetching multiple rows

The idiomatic loop uses a **single** `fetch()` call in the `while` condition:

```cpp
auto result = db.query_result(
    "SELECT player_id, name, score FROM Players WHERE game_id={}", game_id);

while (auto row = result.fetch())
{
    int   id    = std::stoi(row[0]);
    std::string name  = row[1];       // raw C string — copy into std::string
    int   score = std::stoi(row[2]);
    // ...
}
```

`fetch()` returns a `row` that converts to `false` when no more rows remain, so the `while` naturally terminates.

### DO NOT MIX THE CALL STYLES
ie:

```cpp
//  PROBLEMATIC — two separate fetch() calls
auto row = result.fetch();            // Fetch #1 — just to check existence
if (!row) { throw ...; }
while ((row = result.fetch()))        // Fetch #2 onwards — skips first row!
{
    // First row was already consumed above and is LOST
}
```

The first `fetch()` consumes the first row from the cursor. The `while` loop then starts from the **second** row, so you silently lose whatever was in row 0.

### Accessing columns

```cpp
// By zero-based index — fast, positional
const char* raw = row[0];              // nullptr for SQL NULL
std::string s   = row[1];             // implicit conversion

// By name — safer against column reordering
const char* raw = row("player_name");
int val = std::stoi(row("score"));

// NULL guard
if (row[2] != nullptr)
{
    int optional = std::stoi(row[2]);
}
```

---

## Escaping (for dynamic SQL fragments)

```cpp
std::string safe = db.escape(user_input);
db.query("INSERT INTO Notes (body) VALUES ('{}')", safe);
```

Prefer **prepared statements** over `escape()` for any user-supplied data.

---

## Prepared Statements

Use `prepare()` when you run the same query repeatedly or bind untrusted input.

```cpp
auto stmt = db.prepare(
    "INSERT INTO Events (game_id, player_id, type) VALUES (?, ?, ?)");

for (const auto& ev : events)
{
    stmt.bind_int(0, ev.game_id)
        .bind_int(1, ev.player_id)
        .bind_string(2, ev.type)
        .execute();
}
```

Binding is zero-based. `bind_int` and `bind_string` return `*this` so they chain fluently.

---

## Batch Inserts

`mysql_batch` accumulates `VALUES (...)` rows and flushes automatically when the row count or byte threshold is reached.

```cpp
auto batch = db.create_batch(
    "INSERT INTO PlayerStats (game_id, player_id, score) VALUES ",
    /*max_rows=*/500,
    /*max_bytes=*/512 * 1024);

for (const auto& s : stats)
{
    batch.add_row("({},{},{})", s.game_id, s.player_id, s.score);
}

batch.flush();  // Always flush at the end — partial final batch won't auto-flush
```

`add_row` uses `std::format` syntax. Always call `flush()` when you are done to send any remaining buffered rows.

---

## Transactions

`mysql_transaction` is RAII: if it goes out of scope without an explicit `commit()`, it **rolls back automatically**.

```cpp
{
    auto tx = db.begin_transaction();

    db.query("UPDATE Accounts SET balance={} WHERE id={}", new_bal, account_id);
    db.query("INSERT INTO AuditLog (account_id, delta) VALUES ({},{})",
             account_id, delta);

    tx.commit();  // Commit only if everything succeeded
}
// If an exception is thrown before commit(), destructor rolls back
```

Explicit rollback:

```cpp
auto tx = db.begin_transaction();
try
{
    // ...
    tx.commit();
}
catch (...)
{
    tx.rollback();   // explicit, then destructor is a no-op
    throw;
}
```

---

## Error Handling

All errors throw `mysql_exception`, which extends `std::runtime_error`.

```cpp
try
{
    db.connect("localhost", "user", "wrongpassword", "db");
}
catch (const mysql_exception& e)
{
    std::cerr << "Operation : " << e.operation()  << "\n";
    std::cerr << "Error code: " << e.error_code() << "\n";
    std::cerr << "SQLSTATE  : " << e.sql_state()  << "\n";
    std::cerr << "Message   : " << e.error_text() << "\n";
    std::cerr << "SQL       : " << e.sql()        << "\n";
    // e.what() contains all of the above in one formatted string
}
```

---

## Quick Reference

```cpp
// Connect
mysql db;
db.connect(host, user, password, database);

// Fire-and-forget query
db.query("UPDATE ... SET x={} WHERE id={}", x, id);

// Query with results — idiomatic loop
auto res = db.query_result("SELECT ... FROM ... WHERE id={}", id);
while (auto row = res.fetch())
{
    auto val = row("column_name");   // by name
    auto val = row[0];               // by index
}

// Prepared statement
auto stmt = db.prepare("INSERT INTO t VALUES (?,?)");
stmt.bind_int(0, 42).bind_string(1, "hello").execute();

// Batch insert
auto batch = db.create_batch("INSERT INTO t (a,b) VALUES ");
batch.add_row("({},{})", a, b);
batch.flush();

// Transaction
auto tx = db.begin_transaction();
db.query(...);
tx.commit();   // or tx.rollback(); destructor auto-rolls-back on exception
```