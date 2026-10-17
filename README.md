# stb_json2db.h

A small single-header C library that stores JSON objects in PostgreSQL. 
It creates tables on demand, adds columns for new JSON keys, and inserts 
each object with a timestamp. An executable and Python 3 bindings are 
also provided.

---

## JSON-to-PostgreSQL Types

| JSON value | PostgreSQL type |
|---|---|
| Number | `NUMERIC` |
| Boolean | `BOOLEAN` |
| Object or array | `JSONB` |
| String or null | `TEXT` |

The JSON payload must be a top-level object. Its keys become table columns, and the supplied timestamp is stored in `received_at`.

## Usage: Header File

Define `STB_JSON2DB_IMPLEMENTATION` in one C or C++ source file before including the header. Include it normally in all other source files.

### Example

Connect to PostgreSQL and insert sensor readings every half second:

```c
#define STB_JSON2DB_IMPLEMENTATION
#include "stb_json2db.h"

int main(void) {
        struct pgctx ctx;
        int err = json2db_init(
                &ctx, "localhost", "5432",
                "my_database", "my_user", "my_password"
        );
        if (err < 0) {
                LOG_ERRNO(0, APP_NAME, -err, LOG_ERROR, "%s", PQerrorMessage(ctx.conn));
                return 1;
        }
        err = json2db_new(&ctx);
        if (err < 0) { 
                LOG_ERRNO(0, APP_NAME, -err, LOG_ERROR, "%s", PQerrorMessage(ctx.conn));
                json2db_deinit(&ctx);
                return 1;
        }
        char json[256];
        for ( ; ; ) {
                usleep(500000);
                for (int i = 0; i < NSENSORS; ++i) {
                        snprintf(json, sizeof(json),
                                "{\"temperature\": %s, \"snr\": %s}",
                                get_temp(sensor[i].port), get_snr(sensor[i].port)
                        );
                        err = json2db_add(&ctx, sensor[i].tab, "now", json);
                        if (err < 0) {
                                LOG_ERRNO(0, APP_NAME, -err, LOG_ERROR, "%s", PQerrorMessage(ctx.conn));
                                json2db_deinit(&ctx);
                                return 1;
                        }
                }
        }
        json2db_deinit(&ctx);
        return 0;
}
```

The first insert creates the destination table with an identity `id` column and a `received_at` timestamp column. New JSON keys add columns automatically, but values that conflict with existing column types cause an error.

### Interface

`struct pgctx` holds the PostgreSQL connection. Public functions return `0` on success or a negative errno code on failure.

- `json2db_init(ctx, host, port, dbnm, user, pswd)` - connects to PostgreSQL and sets the client message level.
- `json2db_new(ctx)` - creates or replaces the PostgreSQL `json2db` function used for inserts.
- `json2db_add(ctx, tabname, timestamp, json)` - inserts a JSON object using an ISO-8601 timestamp or `"now"` for the current system time.
- `json2db_clean(ctx, tabname)` - truncates a table and restarts its identity sequence.
- `json2db_deinit(ctx)` - closes the connection.

Call `json2db_new()` after connecting and before the first `json2db_add()`.

**Notes:**
- The database role needs permission to create the `json2db` function and create or modify destination tables.
- Timestamps must be valid PostgreSQL `TIMESTAMPTZ` values (e.g., `YYYY-MM-DD HH:MM:SS±HH:MM`).
- The syntax check does not validate JSON. PostgreSQL validates the payload on insert.
- `_json2db_syntaxcheck()` is an internal helper, not a substitute for a JSON parser.

## Installation: Executable and Python 3 bindings

### System Requirements

The library requires a C99-compatible compiler and `libpq-dev`. The executable 
additionally requires `build-essential`, `pkg-config`, and `clang`.

```bash
sudo apt install libpq-dev build-essential pkg-config clang
```

### Build from Source

Target specific architectures using `ARCH` and the corresponding LLVM target 
triple (e.g., x86_64-linux-gnu, arm-linux-gnueabihf, aarch64-linux-gnu):

```bash
make ARCH=arm      # ARM-hf (e.g., Raspberry Pi 32-bit)
make ARCH=aarch64  # AArch64 (e.g., Raspberry Pi 5, Jetson)
make ARCH=x86_64   # x86_64
```

## Usage: Executable

After compilation, configure the database environment variables:

```bash
export DB_NAME="YOUR_DB_NAME"
export DB_USER="YOUR_USERNAME" # with create rights
export DB_PASSWORD="YOUR_USER_PASSWORD"
```

Create or replace the insert function:
```bash
json2dbcli.exe --create
```

Truncate a table and restart its identity sequence:
```bash
json2dbcli.exe --clean "table_name"
```

Insert a JSON object using an ISO-8601 timestamp or `"now"`:
```bash
json2dbcli.exe --add "table_name" "now" "{\"temperature\": 25,\"snr\": 10}"
```

## Usage: Python 3

Compile the executable, place it where needed, and include `src/json2db.py` in your project:

```python
from json2db import *

jdb = json2db(path="json2dbcli.exe")
jdb.create()
jdb.add("sensor1", "now", '{"temperature": 25}')
jdb.clean("sensor1")
```

## License

`stb_json2db.h`, `json2dbcli.exe`, `json2db.py` are released under the [MIT](https://opensource.org/license/MIT).
