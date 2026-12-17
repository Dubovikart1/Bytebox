# Bytebox

**Bytebox** (by babelbo) is a lightweight command-line database written in C++ with a plain-text storage format and a JSON table mode.

The project needs no server, dependencies, or installation: a single executable and a database file are enough.

## Features

- Plain text database (space-separated, quoted values) or JSON table (`.json`)
- Read the table with aligned columns
- Add, modify, and delete rows, columns, and individual cells
- Search by value and filter by boolean conditions (`and`, `or`, `not`, parentheses)
- Numeric (integers & floats) and string comparison, case-insensitive search, substring matching
- Sort by one or several columns
- Find unique values and rows with occurrence counts
- Bulk replacement of values
- Run scripts from a file with `if / elif / else` support
- Values with spaces via double quotes
- Switch between database files

## Build

A compiler with C++17 support is required (`std::filesystem` is used).

```bash
g++ -std=c++17 -O2 main.cpp -o bytebox
```

## Quick start

```bash
./bytebox add name age city      # the first row becomes the header
./bytebox add Alice 30 Berlin
./bytebox add Bob 25 "New York"  # quoted value with a space
./bytebox read
```

Output:

```
ID  name   age  city
 1  Alice  30   Berlin
 2  Bob    25   New York
```

Each `bytebox` invocation executes one command. If the command modifies data, the database is saved automatically.

## Values and data types

- Values are space-separated tokens. Wrap a value in double quotes if it contains spaces or quotes: `"New York"`, `"He said \"hi\""`.
- Inside quotes: `\"` quote, `\\` backslash, `\n`, `\t`, `\r`.
- An empty value is written as `""`.
- Types: strings (default), integers (`42`), floats (`3.14`), booleans (`true`/`false`), `null`.
- Numeric mode (`num`) compares integers and floats (booleans are treated as `0`/`1`).

## Database format

- The default database is a text file, `database.db`.
- The first line/row is the header (row `0`); data starts at row `1`.
- The current database file is stored in `config/dbname`; switch it with `chdb <path>`.
- If the path ends with `.json`, Bytebox stores the table as a JSON object with `columns` and `rows` (typed literals `number`, `true/false`, `null` are preserved). It can also read JSON arrays of objects or arrays of arrays.

JSON example (`database.json`):

```json
{
  "columns": ["name", "age", "city"],
  "rows": [
    {"name": "Alice", "age": 30, "city": "Berlin"},
    {"name": "Bob", "age": 25, "city": "New York"}
  ]
}
```

## Commands

| Command | Description |
| --- | --- |
| `help` | Show help |
| `version` | Show version |
| `chdb <path>` | Switch the database file (`.json` for JSON mode) |
| `read` | Print the whole table with IDs |
| `find <value> [in <col\|name\|ALL>] [ci] [num\|str] [substr] [ids\|count]` | Search by value |
| `where <condition> [ci] [num\|str] [ids\|count]` | Filter by condition |
| `get <row> <col>` | Get a single cell |
| `getcol <col>` | Get a column |
| `getrow <row>` | Get a row |
| `add <element...>` | Add a row |
| `addcol <name>` | Add a column |
| `set <row> <col> <value>` | Change a cell |
| `setrow <row> <value...>` | Replace a row |
| `setcol <col> <value...>` | Replace a column |
| `renamecol <col\|name> <new_name>` | Rename a column |
| `replace <col\|ALL> <old> <new> [ci] [num]` | Replace whole values |
| `sort <col\|ALL> [asc\|desc] [str\|num] [ci] [view]` | Sort rows |
| `unique <col\|ALL> [ci] [num] [count]` | Unique values or rows |
| `delete <row> <col>` | Clear a cell |
| `delrow <row>` | Clear a row |
| `delcol <col>` | Delete a column |
| `run <file>` | Execute a script |

The full help with all flags and examples is available via `./bytebox help` (file `config/help.txt`).

## Examples

```bash
# Search case-insensitively
./bytebox find berlin ci

# Value with spaces
./bytebox add "John Doe" 28 "Los Angeles"

# Numeric filter (integers and floats)
./bytebox where price <= 19.99 num

# Sort by a numeric column descending
./bytebox sort 2 desc num

# Unique values with counts
./bytebox unique 2 ci count

# Bulk-replace empty cells
./bytebox replace ALL "" n/a

# Use a JSON table
./bytebox chdb data.json
./bytebox add name score
./bytebox add Alice 9.5
```

### Scripts

Commands can be combined into a file and executed with `run`:

```
# example.bb
if city = "New York" ci
    read
elif age > 30 num
    where name contains a
else
    find nobody
end
```

```bash
./bytebox run example.bb
```

## Project structure

```
main.cpp        — source code
config/help.txt    — help text
config/dbname      — path to the current database
database.db     — default database
```

## Limitations

- No locking or concurrent access — intended for local use.
- JSON mode expects a table (an array of objects, or an array of arrays).

## Author

By Artem 'Babelbo' Dubovik
