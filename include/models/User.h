#ifndef USER_H
#define USER_H

#include <string>
#include <nlohmann/json.hpp>

struct User {
    std::string id;
    std::string username;
    std::string email;
    std::string password_hash;
    std::string created_at;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["username"] = username;
        j["email"] = email;
        j["created_at"] = created_at;
        return j;
    }

    static User fromJson(const nlohmann::json& j) {
        User user;
        if (j.contains("username")) user.username = j["username"];
        if (j.contains("email")) user.email = j["email"];
        if (j.contains("password")) user.password_hash = j["password"];
        return user;
    }
};

#endif // USER_H



