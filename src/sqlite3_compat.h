/*
 * Minimal declarations for the public-domain SQLite C API used by this project.
 * The implementation is always provided by Sailfish's system libsqlite3.so.0.
 */

#ifndef GEOCLUE_GEONAMES_SQLITE3_COMPAT_H
#define GEOCLUE_GEONAMES_SQLITE3_COMPAT_H

#ifdef __cplusplus
extern "C" {
#endif

typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;
typedef void (*sqlite3_destructor_type)(void *);

#define SQLITE_OK 0
#define SQLITE_ROW 100
#define SQLITE_OPEN_READONLY 0x00000001
#define SQLITE_OPEN_NOMUTEX 0x00008000
#define SQLITE_TRANSIENT ((sqlite3_destructor_type)-1)

int sqlite3_open(const char *filename, sqlite3 **database);
int sqlite3_open_v2(const char *filename, sqlite3 **database, int flags,
                    const char *vfs);
int sqlite3_close(sqlite3 *database);
const char *sqlite3_errmsg(sqlite3 *database);
int sqlite3_prepare_v2(sqlite3 *database, const char *sql, int byteCount,
                       sqlite3_stmt **statement, const char **tail);
int sqlite3_step(sqlite3_stmt *statement);
int sqlite3_finalize(sqlite3_stmt *statement);
const unsigned char *sqlite3_column_text(sqlite3_stmt *statement, int column);
long long sqlite3_column_int64(sqlite3_stmt *statement, int column);
double sqlite3_column_double(sqlite3_stmt *statement, int column);
int sqlite3_bind_double(sqlite3_stmt *statement, int index, double value);
int sqlite3_bind_text(sqlite3_stmt *statement, int index, const char *value,
                      int byteCount, sqlite3_destructor_type destructor);
int sqlite3_exec(sqlite3 *database, const char *sql,
                 int (*callback)(void *, int, char **, char **),
                 void *context, char **error);
void sqlite3_free(void *value);

#ifdef __cplusplus
}
#endif

#endif
