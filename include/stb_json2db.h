/**
 * @file      stb_json2db.h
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

#ifndef STB_JSON2SQL_H
#define STB_JSON2SQL_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <postgresql/libpq-fe.h>

#ifndef STBIDEF
        #define STBIDEF
#endif

struct pgctx {
        PGconn *conn;
};

STBIDEF int
json2db_init(
        struct pgctx *ctx,
        const char *host,
        const char *port,
        const char *dbnm,
        const char *user,
        const char *pswd
);

STBIDEF int 
json2db_deinit(
        struct pgctx *ctx
);

STBIDEF int
json2db_new(
        struct pgctx *ctx
);

STBIDEF int
json2db_add(
        struct pgctx *ctx,
        const char   *tabname,
        const char   *timestamp,
        const char   *json
);

STBIDEF int 
json2db_clean(
        struct pgctx *ctx,
        const char   *tabname
);

STBIDEF int 
_json2db_syntaxcheck(
        const char *json
);

#endif // STB_JSON2DB_H

#ifdef STB_JSON2DB_IMPLEMENTATION

#define _TEMPL_FUNC \
        "CREATE OR REPLACE FUNCTION json2db(tabname TEXT, received_at TIMESTAMPTZ, payload JSONB) "\
        "RETURNS VOID AS $$ "\
        "DECLARE "\
        "        key_name TEXT; "\
        "        key_value JSONB; "\
        "        col_type TEXT; "\
        "        col_names TEXT; "\
        "BEGIN "\
        /* Ignore null values, so a first null does not create the column as TEXT. */ \
        "        payload := jsonb_strip_nulls(payload); "\
        "        EXECUTE format( "\
        "                'CREATE TABLE IF NOT EXISTS %I (id BIGINT GENERATED ALWAYS AS IDENTITY PRIMARY KEY, received_at TIMESTAMPTZ)',  "\
        "                tabname "\
        "        ); "\
        /* Only add columns that do not exist yet, to avoid locking the table on every insert. */ \
        "        FOR key_name, key_value IN SELECT key, value FROM jsonb_each(payload) WITH ORDINALITY AS e(key, value, pos) WHERE NOT EXISTS ( "\
        "                SELECT 1 FROM pg_attribute WHERE attrelid = format('%I', tabname)::regclass "\
        "                AND attname = key::name AND attnum > 0 AND NOT attisdropped "\
        "        ) ORDER BY pos LOOP "\
        "                col_type := CASE  "\
        "                        WHEN jsonb_typeof(key_value) = 'number' THEN 'NUMERIC' "\
        "                        WHEN jsonb_typeof(key_value) = 'boolean' THEN 'BOOLEAN' "\
        "                        WHEN jsonb_typeof(key_value) IN ('object', 'array') THEN 'JSONB' "\
        "                        ELSE 'TEXT' "\
        "                END; "\
        "                EXECUTE format( "\
        "                        'ALTER TABLE %I ADD COLUMN IF NOT EXISTS %I %s',  "\
        "                        tabname, key_name, col_type "\
        "                ); "\
        "        END LOOP; "\
        "        SELECT string_agg(quote_ident(key), ', ') INTO col_names FROM jsonb_each(payload); "\
        /* If no values are left, insert only received_at, to avoid invalid SQL. */ \
        "        IF col_names IS NULL THEN "\
        "                EXECUTE format('INSERT INTO %I (received_at) VALUES (%L)', tabname, received_at); "\
        "                RETURN; "\
        "        END IF; "\
        "        EXECUTE format( "\
        "                'INSERT INTO %I (received_at, %s) SELECT %L::TIMESTAMPTZ, %s FROM jsonb_populate_record(NULL::%I, %L)',  "\
        "                tabname, col_names, received_at, col_names, tabname, payload "\
        "        ); "\
        "END;  "\
        "$$ LANGUAGE plpgsql; "\

#define _TEMPL_CALL \
        "SELECT json2db($1::text, $2::timestamptz, $3::jsonb);"

#define _TEMPL_CLEAR \
        "TRUNCATE TABLE %s RESTART IDENTITY"

STBIDEF int
json2db_init(
        struct pgctx *ctx,
        const char *host,
        const char *port,
        const char *dbnm,
        const char *user,
        const char *pswd
) {
        int err = 0;
        if (!ctx || !host || !port || !dbnm || !user || !pswd) {
                return -EINVAL;
        }
        ctx->conn = PQsetdbLogin(host, port, NULL, NULL, dbnm, user, pswd);
        if (CONNECTION_OK != PQstatus(ctx->conn)) {
                return -ECONNREFUSED;
        }
        PGresult *res = PQexec(ctx->conn, "SET client_min_messages TO WARNING");
        if (PGRES_COMMAND_OK != PQresultStatus(res)) {
                err = -EIO;
                goto cleanup;
        }
cleanup:
        if (res) {
                PQclear(res);
        }
        return err;
}

STBIDEF int 
_json2db_syntaxcheck(
        const char *json
) {
        if (!json) {
                return -EINVAL;
        }
        int prove = 0;  
        for (unsigned int i=0 ; i<strlen(json) ; ++i) {
                switch(json[i]){
                case '{': prove++; break;
                case '}': if(prove) {return 1;} break;
                }
        }
        return 0;
}

STBIDEF int
json2db_new(
        struct pgctx *ctx
) {
        int err = 0;
        if (!ctx) {
                return -EINVAL;
        }
        PGresult *res = PQexec(ctx->conn, _TEMPL_FUNC);
        if (PGRES_COMMAND_OK != PQresultStatus(res)) {
                err = -EIO;
                goto cleanup;
        }
cleanup:
        if (res) {
                PQclear(res);
        }
        return err;
}

STBIDEF int 
json2db_clean(
        struct pgctx *ctx,
        const char   *tabname
) {
        int err = 0;
        if (!ctx || !tabname) {
                return -EINVAL;
        } 
        char query[512];
        char *tab = PQescapeIdentifier(ctx->conn, tabname, strlen(tabname));
        if (!tab) {
                return -EIO;
        }
        snprintf(query, sizeof(query), _TEMPL_CLEAR, tab);
        PQfreemem(tab);
        PGresult *res = PQexec(ctx->conn, query);
        if (PGRES_COMMAND_OK != PQresultStatus(res)) {
                err = -EIO;
                goto cleanup;
        }
cleanup:
        if (res) {
                PQclear(res);
        }
        return err;
}

STBIDEF int
json2db_add(
        struct pgctx *ctx,
        const char   *tabname,
        const char   *timestamp,
        const char   *json
) {
        int err = 0;
        if (!ctx || !tabname || !timestamp || !json || !_json2db_syntaxcheck(json)) {
                return -EINVAL;
        } 
        PGresult *res = PQexecParams(
                ctx->conn,
                _TEMPL_CALL,
                3,             
                NULL,          
                (const char *[]){tabname, timestamp, json},
                (const int   []){(int)strlen(tabname), (int)strlen(timestamp), (int)strlen(json)},
                (const int   []){0, 0, 0},
                0
        );
        if (PGRES_TUPLES_OK != PQresultStatus(res) && PGRES_COMMAND_OK != PQresultStatus(res)) {
                err = -EIO;
                goto cleanup;
        }
cleanup:
        if (res) {
                PQclear(res);
        }
        return err;
}

STBIDEF int 
json2db_deinit(
        struct pgctx *ctx
) {
        if (!ctx || !ctx->conn) {
                return 0;
        }
        PQfinish(ctx->conn);
        return 0;
}

#endif // STB_JSON2DB_IMPLEMENTATION
