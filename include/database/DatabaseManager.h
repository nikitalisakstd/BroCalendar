#ifndef DATABASE_MANAGER_H
#define DATABASE_MANAGER_H

#include <memory>
#include <string>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <pqxx/pqxx>

/**
 * DatabaseManager - Singleton RAII wrapper for PostgreSQL connections using libpqxx
 * Uses thread-local connections to support multithreaded access
 */
class DatabaseManager {
public:
    static DatabaseManager& getInstance();
    bool initialize(const std::string& connection_string);
    std::shared_ptr<pqxx::connection> getConnection();
    pqxx::result executeQuery(const std::string& query);
    bool isConnected() const;
    void close();

    DatabaseManager(const DatabaseManager&) = delete;
    DatabaseManager& operator=(const DatabaseManager&) = delete;

private:
    DatabaseManager() = default;
    ~DatabaseManager() = default;
    
    std::shared_ptr<pqxx::connection> getThreadLocalConnection();

    std::string connection_string_;
    std::shared_ptr<pqxx::connection> connection_;  // Kept for backward compatibility check
    bool connected_ = false;
    std::mutex connections_mutex_;
    std::unordered_map<std::thread::id, std::shared_ptr<pqxx::connection>> thread_connections_;
};

#endif // DATABASE_MANAGER_H


