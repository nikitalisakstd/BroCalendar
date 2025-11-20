#ifndef MESSAGE_H
#define MESSAGE_H

#include <string>
#include <nlohmann/json.hpp>

struct Message {
    std::string id;
    std::string group_id;
    std::string sender_id;
    std::string sender_username;
    std::string content;
    std::string created_at;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["group_id"] = group_id;
        j["sender_id"] = sender_id;
        j["sender_username"] = sender_username;
        j["content"] = content;
        j["created_at"] = created_at;
        return j;
    }

    static Message fromJson(const nlohmann::json& j) {
        Message message;
        if (j.contains("group_id")) message.group_id = j["group_id"];
        if (j.contains("content")) message.content = j["content"];
        return message;
    }
};

#endif // MESSAGE_H



