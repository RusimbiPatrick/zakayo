<div align="center">

<pre>
███████╗  █████╗  ██╗  ██╗  █████╗  ██╗   ██╗  ██████╗ 
╚══███╔╝ ██╔══██╗ ██║ ██╔╝ ██╔══██╗ ╚██╗ ██╔╝ ██╔═══██╗
  ███╔╝  ███████║ █████╔╝  ███████║  ╚████╔╝  ██║   ██║
 ███╔╝   ██╔══██║ ██╔═██╗  ██╔══██║   ╚██╔╝   ██║   ██║
███████╗ ██║  ██║ ██║  ██╗ ██║  ██║    ██║    ╚██████╔╝
╚══════╝ ╚═╝  ╚═╝ ╚═╝  ╚═╝ ╚═╝  ╚═╝    ╚═╝     ╚═════╝ 
</pre>

<h3>A SQL-Like Relational Database Engine, Built From Scratch in C++20</h3>

[![C++20](https://img.shields.io/badge/C++-20-00599C?style=flat-square&logo=c%2B%2B&logoColor=white)](https://en.cppreference.com/w/cpp/20)
[![License: MIT](https://img.shields.io/badge/License-MIT-22c55e?style=flat-square)](LICENSE)
[![Status](https://img.shields.io/badge/Status-Active-22c55e?style=flat-square)]()
[![Dependencies](https://img.shields.io/badge/Dependencies-Zero-f97316?style=flat-square)]()

<p>
<strong>Zakayo</strong> is a fully self-contained relational database engine and query language interpreter.<br/>
It parses, validates, and executes a rich SQL-like query language against a typed, in-memory data model —<br/>
with support for multi-database management, multi-table joins, grouped aggregate functions, nested subqueries, pattern matching, and custom disk persistence.
</p>

</div>

---

## Table of Contents

- [Overview](#overview)
- [Architecture](#architecture)
- [Features](#features)
- [Transactions & ACID](#transactions--acid)
- [Data Types](#data-types)
- [Error Diagnostics](#error-diagnostics)
- [Syntax Reference](#syntax-reference)
- [Project Structure](#project-structure)
- [File Documentation](#file-documentation)
- [Getting Started](#getting-started)
- [License](#license)

---

## Overview

Zakayo is built **100% from scratch in modern C++20** with zero external dependencies — no third-party parsing libraries, no embedded engines, no code generators. Every layer is a custom, hand-written implementation:

| Layer | Description |
|-------|-------------|
| **Lexer** | Hand-rolled character-level tokenizer producing a typed `Token` stream from raw `.zk` text |
| **Parser** | Recursive-descent parser that validates grammar and dispatches to per-command sub-parsers |
| **Engine** | Custom in-memory table structures with strict type validation, multi-condition filtering, sorting, grouped aggregate computation, nested subqueries, and multi-table joins |
| **Persistence** | Atomic `snapshot.zdb` serialization with fsync + rename commits, plus a read-only fallback for legacy per-table files |
| **Concurrency** | Database-scoped shared/exclusive locking: many concurrent readers, one writer, and serializable explicit transactions |
| **Diagnostics** | Three-tier exception hierarchy (`Syntax / Type / Runtime`) with exact line, column, and lexeme reporting |

### Modern C++20

The whole engine is written against the C++20 standard library:

- `std::variant`-backed `Cell` values — no hand-maintained type tag or raw union
- `std::ranges` algorithms for sorting and filtering, plus `std::span` view parameters
- `std::format` for diagnostics and aligned table rendering
- `std::string_view` throughout the lexer/parser boundary, `std::filesystem::path` for every disk path
- `std::optional`, `std::erase`, `std::cmp_less`, designated initializers, and `starts_with` / `ends_with`

---

## Architecture

A raw `.zk` script flows through a clean, linear pipeline from text to executed operations:

```
 .zk Script
      │
      ▼
 ┌───────────────────────┐
 │      src/main.cpp     │  Reads script · strips -- comments · splits on ';' · drives pipeline
 └──────────┬────────────┘
            │
            ▼
 ┌───────────────────────┐
 │  parser/tokenizer     │  Raw text  ──►  typed Token stream
 │                       │  (keywords, identifiers, operators, literals)
 └──────────┬────────────┘
            │
            ▼
 ┌───────────────────────┐
 │  parser/parser        │  Recursive-descent · validates grammar
 │                       │  dispatches to per-command sub-parsers
 └──────────┬────────────┘
            │
            ├───────────────────────────────────────────┐
            ▼                                           ▼
 ┌───────────────────────┐                 ┌──────────────────────────┐
 │  core + database      │                 │  query + output          │
 │                       │                 │                          │
 │  Cell · Row           │                 │  Condition evaluation    │
 │  Column · Table       │                 │  Column lookup           │
 │  Database             │                 │  Table rendering         │
 │  DatabaseManager      │                 │  Aggregate rendering     │
 └───────────────────────┘                 └──────────────────────────┘
            │
            ▼
 ┌───────────────────────┐
 │  diagnostics          │  SyntaxException · TypeException · RuntimeException
 │                       │  line / column / lexeme diagnostics
 └───────────────────────┘
```

### Architecture diagram

```mermaid
classDiagram
    class main {
        +run(script)
        +dispatch(statement)
    }
    class DatabaseManager {
        +createDatabase()
        +use(name)
        +executeStatement(sql)
        +beginTransaction()
        +commit()
        +rollback()
        +save()
        +load()
    }
    class Database {
        +tables
        +save()
        +load()
        +rollbackSnapshot()
        +swapState()
    }
    class Table {
        +columns
        +rows
        +insertRow()
        +updateCell()
    }
    class Row {
        +cells
    }
    class Cell {
        +value
    }
    class Column {
        +name
        +type
    }
    class Parser {
        +parse(statement)
    }
    class Tokenizer {
        +tokenize(text)
    }
    class Evaluator {
        +evaluateCondition()
        +evaluateAggregate()
    }
    class TablePrinter {
        +printResult()
    }
    class diagnostics {
        <<exception>>
        SyntaxException
        TypeException
        RuntimeException
    }
    class AtomicFile {
        +writeAtomically()
    }
    main --> Parser : drives
    Parser --> Tokenizer : lexes
    Parser --> DatabaseManager : dispatches
    DatabaseManager ..> Database : owns
    Database ..> Table : owns
    Table ..> Row : contains
    Row ..> Cell : contains
    Table ..> Column : defines
    Parser ..> Evaluator : uses
    Parser ..> TablePrinter : renders
    Parser ..> diagnostics : throws
    Parser ..> AtomicFile : persists
```

---

## Features

### 🗄️ Database Management

| Command | Description |
|---------|-------------|
| `CREATE DATABASE` | Creates a new database and registers it on disk |
| `DROP DATABASE` | Deletes the database directory and all its files |
| `USE` | Selects a database and loads it into memory |
| `SHOW DATABASES` | Lists all known databases |
| `SAVE` | Atomically writes the current database snapshot to disk |
| `LOAD` | Reloads the latest committed snapshot into memory |
| `BEGIN` / `START TRANSACTION` | Starts an explicit transaction |
| `COMMIT` | Atomically persists all work in the active transaction |
| `ROLLBACK` | Restores the database to its state at `BEGIN` |

> **Registry:** On startup, `DatabaseManager` reads `databases/databases.meta`. The registry itself is replaced atomically, so a crash cannot leave a half-written list of database names.

### 🗃️ Table Management

| Command | Description |
|---------|-------------|
| `CREATE TABLE` | Creates a typed table; detects and rejects duplicate column names |
| `DROP TABLE` | Removes the table and atomically commits the updated database snapshot |
| `TRUNCATE TABLE` | Clears all rows; preserves the schema |
| `RENAME TABLE ... TO` | Renames a table and commits the change in one atomic snapshot replacement |
| `RENAME COLUMN ... TO ... FROM` | Renames a column and commits the updated schema |
| `ALTER TABLE ... ADD` | Adds one or more columns; existing rows receive `NULL` for new columns |
| `ALTER TABLE ... DROP` | Drops one or more columns and removes their data from all existing rows |
| `SHOW TABLES` | Lists all tables in the active database |
| `SHOW COLUMNS FROM` | Displays column names and types in a formatted table |

### ✏️ Data Manipulation

- **Multi-row `INSERT`** — insert multiple rows in one statement; every row is validated for type and column count
- **`SELECT *` or column-selective** — choose specific columns or all at once
- **Column aliasing** — `SELECT col AS alias` renames headers in the output
- **`DISTINCT`** — deduplicates result rows across all selected columns
- **Multi-column `UPDATE`** — `SET col1 = v1, col2 = v2` in one statement; supports `WHERE` and `LIMIT`
- **`DELETE`** — targeted via `WHERE` or full-table; supports `LIMIT`
- **`NULL` values** — insertable, storable, assignable with `UPDATE`, and accepted by every column type. Comparisons against `NULL` never match a row.

### 🔗 Joins

All four join types are supported. The `ON` condition uses `table.column = table.column` dot-notation.

| Join Type | Behaviour |
|-----------|-----------|
| `INNER JOIN` / `JOIN` | Only rows with a match in both tables |
| `LEFT JOIN` | All left rows; NULLs for unmatched right rows |
| `RIGHT JOIN` | All right rows; NULLs for unmatched left rows |
| `FULL JOIN` / `FULL OUTER JOIN` | All rows from both tables; NULLs where no match |

> **Note:** Joins support `SELECT *` and column-selective queries. `WHERE`, `ORDER BY`, and `LIMIT` are not composable with joins in the current version.

### 📊 Aggregate Functions

Aggregates work in standard `SELECT` queries, support multiple aggregates per query, and can be grouped with `GROUP BY`. The original standalone form (`COUNT(*) FROM table;`) is still accepted.

| Function | Description | NULL handling |
|----------|-------------|---------------|
| `COUNT(*)` | Total number of rows | Counts all rows including NULLs |
| `COUNT(col)` | Count of values in a column | Skips NULL values |
| `SUM(col)` | Sum of numeric values | Skips NULL values |
| `AVG(col)` | Average of numeric values | Skips NULL values |
| `MIN(col)` | Minimum value in a column | Skips NULL values |
| `MAX(col)` | Maximum value in a column | Skips NULL values |

```sql
-- One aggregate
SELECT COUNT(*) FROM employees;

-- Several aggregates in one result row
SELECT COUNT(*), COUNT(email), SUM(salary), AVG(salary) FROM employees;

-- Grouped aggregates with aliases
SELECT department, COUNT(*) AS headcount, AVG(salary) AS average
    FROM employees
    GROUP BY department;

-- Multiple grouping columns
SELECT department, active, COUNT(*) FROM employees GROUP BY department, active;

-- Legacy standalone form
COUNT(*) FROM employees;
```

- `WHERE` filters rows before grouping; `LIMIT` limits the number of result groups.
- Without `GROUP BY`, a single aggregate keeps the compact vertical output used by earlier versions; multiple aggregates or any grouped query render as a table.
- Every selected non-aggregate column must appear in `GROUP BY`.
- Aggregate and grouped queries cannot be combined with joins, and `ORDER BY` / `HAVING` are not supported on aggregate results yet.

> **Important:** `COUNT(*)` and `COUNT(col)` behave differently. `COUNT(*)` counts every row unconditionally. `COUNT(col)` only counts rows where that column's value is not `NULL`. All other aggregates (`SUM`, `AVG`, `MIN`, `MAX`) silently skip `NULL` cells and operate only on non-null values.

### 🔍 Querying & Filtering

| Feature | Details |
|---------|---------|
| Comparison operators | `==`  `!=`  `<`  `>`  `<=`  `>=` |
| Logical chaining | `AND` / `OR` — chain any number of conditions in one `WHERE` clause |
| Nested queries | `IN (SELECT ...)`, `NOT IN`, scalar `(SELECT ...)`, `EXISTS`, `NOT EXISTS` |
| Value lists | `IN (value1, value2, ...)` with literal values |
| Pattern matching | `LIKE` on `STRING` columns only — three supported patterns: `%word%` (contains), `A%` (starts with character), `%z` (ends with character) |
| Sorting | `ORDER BY <col> ASC \| DESC` — composable with `WHERE`, `DISTINCT`, and `LIMIT` |
| Row limiting | `LIMIT <n>` on `SELECT`, `UPDATE`, `DELETE`, and grouped aggregate results |

> **Subquery limitations:** Subqueries are uncorrelated and must return a single column. They support an optional `WHERE` and `LIMIT`, but not `GROUP BY`, `ORDER BY`, or joins. Derived tables in `FROM` and `HAVING` are not supported yet.

> **LIKE limitations:** Only the three patterns above are supported. Multi-character prefix/suffix patterns (e.g. `ab%`), single-character wildcards (`_`), and mid-string wildcards (e.g. `a%b`) are not supported. The pattern string must be at least 2 characters long.

### 💾 Persistence

- Every successful mutating statement is **autocommitted**: its changes are serialized and atomically written before the next statement runs.
- **`SAVE`** — explicitly writes the current database snapshot; useful as a durability checkpoint.
- **`LOAD`** — replaces in-memory state with the latest committed snapshot.
- **Legacy fallback** — databases created by older builds that have no `snapshot.zdb` are still loaded from `tables/`, `data/`, and `tables.meta`.
- **Crash safety** — a snapshot is written to a temporary file, flushed with `fsync`, atomically renamed over the old snapshot, and the directory entry is synced. A crash leaves either the previous committed snapshot or the complete new one, never a partial file.

---

## Transactions & ACID

Zakayo supports explicit transactions in addition to statement-level autocommit:

```sql
BEGIN;                 -- BEGIN TRANSACTION; is also accepted
UPDATE accounts SET balance = 100 WHERE id == 1;
UPDATE accounts SET balance = 200 WHERE id == 2;
COMMIT;

START TRANSACTION;     -- SQL-standard spelling
DELETE FROM accounts WHERE id == 3;
ROLLBACK;
```

| Guarantee | Implementation |
|-----------|----------------|
| **Atomicity** | Each transaction keeps a pre-`BEGIN` snapshot. `ROLLBACK` restores it; a failed `COMMIT` restores it before reporting the error. Every autocommit table statement likewise captures a pre-statement snapshot; any exception before commit restores it. |
| **Consistency** | Schema and cell validation still run on every mutation. Any statement that raises an error is rolled back rather than leaving a partial change. |
| **Isolation** | Database-scoped strict two-phase locking. Reads take a shared lock; writes and explicit transactions take an exclusive lock. Many readers can run concurrently, but a writer excludes all other readers and writers until it commits or rolls back. |
| **Durability** | `COMMIT` serializes the whole database to `snapshot.zdb` with `fsync`, atomic rename, and directory sync before returning success. |

Transaction rules:

- `SAVE`, `LOAD`, `USE`, `CREATE DATABASE`, and `DROP DATABASE` are rejected while a transaction is active. Use `COMMIT` to make the transaction durable.
- `COMMIT` and `ROLLBACK` require an active transaction; `BEGIN` rejects a second concurrent transaction.
- A transaction is owned by the thread that started it. Read/write statements from other threads wait until it finishes; transaction-control commands from other threads are rejected. This keeps the exclusive database lock consistent.
- A transaction holds the exclusive database lock from `BEGIN` until `COMMIT`/`ROLLBACK`; keep transactions short in concurrent programs.

---

## Data Types

| Type | Example Literals | C++ Storage |
|------|-----------------|-------------|
| `INT` | `42`, `-7` | `int` |
| `DOUBLE` | `3.14`, `-0.5` | `double` |
| `STRING` | `"hello world"` | `std::string` |
| `BOOL` | `TRUE`, `FALSE` | `bool` |
| `NULL` | `NULL` | `std::monostate` |

> **Storage:** every `Cell` holds one of the above in a `std::variant<std::monostate, int, double, std::string, bool>`.

---

## Error Diagnostics

Every error pinpoints the exact location and cause:

```
- RUNTIME ERROR: Column not found
- CODE: E-RUNTIME-COLUMN_NOT_FOUND
- MESSAGE: Column 'scroe' does not exist in Table 'users'.
- LINE: 4, COLUMN: 22
```

```
- SYNTAX ERROR: Unexpected token
- CODE: E-SYNTAX-UNEXPECTED_TOKEN
- MESSAGE: Unexpected token 'FORM', expected 'FROM'.
- LINE: 3, COLUMN: 15
```

**Full error code reference:**

<details>
<summary><strong>Syntax Errors</strong> — <code>E-SYNTAX-*</code></summary>

| Code | Trigger |
|------|---------|
| `UNEXPECTED_TOKEN` | Got token X, expected token Y |
| `UNRECOGNIZED_DATA_TYPE` | Unknown type keyword in `CREATE TABLE` |
| `UNRECOGNIZED_VALUE` | Invalid literal in a value position |
| `INVALID_LIKE_PATTERN` | `LIKE` pattern does not use `%` correctly |
| `EXPECTED_STRING_AFTER_LIKE` | Non-string token after `LIKE` |
| `EXPECTED_COMPARISON_OPERATOR` | Missing `==`, `!=`, etc. in `WHERE` |
| `UNKNOWN_CREATE_KEYWORD` | Unknown keyword after `CREATE` |
| `UNKNOWN_DROP_KEYWORD` | Unknown keyword after `DROP` |
| `UNKNOWN_SHOW_KEYWORD` | Unknown keyword after `SHOW` |
| `UNKNOWN_COMMAND` | Unrecognized statement start token |

</details>

<details>
<summary><strong>Type Errors</strong> — <code>E-TYPE-*</code></summary>

| Code | Trigger |
|------|---------|
| `LIMIT_NOT_INT` | Non-integer value after `LIMIT` |
| `NEGATIVE_LIMIT` | Negative integer after `LIMIT` |
| `LIKE_REQUIRES_STRING` | `LIKE` used on a non-`STRING` column |
| `INVALID_NUMERIC_LITERAL` | Malformed number token |

</details>

<details>
<summary><strong>Runtime Errors</strong> — <code>E-RUNTIME-*</code></summary>

| Code | Trigger |
|------|---------|
| `COLUMN_NOT_FOUND` | Referenced column does not exist in the table |
| `TABLE_NOT_FOUND` | Referenced table does not exist in the database |
| `TABLE_ALREADY_EXISTS` | `CREATE TABLE` on an existing name |
| `DUPLICATE_COLUMN_NAME` | Two columns with the same name in `CREATE TABLE` |
| `INSERT_TYPE_MISMATCH` | Value type does not match column type |
| `COLUMN_COUNT_MISMATCH` | Wrong number of values in `INSERT` |
| `NO_DATABASE_SELECTED` | DML command issued with no active `USE` |
| `TRANSACTION_ALREADY_ACTIVE` | `BEGIN` / `START TRANSACTION` while a transaction is running |
| `NO_ACTIVE_TRANSACTION` | `COMMIT` / `ROLLBACK` without `BEGIN` |
| `TRANSACTION_RESTRICTED` | `SAVE`, `LOAD`, `USE`, or database DDL inside a transaction |
| `PERSISTENCE_FAILURE` | Snapshot, registry, or commit write failed; previous committed state is preserved |
| `NO_DATABASES` | `SHOW DATABASES` when none exist |
| `LIKE_PATTERN_TOO_SHORT` | `LIKE` pattern is fewer than 2 characters |
| `FILE_NOT_PROVIDED` | No `.zk` file passed as argument |
| `FILE_NOT_FOUND` | Specified `.zk` file does not exist |
| `INVALID_FILE_EXTENSION` | File argument does not end in `.zk` |

</details>

---

## Syntax Reference

All statements end with `;`. Line comments start with `--`.

### 🗄️ Database & Table

```sql
-- Database
CREATE DATABASE school;
DROP DATABASE school;
USE school;
SHOW DATABASES;
SAVE;
LOAD;

-- Table
CREATE TABLE students (id INT, name STRING, grade DOUBLE, enrolled BOOL);
DROP TABLE students;
TRUNCATE TABLE students;
RENAME TABLE students TO learners;
RENAME COLUMN grade TO score FROM students;
SHOW TABLES;
SHOW COLUMNS FROM students;
```

### 🔐 Transactions

```sql
-- Explicit transaction (both spellings are accepted)
BEGIN;
-- BEGIN TRANSACTION;
START TRANSACTION;

-- ... any number of INSERT / UPDATE / DELETE / DDL statements ...

COMMIT;      -- atomically persist everything since BEGIN
ROLLBACK;    -- discard everything since BEGIN

-- Example
BEGIN;
UPDATE accounts SET balance = 100 WHERE id == 1;
INSERT INTO audit VALUES (1, "debited");
COMMIT;
```

> **Restrictions during a transaction:** `SAVE`, `LOAD`, `USE`, `CREATE DATABASE`, and `DROP DATABASE` are rejected. A transaction owns an exclusive database lock until it ends, so concurrent readers and writers wait for `COMMIT` or `ROLLBACK`.

### 🔧 Alter Table

`ALTER TABLE` modifies the schema of an existing table. Each successful statement is autocommitted atomically. Multiple columns can be added or dropped in a single statement using comma separation.

```sql
-- Add a single column (existing rows receive NULL for the new column)
ALTER TABLE students ADD COLUMN age INT;

-- Add multiple columns at once
ALTER TABLE students ADD COLUMN age INT, ADD COLUMN email STRING;

-- COLUMN keyword is optional — COLUMNS is also accepted
ALTER TABLE students ADD COLUMNS age INT, ADD COLUMNS email STRING;

-- Drop a single column
ALTER TABLE students DROP COLUMN age;

-- Drop multiple columns at once
ALTER TABLE students DROP COLUMN age, DROP COLUMN email;

-- COLUMNS keyword is also accepted
ALTER TABLE students DROP COLUMNS age, DROP COLUMNS email;
```

> **Notes:**
> - `ADD` and `DROP` cannot be mixed in the same `ALTER TABLE` statement — use separate statements.
> - When adding columns, every existing row automatically receives a `NULL` value for each new column.
> - When dropping columns, the corresponding cell is removed from every existing row.
> - Schema and data files are saved to disk automatically after every `ALTER TABLE`.

### ✏️ Insert

```sql
-- Single row
INSERT INTO students VALUES (1, "Alice", 95.5, TRUE);

-- Multi-row
INSERT INTO students VALUES
    (1, "Alice",   95.5, TRUE),
    (2, "Bob",     74.0, TRUE),
    (3, "Charlie", 58.2, FALSE);
```

### 🔍 Select & Filter

```sql
-- Basic
SELECT * FROM students;
SELECT id, name FROM students;

-- Column aliasing
SELECT name AS student_name, grade AS score FROM students;

-- Deduplication
SELECT DISTINCT grade FROM students;

-- WHERE with comparisons
SELECT * FROM students WHERE grade > 80.0;

-- Chaining multiple AND/OR conditions (unlimited chain)
SELECT * FROM students WHERE enrolled == TRUE AND grade >= 90.0;
SELECT * FROM students WHERE grade < 60.0 OR enrolled == FALSE;
SELECT * FROM students WHERE grade > 50.0 AND grade < 80.0 AND enrolled == TRUE;

-- LIKE pattern matching (STRING columns only)
-- Supported patterns:
--   A%     → starts with character 'A'
--   %e     → ends with character 'e'
--   %li%   → contains substring "li"
SELECT * FROM students WHERE name LIKE "A%";
SELECT * FROM students WHERE name LIKE "%ice";
SELECT * FROM students WHERE name LIKE "%li%";

-- ORDER BY (ASC is default)
SELECT * FROM students ORDER BY grade ASC;
SELECT * FROM students ORDER BY grade DESC;

-- LIMIT on SELECT
SELECT * FROM students LIMIT 5;

-- Combined
SELECT DISTINCT name AS student_name
    FROM students
    WHERE enrolled == TRUE
    ORDER BY grade DESC
    LIMIT 5;
```

> **LIKE note:** Only single-character prefix (`A%`), single-character suffix (`%z`), and substring (`%word%`) patterns are supported. Patterns like `ab%`, `a%b`, or `_x%` are not valid.

### 🔗 Joins

```sql
-- INNER JOIN  — matched rows only
SELECT * FROM students INNER JOIN clubs ON students.id = clubs.student_id;

-- JOIN is shorthand for INNER JOIN
SELECT * FROM students JOIN clubs ON students.id = clubs.student_id;

-- LEFT JOIN   — all students, NULLs for unmatched clubs
SELECT * FROM students LEFT JOIN clubs ON students.id = clubs.student_id;

-- RIGHT JOIN  — all clubs, NULLs for unmatched students
SELECT * FROM students RIGHT JOIN clubs ON students.id = clubs.student_id;

-- FULL JOIN   — all rows from both tables
SELECT * FROM students FULL JOIN       clubs ON students.id = clubs.student_id;
SELECT * FROM students FULL OUTER JOIN clubs ON students.id = clubs.student_id;

-- Column-selective join
SELECT name, club FROM students INNER JOIN clubs ON students.id = clubs.student_id;
```

> **Current limitations:** `WHERE`, `ORDER BY`, and `LIMIT` are not supported after a `JOIN`.

### 📊 Aggregates

```sql
-- Standard SELECT form
SELECT COUNT(*) FROM students;
SELECT COUNT(*), SUM(grade), AVG(grade) FROM students;

-- Grouped aggregates
SELECT enrolled, COUNT(*) AS total, AVG(grade) AS average
    FROM students
    GROUP BY enrolled;

-- Multiple grouping columns
SELECT enrolled, grade, COUNT(*) FROM students GROUP BY enrolled, grade;

-- Filtered and limited groups
SELECT enrolled, COUNT(*) FROM students
    WHERE grade >= 60.0
    GROUP BY enrolled
    LIMIT 5;

-- Legacy standalone form remains supported
COUNT(*) FROM students;
COUNT(name) FROM students;
SUM(grade) FROM students;
AVG(grade) FROM students;
MIN(grade) FROM students;
MAX(grade) FROM students;

-- Standalone with WHERE
COUNT(*) FROM students WHERE enrolled == TRUE;
AVG(grade) FROM students WHERE grade > 60.0;
```

> **NULL behavior:** `COUNT(*)` counts every row. All other aggregates — including `COUNT(col)` — silently skip `NULL` values and only operate on non-null cells.

### 🧩 Subqueries

Subqueries can appear in `WHERE` clauses. They must return a single column, and they are evaluated before the outer query (uncorrelated).

```sql
-- Scalar subquery
SELECT name, grade FROM students
    WHERE grade > (SELECT AVG(grade) FROM students);

-- IN / NOT IN with a subquery
SELECT name FROM students
    WHERE id IN (SELECT student_id FROM clubs);

SELECT name FROM students
    WHERE id NOT IN (SELECT student_id FROM clubs);

-- EXISTS / NOT EXISTS
SELECT name FROM students
    WHERE EXISTS (SELECT id FROM clubs WHERE club == "Chess");

SELECT name FROM students
    WHERE NOT EXISTS (SELECT id FROM clubs WHERE club == "Robotics");

-- IN with a literal value list
SELECT name FROM students WHERE id IN (1, 2, 3);

-- Subqueries can be nested
SELECT name
    FROM students
    WHERE grade > (SELECT AVG(grade) FROM students WHERE id IN
                       (SELECT student_id FROM clubs WHERE club == "Chess"));
```

> **Current limitations:** Subqueries are uncorrelated, return a single column, and do not support `GROUP BY`, `ORDER BY`, or joins. Derived tables in `FROM`, correlated subqueries, `ALL` / `ANY`, and `HAVING` are not supported.

### ✏️ Update & Delete

```sql
-- UPDATE — full table
UPDATE students SET enrolled = FALSE;

-- UPDATE — multiple columns
UPDATE students SET grade = 100.0, enrolled = TRUE;

-- UPDATE — with WHERE
UPDATE students SET grade = 0.0 WHERE enrolled == FALSE;

-- UPDATE — with WHERE and LIMIT
UPDATE students SET grade = 0.0 WHERE grade < 50.0 LIMIT 3;

-- DELETE — full table
DELETE FROM students;

-- DELETE — with WHERE
DELETE FROM students WHERE grade < 60.0;

-- DELETE — with multiple conditions
DELETE FROM students WHERE enrolled == FALSE OR grade < 50.0;

-- DELETE — with LIMIT
DELETE FROM students WHERE grade < 60.0 LIMIT 2;
```

> **SET values:** `UPDATE` accepts literals; arithmetic expressions such as `balance = balance - 1` are not supported.

### 💾 Persistence

```sql
-- Inside a .zk script:
SAVE;   -- explicitly checkpoint the current snapshot
LOAD;   -- replace in-memory state with the latest committed snapshot
```

Writes are autocommitted, so `SAVE` is not required for durability. It remains useful as an explicit checkpoint and as a compatibility command.

---

## Project Structure

```
zakayo/
├── databases/                     # Auto-generated runtime data
│   ├── databases.meta             # Atomically replaced database registry
│   └── <dbname>/
│       ├── snapshot.zdb           # Authoritative ACID snapshot
│       ├── tables/                # Legacy fallback: .tbl schemas
│       ├── data/                  # Legacy fallback: .dat row files
│       └── tables.meta            # Legacy fallback: table registry
│
├── include/zakayo/                # Public headers, grouped by domain
│   ├── core/
│   │   ├── cell.hpp               # Variant-backed SQL value
│   │   ├── column.hpp             # Column name and type
│   │   ├── data_type.hpp          # DataType and type names
│   │   ├── row.hpp                # Ordered collection of cells
│   │   └── table.hpp              # Typed, in-memory table
│   ├── database/
│   │   ├── database.hpp           # Snapshot persistence, locks, rollback state
│   │   └── database_manager.hpp   # Lifecycle, registry, statement guards, transactions
│   ├── diagnostics/
│   │   └── error.hpp              # Exception hierarchy and error codes
│   ├── output/
│   │   ├── console.hpp            # Mutex-guarded stdout/stderr writes
│   │   └── table_printer.hpp      # Table and aggregate rendering
│   ├── parser/
│   │   ├── parser.hpp             # Recursive-descent parser and statement modes
│   │   ├── token.hpp              # Token, TokenType, and transaction tokens
│   │   └── tokenizer.hpp          # Character-level lexer
│   ├── query/
│   │   └── evaluator.hpp          # Conditions, column lookup, aggregates
│   └── storage/
│       └── atomic_file.hpp        # Durable temp-file/fsync/rename helper
│
├── src/
│   ├── main.cpp                   # Entry point — script reader and dispatcher
│   ├── core/                      # Mirrors include/zakayo/core
│   ├── database/                  # Mirrors include/zakayo/database
│   ├── diagnostics/               # Mirrors include/zakayo/diagnostics
│   ├── output/                    # Mirrors include/zakayo/output
│   ├── parser/                    # Mirrors include/zakayo/parser
│   ├── query/                     # Mirrors include/zakayo/query
│   └── storage/                   # Mirrors include/zakayo/storage
│
├── docs/                          # One Markdown document per source/header file
│   ├── README.md                  # Documentation index
│   ├── include/zakayo/...         # Mirrors header paths
│   └── src/...                    # Mirrors source paths
│
├── examples/
│   └── demo.zk                    # Tour of the query language
│
├── tests/
│   ├── cases/                     # .zk integration scripts
│   ├── expected/                  # Expected stdout, stderr, and exit codes
│   └── run_tests.sh               # Self-contained test runner
│
├── .clang-format                  # Formatting rules
├── .editorconfig                  # Editor defaults
├── .gitattributes                 # Line endings and fixture whitespace
├── .gitignore                     # Build, runtime, and tool artifacts
├── CMakeLists.txt                 # C++20 CMake build
├── LICENSE                        # MIT license
├── Makefile                       # Recursive C++20 build
└── README.md
```

---

## File Documentation

Every C++ header and source file has a dedicated Markdown companion under `docs/`, mirroring the `include/` and `src/` tree. Start at:

- [`docs/README.md`](docs/README.md) — index of all 29 file documents

Each document explains the file's purpose, its public and private API, important invariants, persistence or concurrency behavior, and how it interacts with the rest of the engine.

---

## Getting Started

### Prerequisites

A C++20 compiler with `std::format` support:

- **GCC 13+**
- **Clang 14+** using libc++
- **MSVC 2019 16.10+**

> `std::format` is part of C++20 but was only added to libstdc++ in GCC 13. Older compilers (including GCC 11/12) will fail on `#include <format>`.

### Compile

With CMake (recommended):

```bash
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Or with the provided Makefile:

```bash
make
make test
```

Both builds place the executable at `build/zakayo`.

### Run

```bash
./build/zakayo examples/demo.zk
# or
make run FILE=examples/demo.zk
```

### Example Script

```sql
-- examples/demo.zk

CREATE DATABASE school;
USE school;

CREATE TABLE students (id INT, name STRING, grade DOUBLE, enrolled BOOL);
CREATE TABLE clubs    (student_id INT, club STRING);

INSERT INTO students VALUES
    (1, "Alice",   95.5, TRUE),
    (2, "Bob",     74.0, TRUE),
    (3, "Charlie", 58.2, FALSE),
    (4, "Diana",   88.7, TRUE);

INSERT INTO clubs VALUES
    (1, "Chess"), (2, "Chess"), (4, "Drama");

SELECT * FROM students ORDER BY grade DESC;

DELETE FROM students WHERE grade < 60.0;

SELECT name AS student_name, grade
    FROM students
    WHERE enrolled == TRUE
    ORDER BY grade DESC;

SELECT * FROM students INNER JOIN clubs ON students.id = clubs.student_id;

-- Add a new column; existing rows receive NULL
ALTER TABLE students ADD COLUMN age INT;

-- Drop a column no longer needed
ALTER TABLE students DROP COLUMN age;

SELECT COUNT(*) FROM students;
SELECT AVG(grade) FROM students;

SAVE;
```

**Output:**

```
+----+---------+----------+----------+
| id | name    | grade    | enrolled |
+----+---------+----------+----------+
| 1  | Alice   | 95.5     | true     |
| 4  | Diana   | 88.7     | true     |
| 2  | Bob     | 74.0     | true     |
| 3  | Charlie | 58.2     | false    |
+----+---------+----------+----------+

+--------------+----------+
| student_name | grade    |
+--------------+----------+
| Alice        | 95.5     |
| Diana        | 88.7     |
| Bob          | 74.0     |
+--------------+----------+

+----+-------+----------+----------+------------+-------+
| id | name  | grade    | enrolled | student_id | club  |
+----+-------+----------+----------+------------+-------+
| 1  | Alice | 95.5     | true     | 1          | Chess |
| 4  | Diana | 88.7     | true     | 4          | Drama |
+----+-------+----------+----------+------------+-------+

+----------+
| COUNT(*) |
+----------+
| 3        |
+----------+

+------------+
| AVG(grade) |
+------------+
| 86.066667  |
+------------+

Database saved.
```

---

## License

This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for details.