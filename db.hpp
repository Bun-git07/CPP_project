#ifndef DB_HPP
#define DB_HPP

#include "class.hpp"
#include <sqlite3.h>
#include <iostream>
#include <string>

using namespace std;

// Initialize SQLite3 database and create the instructions table if it doesn't exist
inline bool init_database(const string &db_name)
{
    sqlite3 *db = nullptr;
    if (sqlite3_open(db_name.c_str(), &db) != SQLITE_OK)
    {
        cerr << "[SQLite Error] Cannot open database: " << sqlite3_errmsg(db) << endl;
        return false;
    }

    const char *create_sql =
        "CREATE TABLE IF NOT EXISTS instructions ("
        "id INTEGER PRIMARY KEY AUTOINCREMENT,"
        "category INTEGER NOT NULL,"
        "mnemonic TEXT NOT NULL,"
        "syntax TEXT NOT NULL,"
        "bytes TEXT NOT NULL,"
        "description TEXT,"
        "action TEXT,"
        "flags TEXT,"
        "example TEXT"
        ");";

    char *err_msg = nullptr;
    if (sqlite3_exec(db, create_sql, nullptr, nullptr, &err_msg) != SQLITE_OK)
    {
        cerr << "[SQLite Error] Table creation failed: " << err_msg << endl;
        sqlite3_free(err_msg);
        sqlite3_close(db);
        return false;
    }

    sqlite3_close(db);
    return true;
}

// Load all instructions from SQLite3 into the 5 Doubly Linked Lists
inline int load_from_sqlite(const string &db_name, ins_list lists[5])
{
    sqlite3 *db = nullptr;
    if (sqlite3_open(db_name.c_str(), &db) != SQLITE_OK)
    {
        return -1;
    }

    const char *select_sql =
        "SELECT category, mnemonic, syntax, bytes, description, action, flags, example "
        "FROM instructions ORDER BY id ASC;";

    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db, select_sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return -1;
    }

    int count = 0;
    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        int cat = sqlite3_column_int(stmt, 0);
        auto get_col = [&](int col) -> string
        {
            const unsigned char *txt = sqlite3_column_text(stmt, col);
            return txt ? reinterpret_cast<const char *>(txt) : "";
        };

        string mnem = get_col(1);
        string syn = get_col(2);
        string bytes = get_col(3);
        string desc = get_col(4);
        string act = get_col(5);
        string flg = get_col(6);
        string ex = get_col(7);

        if (cat >= 0 && cat < 5)
        {
            lists[cat].add_tail(new ins(mnem, syn, bytes, desc, act, flg, ex));
            count++;
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_close(db);
    return count;
}

// Synchronize all 5 Doubly Linked Lists to SQLite3 (called after Create / Update / Delete)
inline bool sync_to_sqlite(const string &db_name, ins_list lists[5])
{
    sqlite3 *db = nullptr;
    if (sqlite3_open(db_name.c_str(), &db) != SQLITE_OK)
    {
        return false;
    }

    char *err_msg = nullptr;
    sqlite3_exec(db, "BEGIN TRANSACTION;", nullptr, nullptr, &err_msg);
    sqlite3_exec(db, "DELETE FROM instructions;", nullptr, nullptr, &err_msg);

    const char *insert_sql =
        "INSERT INTO instructions (category, mnemonic, syntax, bytes, description, action, flags, example) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?);";

    sqlite3_stmt *stmt = nullptr;
    if (sqlite3_prepare_v2(db, insert_sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        sqlite3_close(db);
        return false;
    }

    for (int cat = 0; cat < 5; cat++)
    {
        ins *curr = lists[cat].get_head();
        while (curr != nullptr)
        {
            sqlite3_bind_int(stmt, 1, cat);
            sqlite3_bind_text(stmt, 2, curr->get_mnemonic().c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 3, curr->get_syntax().c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 4, curr->get_bytes().c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 5, curr->get_description().c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 6, curr->get_action().c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 7, curr->get_flags().c_str(), -1, SQLITE_TRANSIENT);
            sqlite3_bind_text(stmt, 8, curr->get_example().c_str(), -1, SQLITE_TRANSIENT);

            sqlite3_step(stmt);
            sqlite3_reset(stmt);
            curr = curr->get_next();
        }
    }

    sqlite3_finalize(stmt);
    sqlite3_exec(db, "COMMIT;", nullptr, nullptr, &err_msg);
    sqlite3_close(db);
    return true;
}

#endif