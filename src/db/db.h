#pragma once

#include <libpq-fe.h>
#include <stddef.h>

// Initialize the connection pool with 'size' connections.
// Returns 0 on success, non-zero on failure.
int db_pool_init(size_t size);

// Register a prepared statement BEFORE pool init
int db_register_prepared(const char *name, const char *sql);

// Get a connection from the pool. Blocks up to ~5 s when none is available;
// returns NULL on timeout (also when the pool was never initialized).
PGconn *db_pool_acquire(void);

// Return a connection to the pool.
void db_pool_release(const PGconn *conn);

// Drop all connections currently back in the pool (in-flight connections are
// dropped by db_pool_release() instead). Used by the health checker after a
// failed probe so the pool re-establishes fresh connections quickly.
void db_pool_reset(void);

// Close all connections and free the pool.
void db_pool_destroy(void);
