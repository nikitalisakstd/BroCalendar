#include "database/DatabaseManager.h"
#include <stdexcept>
#include <iostream>

DatabaseManager& DatabaseManager::getInstance() {
    static DatabaseManager instance;
    return instance;
}

bool DatabaseManager::initialize(const std::string& connection_string) {
    try {
        connection_string_ = connection_string;
        // Create a test connection to verify connectivity
        connection_ = std::make_shared<pqxx::connection>(connection_string);
        
        if (connection_->is_open()) {
            connected_ = true;
            std::cout << "Database connection established successfully." << std::endl;
            return true;
        } else {
            connected_ = false;
            std::cerr << "Failed to establish database connection." << std::endl;
            return false;
        }
    } catch (const std::exception& e) {
        std::cerr << "Database connection error: " << e.what() << std::endl;
        connected_ = false;
        return false;
    }
}

/**
 * Gets or creates a thread-local database connection
 * pqxx::connection is not thread-safe, so each thread needs its own connection
 * This method implements a connection pool per thread
 * 
 * @return Shared pointer to thread-local database connection
 * @throws std::runtime_error if database is not initialized or connection fails
 */
std::shared_ptr<pqxx::connection> DatabaseManager::getThreadLocalConnection() {
    if (!connected_) {
        throw std::runtime_error("Database not initialized. Call initialize() first.");
    }
    
    std::thread::id thread_id = std::this_thread::get_id();
    
    // Check if this thread already has a connection
    {
        std::lock_guard<std::mutex> lock(connections_mutex_);
        auto it = thread_connections_.find(thread_id);
        if (it != thread_connections_.end()) {
            // Check if connection is still valid
            if (it->second && it->second->is_open()) {
                return it->second;
            }
            // Connection is dead, remove it
            thread_connections_.erase(it);
        }
    }
    
    // Create a new connection for this thread
    try {
        auto new_conn = std::make_shared<pqxx::connection>(connection_string_);
        if (!new_conn->is_open()) {
            throw std::runtime_error("Failed to create thread-local database connection");
        }
        
        std::lock_guard<std::mutex> lock(connections_mutex_);
        thread_connections_[thread_id] = new_conn;
        return new_conn;
    } catch (const std::exception& e) {
        std::cerr << "Failed to create thread-local connection: " << e.what() << std::endl;
        throw;
    }
}

std::shared_ptr<pqxx::connection> DatabaseManager::getConnection() {
    return getThreadLocalConnection();
}

pqxx::result DatabaseManager::executeQuery(const std::string& query) {
    if (!connected_) {
        throw std::runtime_error("Database not initialized.");
    }
    
    try {
        auto conn = getThreadLocalConnection();
        pqxx::work txn(*conn);
        pqxx::result result = txn.exec(query);
        txn.commit();
        return result;
    } catch (const std::exception& e) {
        std::cerr << "Query execution error: " << e.what() << std::endl;
        throw;
    }
}

bool DatabaseManager::isConnected() const {
    return connected_;
}

void DatabaseManager::close() {
    std::lock_guard<std::mutex> lock(connections_mutex_);
    
    // Close all thread-local connections
    for (auto& pair : thread_connections_) {
        if (pair.second && pair.second->is_open()) {
            pair.second->close();
        }
    }
    thread_connections_.clear();
    
    // Close the main connection
    if (connection_ && connection_->is_open()) {
        connection_->close();
    }
    connected_ = false;
}


