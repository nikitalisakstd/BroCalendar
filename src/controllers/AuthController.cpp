#include "controllers/AuthController.h"
#include <nlohmann/json.hpp>
#include <iostream>

crow::response AuthController::registerUser(const crow::request& req) {
    try {
        auto& db = DatabaseManager::getInstance();
        if (!db.isConnected()) {
            return crow::response(500, "Database not connected");
        }

        auto body = nlohmann::json::parse(req.body);
        std::string username = body.value("username", "");
        std::string email = body.value("email", "");
        std::string password = body.value("password", "");

        if (username.empty() || username[0] != '@') {
            nlohmann::json error;
            error["error"] = "Username must start with '@' symbol";
            return crow::response(400, error.dump());
        }

        if (email.empty() || password.empty()) {
            nlohmann::json error;
            error["error"] = "Email and password are required";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);
        
        pqxx::result existing = txn.exec_params(
            "SELECT id FROM users WHERE username = $1 OR email = $2",
            username, email
        );
        
        if (!existing.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Username or email already exists";
            return crow::response(409, error.dump());
        }

        // TODO: SECURITY - Implement proper password hashing (bcrypt/argon2)
        // Currently storing plain text passwords - NOT suitable for production!
        std::string password_hash = password;

        pqxx::result result = txn.exec_params(
            "INSERT INTO users (username, email, password_hash) "
            "VALUES ($1, $2, $3) "
            "RETURNING id, username, email, created_at",
            username, email, password_hash
        );
        txn.commit();

        if (result.empty()) {
            nlohmann::json error;
            error["error"] = "Failed to create user";
            return crow::response(500, error.dump());
        }

        User user;
        user.id = result[0]["id"].as<std::string>();
        user.username = result[0]["username"].as<std::string>();
        user.email = result[0]["email"].as<std::string>();
        user.created_at = result[0]["created_at"].as<std::string>();

        nlohmann::json response = user.toJson();
        return crow::response(201, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const pqxx::unique_violation& e) {
        nlohmann::json error;
        error["error"] = "Username or email already exists";
        return crow::response(409, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Registration error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response AuthController::login(const crow::request& req) {
    try {
        auto& db = DatabaseManager::getInstance();
        if (!db.isConnected()) {
            return crow::response(500, "Database not connected");
        }

        auto body = nlohmann::json::parse(req.body);
        std::string email = body.value("email", "");
        std::string password = body.value("password", "");

        if (email.empty() || password.empty()) {
            nlohmann::json error;
            error["error"] = "Email and password are required";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result result = txn.exec_params(
            "SELECT id, username, email, password_hash, created_at FROM users WHERE email = $1",
            email
        );
        txn.commit();

        if (result.empty()) {
            nlohmann::json error;
            error["error"] = "Invalid email or password";
            return crow::response(401, error.dump());
        }

        std::string stored_hash = result[0]["password_hash"].as<std::string>();
        
        // TODO: SECURITY - Implement proper password hashing verification
        // Currently comparing plain text - NOT suitable for production!
        if (stored_hash != password) {
            nlohmann::json error;
            error["error"] = "Invalid email or password";
            return crow::response(401, error.dump());
        }

        User user;
        user.id = result[0]["id"].as<std::string>();
        user.username = result[0]["username"].as<std::string>();
        user.email = result[0]["email"].as<std::string>();
        user.created_at = result[0]["created_at"].as<std::string>();

        nlohmann::json response = user.toJson();
        return crow::response(200, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Login error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}



