#include "controllers/EventController.h"
#include <nlohmann/json.hpp>
#include <iostream>

/**
 * Creates a new event
 * Supports two modes:
 * 1. Group proposal (is_group_proposal=true): Event for voting, requires group membership
 * 2. Direct event (is_group_proposal=false): Personal event, automatically confirmed
 * 
 * Admins can create confirmed events directly (is_confirmed=true) for their groups
 * Regular users can only create proposals (is_confirmed=false) that require voting
 * 
 * @param req HTTP request containing event data in JSON body
 * @return JSON response with created event or error message
 */
crow::response EventController::createEvent(const crow::request& req) {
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
        std::string title = body.value("title", "");
        std::string start_time = body.value("start_time", "");
        std::string end_time = body.value("end_time", "");
        bool is_group_proposal = body.value("is_group_proposal", false);
        std::string group_id = body.value("group_id", "");

        if (title.empty() || start_time.empty() || end_time.empty()) {
            nlohmann::json error;
            error["error"] = "Title, start_time, and end_time are required";
            return crow::response(400, error.dump());
        }

        if (is_group_proposal && group_id.empty()) {
            nlohmann::json error;
            error["error"] = "group_id is required for group proposals";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        // Verify user exists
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

        std::string description = body.value("description", "");
        bool is_confirmed = body.value("is_confirmed", false);

        // For group proposals, verify membership and admin rights
        if (is_group_proposal) {
            pqxx::result group_result = txn.exec_params(
                "SELECT role FROM group_members "
                "WHERE group_id = $1 AND user_id = $2",
                group_id, user_id
            );
            
            if (group_result.empty()) {
                txn.abort();
                nlohmann::json error;
                error["error"] = "You are not a member of this group";
                return crow::response(403, error.dump());
            }

            // Only admins can create confirmed events directly (bypass voting)
            if (is_confirmed) {
                std::string role = group_result[0]["role"].as<std::string>();
                if (role != "admin") {
                    txn.abort();
                    nlohmann::json error;
                    error["error"] = "Only admins can create confirmed events directly";
                    return crow::response(403, error.dump());
                }
            }
        }

        pqxx::result event_result;
        if (is_group_proposal) {
            event_result = txn.exec_params(
                "INSERT INTO events (creator_id, title, start_time, end_time, "
                "description, is_group_proposal, is_confirmed, group_id) "
                "VALUES ($1, $2, $3, $4, $5, TRUE, $6, $7) "
                "RETURNING id, creator_id, title, start_time, end_time, "
                "description, is_group_proposal, is_confirmed, group_id, created_at",
                user_id, title, start_time, end_time, description, is_confirmed, group_id
            );
        } else {
            event_result = txn.exec_params(
                "INSERT INTO events (creator_id, title, start_time, end_time, "
                "description, is_group_proposal, is_confirmed) "
                "VALUES ($1, $2, $3, $4, $5, FALSE, TRUE) "
                "RETURNING id, creator_id, title, start_time, end_time, "
                "description, is_group_proposal, is_confirmed, group_id, created_at",
                user_id, title, start_time, end_time, description
            );
        }
        
        txn.commit();

        if (event_result.empty()) {
            nlohmann::json error;
            error["error"] = "Failed to create event";
            return crow::response(500, error.dump());
        }

        Event event;
        event.id = event_result[0]["id"].as<std::string>();
        event.creator_id = event_result[0]["creator_id"].as<std::string>();
        event.title = event_result[0]["title"].as<std::string>();
        event.start_time = event_result[0]["start_time"].as<std::string>();
        event.end_time = event_result[0]["end_time"].as<std::string>();
        event.description = event_result[0]["description"].as<std::string>();
        event.is_group_proposal = event_result[0]["is_group_proposal"].as<bool>();
        event.is_confirmed = event_result[0]["is_confirmed"].as<bool>();
        
        if (!event_result[0]["group_id"].is_null()) {
            event.group_id = event_result[0]["group_id"].as<std::string>();
        }
        
        event.created_at = event_result[0]["created_at"].as<std::string>();

        nlohmann::json response = event.toJson();
        return crow::response(201, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Create event error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response EventController::voteOnEvent(const crow::request& req) {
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
        std::string event_id = body.value("event_id", "");
        std::string vote_status = body.value("vote_status", "");

        if (event_id.empty() || vote_status.empty()) {
            nlohmann::json error;
            error["error"] = "event_id and vote_status are required";
            return crow::response(400, error.dump());
        }

        if (vote_status != "yes" && vote_status != "no" && vote_status != "maybe") {
            nlohmann::json error;
            error["error"] = "vote_status must be 'yes', 'no', or 'maybe'";
            return crow::response(400, error.dump());
        }

        auto conn = db.getConnection();
        pqxx::work txn(*conn);

        pqxx::result event_result = txn.exec_params(
            "SELECT id, is_group_proposal, group_id FROM events WHERE id = $1",
            event_id
        );
        
        if (event_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Event not found";
            return crow::response(404, error.dump());
        }

        bool is_proposal = event_result[0]["is_group_proposal"].as<bool>();
        if (!is_proposal) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Voting is only allowed on group proposals";
            return crow::response(400, error.dump());
        }

        if (!event_result[0]["group_id"].is_null()) {
            std::string group_id = event_result[0]["group_id"].as<std::string>();
            
            pqxx::result group_result = txn.exec_params(
                "SELECT user_id FROM group_members "
                "WHERE group_id = $1 AND user_id = $2",
                group_id, user_id
            );
            
            if (group_result.empty()) {
                txn.abort();
                nlohmann::json error;
                error["error"] = "You are not a member of this group";
                return crow::response(403, error.dump());
            }
        }

        pqxx::result vote_result = txn.exec_params(
            "INSERT INTO event_votes (event_id, user_id, vote_status) "
            "VALUES ($1, $2, $3) "
            "ON CONFLICT (event_id, user_id) "
            "DO UPDATE SET vote_status = EXCLUDED.vote_status, "
            "created_at = CURRENT_TIMESTAMP "
            "RETURNING event_id, user_id, vote_status",
            event_id, user_id, vote_status
        );
        
        txn.commit();

        if (vote_result.empty()) {
            nlohmann::json error;
            error["error"] = "Failed to record vote";
            return crow::response(500, error.dump());
        }

        nlohmann::json response;
        response["message"] = "Vote recorded successfully";
        response["event_id"] = event_id;
        response["vote_status"] = vote_status;
        return crow::response(200, response.dump());

    } catch (const nlohmann::json::parse_error& e) {
        nlohmann::json error;
        error["error"] = "Invalid JSON in request body";
        return crow::response(400, error.dump());
    } catch (const std::exception& e) {
        std::cerr << "Vote on event error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response EventController::getGroupEvents(const crow::request& req, const std::string& group_id) {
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

        pqxx::result events_result = txn.exec_params(
            "SELECT e.id, e.creator_id, e.title, e.start_time, e.end_time, "
            "e.description, e.is_group_proposal, e.is_confirmed, e.group_id, e.created_at "
            "FROM events e "
            "WHERE e.group_id = $1 AND e.is_group_proposal = TRUE AND e.is_confirmed = FALSE "
            "ORDER BY e.created_at DESC",
            group_id
        );

        nlohmann::json events = nlohmann::json::array();
        for (const auto& row : events_result) {
            Event event;
            event.id = row["id"].as<std::string>();
            event.creator_id = row["creator_id"].as<std::string>();
            event.title = row["title"].as<std::string>();
            event.start_time = row["start_time"].as<std::string>();
            event.end_time = row["end_time"].as<std::string>();
            event.description = row["description"].as<std::string>();
            event.is_group_proposal = row["is_group_proposal"].as<bool>();
            event.is_confirmed = row["is_confirmed"].as<bool>();
            event.group_id = row["group_id"].as<std::string>();
            event.created_at = row["created_at"].as<std::string>();

            nlohmann::json eventJson = event.toJson();

            pqxx::result votes_result = txn.exec_params(
                "SELECT vote_status, COUNT(*) as count "
                "FROM event_votes "
                "WHERE event_id = $1 "
                "GROUP BY vote_status",
                event.id
            );

            nlohmann::json voteCounts;
            voteCounts["yes"] = 0;
            voteCounts["no"] = 0;
            voteCounts["maybe"] = 0;

            for (const auto& vote_row : votes_result) {
                std::string status = vote_row["vote_status"].as<std::string>();
                int count = vote_row["count"].as<int>();
                voteCounts[status] = count;
            }

            pqxx::result user_vote = txn.exec_params(
                "SELECT vote_status FROM event_votes "
                "WHERE event_id = $1 AND user_id = $2",
                event.id, user_id
            );

            if (!user_vote.empty()) {
                eventJson["user_vote"] = user_vote[0]["vote_status"].as<std::string>();
            } else {
                eventJson["user_vote"] = nullptr;
            }

            eventJson["vote_counts"] = voteCounts;
            events.push_back(eventJson);
        }
        
        txn.commit();

        nlohmann::json response;
        response["events"] = events;
        return crow::response(200, response.dump());

    } catch (const std::exception& e) {
        std::cerr << "Get group events error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response EventController::finalizeEvent(const crow::request& req, const std::string& event_id) {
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

        // Get event and check if it's a proposal
        pqxx::result event_result = txn.exec_params(
            "SELECT e.id, e.group_id, e.is_group_proposal, e.is_confirmed "
            "FROM events e "
            "WHERE e.id = $1",
            event_id
        );

        if (event_result.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Event not found";
            return crow::response(404, error.dump());
        }

        bool is_proposal = event_result[0]["is_group_proposal"].as<bool>();
        bool is_confirmed = event_result[0]["is_confirmed"].as<bool>();
        
        if (!is_proposal) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Only group proposals can be finalized";
            return crow::response(400, error.dump());
        }

        if (is_confirmed) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Event is already confirmed";
            return crow::response(400, error.dump());
        }

        std::string group_id = event_result[0]["group_id"].as<std::string>();

        // Check if user is admin
        pqxx::result admin_check = txn.exec_params(
            "SELECT role FROM group_members "
            "WHERE group_id = $1 AND user_id = $2 AND role = 'admin'",
            group_id, user_id
        );

        if (admin_check.empty()) {
            txn.abort();
            nlohmann::json error;
            error["error"] = "Only admins can finalize events";
            return crow::response(403, error.dump());
        }

        // Get vote counts
        pqxx::result votes_result = txn.exec_params(
            "SELECT vote_status, COUNT(*) as count "
            "FROM event_votes "
            "WHERE event_id = $1 "
            "GROUP BY vote_status",
            event_id
        );

        int yes_count = 0, no_count = 0, maybe_count = 0;
        for (const auto& row : votes_result) {
            std::string status = row["vote_status"].as<std::string>();
            int count = row["count"].as<int>();
            if (status == "yes") yes_count = count;
            else if (status == "no") no_count = count;
            else if (status == "maybe") maybe_count = count;
        }

        // Confirm the event (add to calendar)
        txn.exec_params(
            "UPDATE events SET is_confirmed = TRUE WHERE id = $1",
            event_id
        );

        txn.commit();

        nlohmann::json response;
        response["message"] = "Event finalized and added to calendar";
        response["event_id"] = event_id;
        response["vote_counts"] = {
            {"yes", yes_count},
            {"no", no_count},
            {"maybe", maybe_count}
        };
        return crow::response(200, response.dump());

    } catch (const std::exception& e) {
        std::cerr << "Finalize event error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}

crow::response EventController::getGroupCalendar(const crow::request& req, const std::string& group_id) {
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

        // Check if user is member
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

        // Get confirmed events (calendar events)
        pqxx::result events_result = txn.exec_params(
            "SELECT e.id, e.creator_id, e.title, e.start_time, e.end_time, "
            "e.description, e.is_group_proposal, e.is_confirmed, e.group_id, e.created_at "
            "FROM events e "
            "WHERE e.group_id = $1 AND e.is_confirmed = TRUE "
            "ORDER BY e.start_time ASC",
            group_id
        );

        nlohmann::json events = nlohmann::json::array();
        for (const auto& row : events_result) {
            Event event;
            event.id = row["id"].as<std::string>();
            event.creator_id = row["creator_id"].as<std::string>();
            event.title = row["title"].as<std::string>();
            event.start_time = row["start_time"].as<std::string>();
            event.end_time = row["end_time"].as<std::string>();
            event.description = row["description"].as<std::string>();
            event.is_group_proposal = row["is_group_proposal"].as<bool>();
            event.is_confirmed = row["is_confirmed"].as<bool>();
            event.group_id = row["group_id"].as<std::string>();
            event.created_at = row["created_at"].as<std::string>();

            nlohmann::json eventJson = event.toJson();
            events.push_back(eventJson);
        }
        
        txn.commit();

        nlohmann::json response;
        response["events"] = events;
        return crow::response(200, response.dump());

    } catch (const std::exception& e) {
        std::cerr << "Get group calendar error: " << e.what() << std::endl;
        nlohmann::json error;
        error["error"] = "Internal server error";
        return crow::response(500, error.dump());
    }
}


