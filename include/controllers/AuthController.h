#ifndef AUTH_CONTROLLER_H
#define AUTH_CONTROLLER_H

#include <crow.h>
#include <pqxx/pqxx>
#include "models/User.h"
#include "database/DatabaseManager.h"

class AuthController {
public:
    static crow::response registerUser(const crow::request& req);
    static crow::response login(const crow::request& req);
};

#endif // AUTH_CONTROLLER_H



