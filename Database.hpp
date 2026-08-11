#ifndef DATABASE_HPP
#define DATABASE_HPP

#include "Matrix.hpp"
#include <sqlite3.h>
#include <string>
#include <vector>
#include <stdexcept>
#include <iostream>

struct SavedMatrix {
    int id;
    int userId;
    std::string name;
    int rows;
    int cols;
    std::string dataJson;
    std::string createdAt;
};

struct HistoryEntry {
    int id;
    int userId;
    std::string operation;
    std::string resultJson;
    std::string timestamp;
};

struct UserRecord {
    int id;
    std::string username;
    std::string createdAt;
};

class Database {
private:
    sqlite3* db;

    void executeNonQuery(const std::string& sql) {
        char* errMsg = nullptr;
        int rc = sqlite3_exec(db, sql.c_str(), nullptr, nullptr, &errMsg);
        if (rc != SQLITE_OK) {
            std::string error = errMsg ? errMsg : "Unknown SQLite error";
            sqlite3_free(errMsg);
            throw std::runtime_error("SQLite execution error: " + error);
        }
    }

public:
    explicit Database(const std::string& dbPath = "matrix_system.db") : db(nullptr) {
        int rc = sqlite3_open(dbPath.c_str(), &db);
        if (rc != SQLITE_OK) {
            std::string error = sqlite3_errmsg(db);
            throw std::runtime_error("Failed to open database '" + dbPath + "': " + error);
        }
        initTables();
    }

    ~Database() {
        if (db) {
            sqlite3_close(db);
        }
    }

    // Disable copy operations
    Database(const Database&) = delete;
    Database& operator=(const Database&) = delete;

    // Enable move operations
    Database(Database&& other) noexcept : db(other.db) {
        other.db = nullptr;
    }

    Database& operator=(Database&& other) noexcept {
        if (this != &other) {
            if (db) sqlite3_close(db);
            db = other.db;
            other.db = nullptr;
        }
        return *this;
    }

    void initTables() {
        const char* createUsersTable = R"(
            CREATE TABLE IF NOT EXISTS users (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                username TEXT UNIQUE NOT NULL,
                password TEXT NOT NULL,
                created_at DATETIME DEFAULT CURRENT_TIMESTAMP
            );
        )";

        const char* createMatricesTable = R"(
            CREATE TABLE IF NOT EXISTS matrices (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER DEFAULT 1,
                name TEXT NOT NULL,
                rows INTEGER NOT NULL,
                cols INTEGER NOT NULL,
                data_json TEXT NOT NULL,
                created_at DATETIME DEFAULT CURRENT_TIMESTAMP,
                UNIQUE(user_id, name)
            );
        )";

        const char* createHistoryTable = R"(
            CREATE TABLE IF NOT EXISTS history (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                user_id INTEGER DEFAULT 1,
                operation TEXT NOT NULL,
                result_json TEXT NOT NULL,
                timestamp DATETIME DEFAULT CURRENT_TIMESTAMP
            );
        )";

        executeNonQuery(createUsersTable);
        executeNonQuery(createMatricesTable);
        executeNonQuery(createHistoryTable);

        // Migrations for existing database schemas
        char* errMsg = nullptr;
        sqlite3_exec(db, "ALTER TABLE matrices ADD COLUMN user_id INTEGER DEFAULT 1;", nullptr, nullptr, &errMsg);
        sqlite3_free(errMsg);
        errMsg = nullptr;
        sqlite3_exec(db, "ALTER TABLE history ADD COLUMN user_id INTEGER DEFAULT 1;", nullptr, nullptr, &errMsg);
        sqlite3_free(errMsg);
    }

    // ==========================================
    // User Authentication Functions
    // ==========================================

    std::pair<int, std::vector<std::string>> getRegisteredUserCount() {
        int count = 0;
        std::vector<std::string> usernames;
        const char* sql = "SELECT username FROM users ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) == SQLITE_OK) {
            while (sqlite3_step(stmt) == SQLITE_ROW) {
                const unsigned char* uText = sqlite3_column_text(stmt, 0);
                if (uText) {
                    usernames.push_back(reinterpret_cast<const char*>(uText));
                }
                count++;
            }
            sqlite3_finalize(stmt);
        }
        return {count, usernames};
    }

    int registerUser(const std::string& username, const std::string& password) {
        if (username.empty() || password.empty()) {
            throw std::invalid_argument("Username and password cannot be empty.");
        }
        const char* sql = "INSERT INTO users (username, password) VALUES (?, ?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_TRANSIENT);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            throw std::invalid_argument("Username already exists or is invalid.");
        }
        return static_cast<int>(sqlite3_last_insert_rowid(db));
    }

    int loginUser(const std::string& username, const std::string& password) {
        const char* sql = "SELECT id FROM users WHERE username = ? AND password = ?;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        sqlite3_bind_text(stmt, 1, username.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 2, password.c_str(), -1, SQLITE_TRANSIENT);

        int userId = -1;
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            userId = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
        return userId;
    }

    // ==========================================
    // Matrix Persistence (User Scoped)
    // ==========================================

    bool saveMatrix(const std::string& name, const Matrix& matrix, int userId = 1) {
        const char* sql = "INSERT OR REPLACE INTO matrices (user_id, name, rows, cols, data_json) VALUES (?, ?, ?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        std::string json = matrix.toJson();
        sqlite3_bind_int(stmt, 1, userId);
        sqlite3_bind_text(stmt, 2, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 3, static_cast<int>(matrix.getRows()));
        sqlite3_bind_int(stmt, 4, static_cast<int>(matrix.getCols()));
        sqlite3_bind_text(stmt, 5, json.c_str(), -1, SQLITE_TRANSIENT);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            throw std::runtime_error(std::string("Failed to save matrix: ") + sqlite3_errmsg(db));
        }
        return true;
    }

    std::vector<SavedMatrix> getSavedMatrices(int userId = 1) {
        std::vector<SavedMatrix> list;
        const char* sql = "SELECT id, user_id, name, rows, cols, data_json, created_at FROM matrices WHERE user_id = ? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        sqlite3_bind_int(stmt, 1, userId);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            SavedMatrix m;
            m.id = sqlite3_column_int(stmt, 0);
            m.userId = sqlite3_column_int(stmt, 1);
            const unsigned char* nameText = sqlite3_column_text(stmt, 2);
            m.name = nameText ? reinterpret_cast<const char*>(nameText) : "";
            m.rows = sqlite3_column_int(stmt, 3);
            m.cols = sqlite3_column_int(stmt, 4);
            const unsigned char* jsonText = sqlite3_column_text(stmt, 5);
            m.dataJson = jsonText ? reinterpret_cast<const char*>(jsonText) : "";
            const unsigned char* timeText = sqlite3_column_text(stmt, 6);
            m.createdAt = timeText ? reinterpret_cast<const char*>(timeText) : "";
            list.push_back(m);
        }

        sqlite3_finalize(stmt);
        return list;
    }

    Matrix getMatrix(const std::string& name, int userId = 1) {
        const char* sql = "SELECT data_json FROM matrices WHERE name = ? AND user_id = ?;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        sqlite3_bind_text(stmt, 1, name.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_int(stmt, 2, userId);

        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const unsigned char* jsonText = sqlite3_column_text(stmt, 0);
            std::string jsonStr = jsonText ? reinterpret_cast<const char*>(jsonText) : "";
            sqlite3_finalize(stmt);
            return Matrix::fromJson(jsonStr);
        } else {
            sqlite3_finalize(stmt);
            throw std::invalid_argument("Matrix not found in database: " + name);
        }
    }

    // ==========================================
    // History Persistence (User Scoped)
    // ==========================================

    bool logHistory(const std::string& operation, const std::string& resultJson, int userId = 1) {
        const char* sql = "INSERT INTO history (user_id, operation, result_json) VALUES (?, ?, ?);";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        sqlite3_bind_int(stmt, 1, userId);
        sqlite3_bind_text(stmt, 2, operation.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(stmt, 3, resultJson.c_str(), -1, SQLITE_TRANSIENT);

        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);

        if (rc != SQLITE_DONE) {
            throw std::runtime_error(std::string("Failed to log history: ") + sqlite3_errmsg(db));
        }
        return true;
    }

    bool logHistory(const std::string& operation, const Matrix& resultMatrix, int userId = 1) {
        return logHistory(operation, resultMatrix.toJson(), userId);
    }

    std::vector<HistoryEntry> getHistory(int userId = 1) {
        std::vector<HistoryEntry> list;
        const char* sql = "SELECT id, user_id, operation, result_json, timestamp FROM history WHERE user_id = ? ORDER BY id ASC;";
        sqlite3_stmt* stmt = nullptr;

        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }

        sqlite3_bind_int(stmt, 1, userId);

        while (sqlite3_step(stmt) == SQLITE_ROW) {
            HistoryEntry h;
            h.id = sqlite3_column_int(stmt, 0);
            h.userId = sqlite3_column_int(stmt, 1);
            const unsigned char* opText = sqlite3_column_text(stmt, 2);
            h.operation = opText ? reinterpret_cast<const char*>(opText) : "";
            const unsigned char* jsonText = sqlite3_column_text(stmt, 3);
            h.resultJson = jsonText ? reinterpret_cast<const char*>(jsonText) : "";
            const unsigned char* timeText = sqlite3_column_text(stmt, 4);
            h.timestamp = timeText ? reinterpret_cast<const char*>(timeText) : "";
            list.push_back(h);
        }

        sqlite3_finalize(stmt);
        return list;
    }

    bool deleteHistoryItem(int historyId, int userId = 1) {
        const char* sql = "DELETE FROM history WHERE id = ? AND user_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }
        sqlite3_bind_int(stmt, 1, historyId);
        sqlite3_bind_int(stmt, 2, userId);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return rc == SQLITE_DONE;
    }

    bool clearAllHistory(int userId = 1) {
        const char* sql = "DELETE FROM history WHERE user_id = ?;";
        sqlite3_stmt* stmt = nullptr;
        if (sqlite3_prepare_v2(db, sql, -1, &stmt, nullptr) != SQLITE_OK) {
            throw std::runtime_error(std::string("Failed to prepare statement: ") + sqlite3_errmsg(db));
        }
        sqlite3_bind_int(stmt, 1, userId);
        int rc = sqlite3_step(stmt);
        sqlite3_finalize(stmt);
        return rc == SQLITE_DONE;
    }
};

#endif // DATABASE_HPP
