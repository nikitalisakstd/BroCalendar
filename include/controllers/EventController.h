#ifndef EVENT_CONTROLLER_H
#define EVENT_CONTROLLER_H

#include <crow.h>
#include <pqxx/pqxx>
#include "models/Event.h"
#include "database/DatabaseManager.h"

class EventController {
public:
    static crow::response createEvent(const crow::request& req);
    static crow::response voteOnEvent(const crow::request& req);
    static crow::response getGroupEvents(const crow::request& req, const std::string& group_id);
    static crow::response finalizeEvent(const crow::request& req, const std::string& event_id);
    static crow::response getGroupCalendar(const crow::request& req, const std::string& group_id);
};

#endif // EVENT_CONTROLLER_H


