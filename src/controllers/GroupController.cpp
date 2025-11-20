#include "controllers/GroupController.h"
#include <nlohmann/json.hpp>
#include <iostream>

crow::response GroupController::createGroup(const crow::request& req) {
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
        std::string name = body.value("name", "");
        
        if (name.empty()) {
            nlohmann::json error;
            error["error"] = "Group name is required";
            return crow::response(400, error.dump());
        }

        std::string description = body.value("description", "");

        auto conn = db.getConnection();
        pqxx::work txn(*conn);
        
        pqxx::result user_result = txn.exec_params(
            "SELECT id FROM users WHERE id = $1",
            user_id
        );
        
        if (user_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "User not found";
            return crow::response(404, error.dump());
        }

        pqxx::result group_result = txn.exec_params(
            "INSERT INTO groups (name, description) "
            "VALUES ($1, $2) "
            "RETURNING id, name, description, created_at",
            name, description
        );
        
        if (group_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Failed to create group";
            return crow::response(500, error.dump());
        }

        std::string group_id = group_result[0]["id"].as<std::string>();

        txn.exec_params(
            "INSERT INTO group_members (group_id, user_id, role) "
            "VALUES ($1, $2, 'admin')",
            group_id, user_id
        );
        
        txn.commit();

        Group group;
        group.id = group_id;
        group.name = group_result[0]["name"].as<std::string>();
        group.description = group_result[0]["description"].as<std::string>();
        group.created_at = group_result[0]["created_at"].as<std::string>();

        nlohmann::json response = group.toJson();
        return crow::response(201, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Create group error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response GroupController::listGroups(const crow::request& req) {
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

        pqxx::result result = txn.exec_params(
            "SELECT g.id, g.name, g.description, g.created_at, gm.role "
            "FROM groups g "
            "INNER JOIN group_members gm ON g.id = gm.group_id "
            "WHERE gm.user_id = $1 "
            "ORDER BY g.created_at DESC",
            user_id
        );
        
        txn.commit();

        nlohmann::json groups = nlohmann::json::array();
        for (const auto& row : result) {
            Group group;
            group.id = row["id"].as<std::string>();
            group.name = row["name"].as<std::string>();
            group.description = row["description"].as<std::string>();
            group.created_at = row["created_at"].as<std::string>();
            
            nlohmann::json groupJson = group.toJson();
            groupJson["role"] = row["role"].as<std::string>();
            groups.push_back(groupJson);
        }

        nlohmann::json response;
        response["groups"] = groups;
        return crow::response(200, response.dump());

    } catch (const std::exception& e) {
        std::cerr << "List groups error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response GroupController::addMember(const crow::request& req, const std::string& group_id) {
    try {
        auto& db = DatabaseManager::getInstance();
        if (!db.isConnected()) {
            return crow::response(500, "Database not connected");
        }

        std::string requester_id = req.get_header_value("X-User-Id");
        if (requester_id.empty()) {
            nlohmann::json error;
            error["error"] = "X-User-Id header is required";
            return crow::response(401, error.dump());
        }

        auto body = nlohmann::json::parse(req.body);
        std::string username = body.value("username", "");
        
        if (username.empty()) {
            nlohmann::json error;
            error["error"] = "Username is required";
            return crow::response(400, error.dump());
        }

        if (username[0] != '@') {
            nlohmann::json error;
            error["error"] = "Username must start with '@' symbol";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result requester_check = txn.exec_params(
            "SELECT role FROM group_members "
            "WHERE group_id = $1 AND user_id = $2",
            group_id, requester_id
        );
        
        if (requester_check.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "You are not a member of this group";
            return crow::response(403, error.dump());
        }

        pqxx::result user_result = txn.exec_params(
            "SELECT id FROM users WHERE username = $1",
            username
        );
        
        if (user_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "User not found";
            return crow::response(404, error.dump());
        }

        std::string new_member_id = user_result[0]["id"].as<std::string>();

        pqxx::result existing = txn.exec_params(
            "SELECT user_id FROM group_members "
            "WHERE group_id = $1 AND user_id = $2",
            group_id, new_member_id
        );
        
        if (!existing.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "User is already a member of this group";
            return crow::response(409, error.dump());
        }

        txn.exec_params(
            "INSERT INTO group_members (group_id, user_id, role) "
            "VALUES ($1, $2, 'member')",
            group_id, new_member_id
        );
        
        txn.commit();

        nlohmann::json response;
        response["message"] = "Member added successfully";
        response["group_id"] = group_id;
        response["username"] = username;
        return crow::response(200, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const pqxx::unique_violation& e) {
        nlohmann::json error;
        error["error"] = "User is already a member of this group";
        return crow::response(409, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Add member error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response GroupController::joinGroup(const crow::request& req) {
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
        std::string identifier = body.value("identifier", "");
        
        if (identifier.empty()) {
            nlohmann::json error;
            error["error"] = "Group identifier (username or ID) is required";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        // Try to find group by ID or by admin username
        pqxx::result group_result;
        if (identifier[0] == '@') {
            // Find group by admin username
            group_result = txn.exec_params(
                "SELECT g.id FROM groups g "
                "INNER JOIN group_members gm ON g.id = gm.group_id "
                "INNER JOIN users u ON gm.user_id = u.id "
                "WHERE u.username = $1 AND gm.role = 'admin'",
                identifier
            );
        } else {
            // Try as UUID
            group_result = txn.exec_params(
                "SELECT id FROM groups WHERE id::text = $1",
                identifier
            );
        }
        
        if (group_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Group not found";
            return crow::response(404, error.dump());
        }

        std::string group_id = group_result[0]["id"].as<std::string>();

        pqxx::result existing = txn.exec_params(
            "SELECT user_id FROM group_members "
            "WHERE group_id = $1 AND user_id = $2",
            group_id, user_id
        );
        
        if (!existing.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "You are already a member of this group";
            return crow::response(409, error.dump());
        }

        txn.exec_params(
            "INSERT INTO group_members (group_id, user_id, role) "
            "VALUES ($1, $2, 'member')",
            group_id, user_id
        );
        
        txn.commit();

        nlohmann::json response;
        response["message"] = "Successfully joined group";
        response["group_id"] = group_id;
        return crow::response(200, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Join group error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response GroupController::requestJoin(const crow::request& req) {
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
        std::string identifier = body.value("identifier", "");
        
        if (identifier.empty()) {
            nlohmann::json error;
            error["error"] = "Group identifier is required";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result group_result;
        if (identifier[0] == '@') {
            group_result = txn.exec_params(
                "SELECT g.id FROM groups g "
                "INNER JOIN group_members gm ON g.id = gm.group_id "
                "INNER JOIN users u ON gm.user_id = u.id "
                "WHERE u.username = $1 AND gm.role = 'admin'",
                identifier
            );
        } else {
            group_result = txn.exec_params(
                "SELECT id FROM groups WHERE id::text = $1",
                identifier
            );
        }
        
        if (group_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Group not found";
            return crow::response(404, error.dump());
        }

        std::string group_id = group_result[0]["id"].as<std::string>();

        pqxx::result existing = txn.exec_params(
            "SELECT user_id FROM group_members WHERE group_id = $1 AND user_id = $2",
            group_id, user_id
        );
        
        if (!existing.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "You are already a member of this group";
            return crow::response(409, error.dump());
        }

        pqxx::result request_existing = txn.exec_params(
            "SELECT id FROM group_join_requests WHERE group_id = $1 AND user_id = $2 AND status = 'pending'",
            group_id, user_id
        );
        
        if (!request_existing.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Request already pending";
            return crow::response(409, error.dump());
        }

        txn.exec_params(
            "INSERT INTO group_join_requests (group_id, user_id, status) "
            "VALUES ($1, $2, 'pending')",
            group_id, user_id
        );
        
        txn.commit();

        nlohmann::json response;
        response["message"] = "Join request sent successfully";
        response["group_id"] = group_id;
        return crow::response(200, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const pqxx::unique_violation& e) {
        nlohmann::json error;
        error["error"] = "Request already pending or duplicate entry";
        return crow::response(409, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Request join error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response GroupController::getRequests(const crow::request& req, const std::string& group_id) {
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

        pqxx::result admin_check = txn.exec_params(
            "SELECT role FROM group_members WHERE group_id = $1 AND user_id = $2",
            group_id, user_id
        );
        
        if (admin_check.empty() || admin_check[0]["role"].as<std::string>() != "admin") {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Only admins can view requests";
            return crow::response(403, error.dump());
        }

        pqxx::result result = txn.exec_params(
            "SELECT gjr.id, gjr.user_id, gjr.status, gjr.created_at, u.username "
            "FROM group_join_requests gjr "
            "INNER JOIN users u ON gjr.user_id = u.id "
            "WHERE gjr.group_id = $1 AND gjr.status = 'pending' "
            "ORDER BY gjr.created_at DESC",
            group_id
        );
        
        txn.commit();

        nlohmann::json requests = nlohmann::json::array();
        for (const auto& row : result) {
            nlohmann::json request;
            request["id"] = row["id"].as<std::string>();
            request["user_id"] = row["user_id"].as<std::string>();
            request["username"] = row["username"].as<std::string>();
            request["status"] = row["status"].as<std::string>();
            request["created_at"] = row["created_at"].as<std::string>();
            requests.push_back(request);
        }

        nlohmann::json response;
        response["requests"] = requests;
        return crow::response(200, response.dump());

    } catch (const std::exception& e) {
        std::cerr << "Get requests error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response GroupController::handleRequest(const crow::request& req, const std::string& group_id, const std::string& request_id, const std::string& action) {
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

        if (action != "approve" && action != "reject") {
            nlohmann::json error;
            error["error"] = "Invalid action. Use 'approve' or 'reject'";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result admin_check = txn.exec_params(
            "SELECT role FROM group_members WHERE group_id = $1 AND user_id = $2",
            group_id, user_id
        );
        
        if (admin_check.empty() || admin_check[0]["role"].as<std::string>() != "admin") {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Only admins can handle requests";
            return crow::response(403, error.dump());
        }

        pqxx::result request_result = txn.exec_params(
            "SELECT user_id FROM group_join_requests WHERE id = $1 AND group_id = $2 AND status = 'pending'",
            request_id, group_id
        );
        
        if (request_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Request not found or already processed";
            return crow::response(404, error.dump());
        }

        std::string requester_id = request_result[0]["user_id"].as<std::string>();

        if (action == "approve") {
            txn.exec_params(
                "INSERT INTO group_members (group_id, user_id, role) "
                "VALUES ($1, $2, 'member') "
                "ON CONFLICT (group_id, user_id) DO NOTHING",
                group_id, requester_id
            );
        }

        std::string new_status = action == "approve" ? "approved" : "rejected";
        txn.exec_params(
            "UPDATE group_join_requests SET status = $1 WHERE id = $2",
            new_status, request_id
        );
        
        txn.commit();

        nlohmann::json response;
        response["message"] = action == "approve" ? "Request approved" : "Request rejected";
        return crow::response(200, response.dump());

    } catch (const pqxx::unique_violation& e) {
        nlohmann::json error;
        error["error"] = "User is already a member";
        return crow::response(409, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Handle request error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

