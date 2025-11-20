#ifndef GROUP_H
#define GROUP_H

#include <string>
#include <nlohmann/json.hpp>

struct Group {
    std::string id;
    std::string name;
    std::string description;
    std::string created_at;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["name"] = name;
        j["description"] = description;
        j["created_at"] = created_at;
        return j;
    }

    static Group fromJson(const nlohmann::json& j) {
        Group group;
        if (j.contains("name")) group.name = j["name"];
        if (j.contains("description")) group.description = j["description"];
        return group;
    }
};

struct GroupMember {
    std::string group_id;
    std::string user_id;
    std::string role;
    std::string joined_at;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["group_id"] = group_id;
        j["user_id"] = user_id;
        j["role"] = role;
        j["joined_at"] = joined_at;
        return j;
    }
};

#endif // GROUP_H



