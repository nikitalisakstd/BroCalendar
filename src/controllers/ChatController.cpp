#include "controllers/ChatController.h"
#include <nlohmann/json.hpp>
#include <iostream>

crow::response ChatController::sendMessage(const crow::request& req, const std::string& group_id) {
    try {
        auto& db = DatabaseManager::getInstance();
        if (!db.isConnected()) {
            return crow::response(500, "Database not connected");
        }

        std::string user_id = req.get_header_value("X-User-Id");
        if (user_id.empty()) {
            nlohmann::json error;
            error["error"] = "X-User-Id header is required";
            return crow::response(401, error.dump());
        }

        auto body = nlohmann::json::parse(req.body);
        std::string content = body.value("content", "");
        
        if (content.empty()) {
            nlohmann::json error;
            error["error"] = "Message content is required";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result member_result = txn.exec_params(
            "SELECT user_id FROM group_members "
            "WHERE group_id = $1 AND user_id = $2",
            group_id, user_id
        );
        
        if (member_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "You are not a member of this group";
            return crow::response(403, error.dump());
        }

        pqxx::result user_result = txn.exec_params(
            "SELECT username FROM users WHERE id = $1",
            user_id
        );
        
        if (user_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "User not found";
            return crow::response(404, error.dump());
        }

        std::string username = user_result[0]["username"].as<std::string>();

        pqxx::result message_result = txn.exec_params(
            "INSERT INTO chat_messages (group_id, sender_id, content) "
            "VALUES ($1, $2, $3) "
            "RETURNING id, created_at",
            group_id, user_id, content
        );
        
        txn.commit();

        if (message_result.empty()) {
            nlohmann::json error;
            error["error"] = "Failed to send message";
            return crow::response(500, error.dump());
        }

        Message message;
        message.id = message_result[0]["id"].as<std::string>();
        message.group_id = group_id;
        message.sender_id = user_id;
        message.sender_username = username;
        message.content = content;
        message.created_at = message_result[0]["created_at"].as<std::string>();

        nlohmann::json response = message.toJson();
        return crow::response(201, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Send message error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response ChatController::getMessages(const crow::request& req, const std::string& group_id) {
    try {
        auto& db = DatabaseManager::getInstance();
        if (!db.isConnected()) {
            return crow::response(500, "Database not connected");
        }

        std::string user_id = req.get_header_value("X-User-Id");
        if (user_id.empty()) {
            nlohmann::json error;
            error["error"] = "X-User-Id header is required";
            return crow::response(401, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result member_result = txn.exec_params(
            "SELECT user_id FROM group_members "
            "WHERE group_id = $1 AND user_id = $2",
            group_id, user_id
        );
        
        if (member_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "You are not a member of this group";
            return crow::response(403, error.dump());
        }

        pqxx::result result = txn.exec_params(
            "SELECT cm.id, cm.group_id, cm.sender_id, u.username as sender_username, "
            "cm.content, cm.created_at "
            "FROM chat_messages cm "
            "INNER JOIN users u ON cm.sender_id = u.id "
            "WHERE cm.group_id = $1 "
            "ORDER BY cm.created_at ASC",
            group_id
        );
        
        txn.commit();

        nlohmann::json messages = nlohmann::json::array();
        for (const auto& row : result) {
            Message message;
            message.id = row["id"].as<std::string>();
            message.group_id = row["group_id"].as<std::string>();
            message.sender_id = row["sender_id"].as<std::string>();
            message.sender_username = row["sender_username"].as<std::string>();
            message.content = row["content"].as<std::string>();
            message.created_at = row["created_at"].as<std::string>();
            messages.push_back(message.toJson());
        }

        nlohmann::json response;
        response["messages"] = messages;
        return crow::response(200, response.dump());

    } catch (const std::exception& e) {
        std::cerr << "Get messages error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}



