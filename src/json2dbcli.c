/**
 * @file      json2dbcli.c
 * 
 * @version   0.1.0
 *
 * @date      17-09-2026
 *  
 * @author    Fábio D. Pacheco, 
 * @email     fabio.d.pacheco@inesctec.pt or pacheco.castro.fabio@gmail.com
 * 
 * @note
 * sibdb 
 * Copyright (C) 2026 Fábio D. Pacheco 
 *
 * Permission is hereby granted, free of charge, to any person obtaining a 
 * copy of this software and associated documentation files (the “Software”), 
 * to deal in the Software without restriction, including without limitation 
 * the rights to use, copy, modify, merge, publish, distribute, sublicense, 
 * and/or sell copies of the Software, and to permit persons to whom the 
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included 
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED “AS IS”, WITHOUT WARRANTY OF ANY KIND, EXPRESS 
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, 
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL 
 * THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER 
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, 
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN 
 * THE SOFTWARE.
 * 
 */

#define PRGNAME "json2dbcli"

#define STB_LOG_IMPLEMENTATION
#include "stb_log.h"
#define STB_JSON2DB_IMPLEMENTATION
#include "stb_json2db.h"

#define HELP_MSG \
        "Usage:\n" \
        "  " PRGNAME ".exe \"target_table\" \"timestamp\" '{\"json\": \"payload\"}'\n\n" \
        "Arguments:\n" \
        "  <operation>    : --create|--add|--clean" \
        "  <target_table> : Target PostgreSQL table name\n" \
        "  <timestamp>    : ISO-8601 timestamp (e.g. \"YYYY-MM-DD HH:MM:SS±HH:MM\") or \"now\"\n" \
        "  <json_payload> : Valid JSON payload string containing sensor key-value pairs\n"

static const char* 
get_env_default(
        const char *env_var, 
        const char *def_val
) {
        const char *val = getenv(env_var);
        return (val && val[0] != '\0') ? val : def_val;
}

int 
main(
        int argc, 
        char **argv
) {
        struct pgctx ctx;
        int err = EXIT_FAILURE;

        if (argc < 2) {
                err = -EINVAL;
                LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "\n%s", HELP_MSG);
                return EXIT_FAILURE;
        }
        err = json2db_init(
                &ctx,
                get_env_default("PGHOST", "127.0.0.1"), 
                get_env_default("PGPORT", "5432"), 
                get_env_default("DB_NAME", "sib"), 
                get_env_default("DB_USER", "creator"),
                get_env_default("DB_PASSWORD", "pswd")
        );
        if (err) {
                LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "DB Connection failed: %s", PQerrorMessage(ctx.conn));
                goto cleanup;
        }
        const char *op = argv[1];
        if (!strcmp(op, "--add")) {
                if (argc < 5) {
                        err = -EINVAL;
                        LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "\n%s", HELP_MSG);
                        return EXIT_FAILURE;
                }
                const char *tabname   = argv[2];
                const char *timestamp = argv[3];
                const char *json      = argv[4];               
                if (!strlen(tabname) || !strlen(json)) {
                        err = -EINVAL;
                        LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "Target table and JSON payload cannot be empty.");
                        return EXIT_FAILURE;
                }
                err = json2db_add(&ctx, tabname, timestamp, json);
                if (err) {
                        LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "Execution failed: %s", PQerrorMessage(ctx.conn));
                        goto cleanup;
                }
        }
        else if (!strcmp(op, "--create")) {
                err = json2db_new(&ctx);
                if (err) {
                        LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "Execution failed: %s", PQerrorMessage(ctx.conn));
                        goto cleanup;
                }
        }
        else if (!strcmp(op, "--clean")) {
                if (argc < 3) {
                        err = -EINVAL;
                        LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "\n%s", HELP_MSG);
                        return EXIT_FAILURE;
                }
                const char *tabname   = argv[2];
                err = json2db_clean(&ctx, tabname);
                if (err) {
                        LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "Execution failed: %s", PQerrorMessage(ctx.conn));
                        goto cleanup;
                }
        }
        /* Fail on unknown commands, instead of doing nothing and exiting 0. */
        else {
                err = -EINVAL;
                LOG_ERRNO(0, PRGNAME, err, LOG_WARN, "Unknown command: %s\n%s", op, HELP_MSG);
                goto cleanup;
        }
        err = EXIT_SUCCESS;
cleanup:
        /* Return the real error, because json2db_deinit() always returns 0. */
        json2db_deinit(&ctx);
        return -err;
}
