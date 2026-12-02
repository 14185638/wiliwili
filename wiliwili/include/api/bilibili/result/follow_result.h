#pragma once

#include <nlohmann/json.hpp>
#include <vector>

namespace bilibili {

class FollowedUserResult {
public:
    uint64_t mid = 0;
    std::string uname;
    std::string face;
    std::string sign;
};

inline void from_json(
    const nlohmann::json& j, FollowedUserResult& value) {
    if (j.contains("mid")) {
        if (j.at("mid").is_number_unsigned() ||
            j.at("mid").is_number_integer()) {
            value.mid = j.at("mid").get<uint64_t>();
        } else if (j.at("mid").is_string()) {
            const auto mid = j.at("mid").get<std::string>();
            if (!mid.empty()) value.mid = std::stoull(mid);
        }
    }
    if (j.contains("uname")) value.uname = j.at("uname");
    if (j.contains("face")) value.face = j.at("face");
    if (j.contains("sign")) value.sign = j.at("sign");
}

class FollowedUserListResult {
public:
    int total = 0;
    std::vector<FollowedUserResult> list;
};

inline void from_json(
    const nlohmann::json& j, FollowedUserListResult& value) {
    if (j.contains("total")) value.total = j.at("total");
    if (j.contains("list")) value.list = j.at("list");
}

class FollowedLiveUserResult {
public:
    uint64_t uid = 0;
    uint64_t roomid = 0;
    int live_status = 0;
    std::string uname;
    std::string title;
    std::string area_name;
    std::string text_small;
    std::string room_cover;
    std::string face;
};

inline void from_json(
    const nlohmann::json& j, FollowedLiveUserResult& value) {
    if (j.contains("uid")) {
        if (j.at("uid").is_string())
            value.uid = std::stoull(j.at("uid").get<std::string>());
        else
            value.uid = j.at("uid").get<uint64_t>();
    }
    if (j.contains("roomid")) value.roomid = j.at("roomid").get<uint64_t>();
    if (j.contains("live_status")) value.live_status = j.at("live_status");
    if (j.contains("uname")) value.uname = j.at("uname");
    if (j.contains("title")) value.title = j.at("title");
    if (j.contains("area_name")) value.area_name = j.at("area_name");
    if (j.contains("text_small")) value.text_small = j.at("text_small");
    if (j.contains("room_cover")) value.room_cover = j.at("room_cover");
    if (j.contains("face")) value.face = j.at("face");
}

class FollowedLiveListResult {
public:
    int count = 0;
    int live_count = 0;
    int page_size = 0;
    int total_page = 0;
    std::vector<FollowedLiveUserResult> list;
};

inline void from_json(
    const nlohmann::json& j, FollowedLiveListResult& value) {
    if (j.contains("count")) value.count = j.at("count");
    if (j.contains("live_count")) value.live_count = j.at("live_count");
    if (j.contains("pageSize")) value.page_size = j.at("pageSize");
    if (j.contains("totalPage")) value.total_page = j.at("totalPage");
    if (j.contains("list")) {
        for (const auto& item : j.at("list")) {
            auto user = item.get<FollowedLiveUserResult>();
            if (user.live_status == 1 && user.roomid > 0)
                value.list.push_back(std::move(user));
        }
    }
}

}  // namespace bilibili
