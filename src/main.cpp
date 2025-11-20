#include <crow.h>
#include <iostream>
#include <string>
#include <fstream>
#include <sstream>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <pqxx/pqxx>
#include "database/DatabaseManager.h"
#include "controllers/AuthController.h"
#include "controllers/GroupController.h"
#include "controllers/ChatController.h"
#include "controllers/EventController.h"

namespace fs = std::filesystem;

std::string getMimeType(const std::string& filepath) {
    std::string ext = fs::path(filepath).extension().string();
    if (ext == ".html") return "text/html";
    if (ext == ".css") return "text/css";
    if (ext == ".js") return "application/javascript";
    if (ext == ".svg") return "image/svg+xml";
    if (ext == ".png") return "image/png";
    if (ext == ".jpg" || ext == ".jpeg") return "image/jpeg";
    if (ext == ".json") return "application/json";
    return "application/octet-stream";
}

crow::response serveStaticFile(const std::string& filepath) {
    fs::path staticPath;
    
    staticPath = fs::current_path() / "static" / filepath;
    
    if (!fs::exists(staticPath) || !fs::is_regular_file(staticPath)) {
        staticPath = fs::current_path().parent_path() / "static" / filepath;
    }
    
    if (!fs::exists(staticPath) || !fs::is_regular_file(staticPath)) {
        staticPath = fs::path("static") / filepath;
    }
    
    if (!fs::exists(staticPath) || !fs::is_regular_file(staticPath)) {
        crow::response res(404);
        res.body = "File not found: " + filepath;
        return res;
    }

    std::ifstream file(staticPath, std::ios::binary);
    if (!file.is_open()) {
        crow::response res(500);
        res.body = "Error reading file";
        return res;
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    
    crow::response res(200);
    res.body = buffer.str();
    res.set_header("Content-Type", getMimeType(staticPath.string()));
    return res;
}

/**
 * Main application entry point
 * Initializes database connection, runs migrations, and sets up API routes
 */
int main(int argc, char* argv[]) {
    crow::SimpleApp app;

    // Get database connection string from environment or use default
    std::string db_connection = std::getenv("DATABASE_URL") ? 
                                std::getenv("DATABASE_URL") : 
                                "postgresql://postgres@localhost:5432/brocalendar";

    // Initialize database connection
    auto& db = DatabaseManager::getInstance();
    if (!db.initialize(db_connection)) {
        std::cerr << "Failed to connect to database. Exiting." << std::endl;
        return 1;
    }

    // Run database migrations on startup
    // This ensures the database schema is up to date
    try {
        auto conn = db.getConnection();
        pqxx::work txn(*conn);
        
        // Add is_confirmed column if it doesn't exist (for event finalization feature)
        txn.exec("ALTER TABLE events ADD COLUMN IF NOT EXISTS is_confirmed BOOLEAN DEFAULT FALSE");
        
        // Update existing events: if is_group_proposal is FALSE, set is_confirmed to TRUE
        // This migrates old events to the new schema
        txn.exec("UPDATE events SET is_confirmed = TRUE WHERE is_group_proposal = FALSE AND is_confirmed = FALSE");
        
        txn.commit();
        std::cout << "Database migrations completed successfully." << std::endl;
    } catch (const std::exception& e) {
        std::cerr << "Migration error: " << e.what() << std::endl;
        // Don't exit - the column might already exist, which is fine
    }

    // API routes
    CROW_ROUTE(app, "/health")
    ([]() {
        auto& db = DatabaseManager::getInstance();
        nlohmann::json response;
        response["status"] = "ok";
        response["database"] = db.isConnected() ? "connected" : "disconnected";
        return crow::response(200, response.dump());
    });

    // Auth routes
    CROW_ROUTE(app, "/auth/register").methods("POST"_method)
    ([](const crow::request& req) {
        return AuthController::registerUser(req);
    });

    CROW_ROUTE(app, "/auth/login").methods("POST"_method)
    ([](const crow::request& req) {
        return AuthController::login(req);
    });

    // Group routes
    CROW_ROUTE(app, "/groups").methods("POST"_method)
    ([](const crow::request& req) {
        return GroupController::createGroup(req);
    });

    CROW_ROUTE(app, "/groups").methods("GET"_method)
    ([](const crow::request& req) {
        return GroupController::listGroups(req);
    });

    CROW_ROUTE(app, "/groups/join").methods("POST"_method)
    ([](const crow::request& req) {
        return GroupController::joinGroup(req);
    });

    CROW_ROUTE(app, "/groups/request-join").methods("POST"_method)
    ([](const crow::request& req) {
        return GroupController::requestJoin(req);
    });

    CROW_ROUTE(app, "/groups/<string>/add_member").methods("POST"_method)
    ([](const crow::request& req, const std::string& group_id) {
        return GroupController::addMember(req, group_id);
    });

    CROW_ROUTE(app, "/groups/<string>/requests").methods("GET"_method)
    ([](const crow::request& req, const std::string& group_id) {
        return GroupController::getRequests(req, group_id);
    });

    CROW_ROUTE(app, "/groups/<string>/requests/<string>/<string>").methods("POST"_method)
    ([](const crow::request& req, const std::string& group_id, const std::string& request_id, const std::string& action) {
        return GroupController::handleRequest(req, group_id, request_id, action);
    });

    // Chat routes
    CROW_ROUTE(app, "/groups/<string>/messages").methods("GET"_method)
    ([](const crow::request& req, const std::string& group_id) {
        return ChatController::getMessages(req, group_id);
    });

    CROW_ROUTE(app, "/groups/<string>/messages").methods("POST"_method)
    ([](const crow::request& req, const std::string& group_id) {
        return ChatController::sendMessage(req, group_id);
    });

    // Event routes
    CROW_ROUTE(app, "/events").methods("POST"_method)
    ([](const crow::request& req) {
        return EventController::createEvent(req);
    });

    CROW_ROUTE(app, "/events/vote").methods("POST"_method)
    ([](const crow::request& req) {
        return EventController::voteOnEvent(req);
    });

    CROW_ROUTE(app, "/groups/<string>/events").methods("GET"_method)
    ([](const crow::request& req, const std::string& group_id) {
        return EventController::getGroupEvents(req, group_id);
    });

    CROW_ROUTE(app, "/groups/<string>/calendar").methods("GET"_method)
    ([](const crow::request& req, const std::string& group_id) {
        return EventController::getGroupCalendar(req, group_id);
    });

    CROW_ROUTE(app, "/events/<string>/finalize").methods("POST"_method)
    ([](const crow::request& req, const std::string& event_id) {
        return EventController::finalizeEvent(req, event_id);
    });

    // Static file routes
    CROW_ROUTE(app, "/")
    ([]() {
        return serveStaticFile("index.html");
    });

    CROW_ROUTE(app, "/dashboard")
    ([]() {
        return serveStaticFile("dashboard.html");
    });

    CROW_ROUTE(app, "/<string>")
    ([](const std::string& filename) {
        std::string allowedExtensions[] = {".html", ".css", ".js", ".svg", ".png", ".jpg", ".jpeg", ".json", ".ico"};
        bool isAllowed = false;
        for (const auto& ext : allowedExtensions) {
            if (filename.size() >= ext.size() && 
                filename.substr(filename.size() - ext.size()) == ext) {
                isAllowed = true;
                break;
            }
        }
        
        if (!isAllowed) {
            crow::response res(404);
            res.body = "File not found";
            return res;
        }
        
        return serveStaticFile(filename);
    });

    int port = 8080;
    if (const char* port_env = std::getenv("PORT")) {
        port = std::stoi(port_env);
    }

    std::cout << "BroCalendar API Server starting on port " << port << std::endl;
    std::cout << "Database: " << (db.isConnected() ? "Connected" : "Disconnected") << std::endl;

    app.port(port).multithreaded().run();

    db.close();
    return 0;
}

