#ifndef GROUP_CONTROLLER_H
#define GROUP_CONTROLLER_H

#include <crow.h>
#include <pqxx/pqxx>
#include "models/Group.h"
#include "database/DatabaseManager.h"

class GroupController {
public:
    static crow::response createGroup(const crow::request& req);
    static crow::response listGroups(const crow::request& req);
    static crow::response addMember(const crow::request& req, const std::string& group_id);
    static crow::response joinGroup(const crow::request& req);
    static crow::response requestJoin(const crow::request& req);
    static crow::response getRequests(const crow::request& req, const std::string& group_id);
    static crow::response handleRequest(const crow::request& req, const std::string& group_id, const std::string& request_id, const std::string& action);
};

#endif // GROUP_CONTROLLER_H

