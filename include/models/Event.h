#ifndef EVENT_H
#define EVENT_H

#include <string>
#include <nlohmann/json.hpp>

struct Event {
    std::string id;
    std::string creator_id;
    std::string title;
    std::string start_time;
    std::string end_time;
    std::string description;
    bool is_group_proposal;
    bool is_confirmed;
    std::string group_id;
    std::string created_at;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["id"] = id;
        j["creator_id"] = creator_id;
        j["title"] = title;
        j["start_time"] = start_time;
        j["end_time"] = end_time;
        j["description"] = description;
        j["is_group_proposal"] = is_group_proposal;
        j["is_confirmed"] = is_confirmed;
        if (!group_id.empty()) {
            j["group_id"] = group_id;
        }
        j["created_at"] = created_at;
        return j;
    }

    static Event fromJson(const nlohmann::json& j) {
        Event event;
        if (j.contains("title")) event.title = j["title"];
        if (j.contains("start_time")) event.start_time = j["start_time"];
        if (j.contains("end_time")) event.end_time = j["end_time"];
        if (j.contains("description")) event.description = j["description"];
        if (j.contains("is_group_proposal")) event.is_group_proposal = j["is_group_proposal"];
        if (j.contains("group_id")) event.group_id = j["group_id"];
        return event;
    }
};

struct EventVote {
    std::string event_id;
    std::string user_id;
    std::string vote_status;

    nlohmann::json toJson() const {
        nlohmann::json j;
        j["event_id"] = event_id;
        j["user_id"] = user_id;
        j["vote_status"] = vote_status;
        return j;
    }

    static EventVote fromJson(const nlohmann::json& j) {
        EventVote vote;
        if (j.contains("event_id")) vote.event_id = j["event_id"];
        if (j.contains("vote_status")) vote.vote_status = j["vote_status"];
        return vote;
    }
};

#endif // EVENT_H


