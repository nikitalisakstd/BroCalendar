#ifndef CHAT_CONTROLLER_H
#define CHAT_CONTROLLER_H

#include <crow.h>
#include <pqxx/pqxx>
#include "models/Message.h"
#include "database/DatabaseManager.h"

class ChatController {
public:
    static crow::response sendMessage(const crow::request& req, const std::string& group_id);
    static crow::response getMessages(const crow::request& req, const std::string& group_id);
};

#endif // CHAT_CONTROLLER_H



