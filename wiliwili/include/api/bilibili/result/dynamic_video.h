//
// Created by fang on 2022/8/18.
//

#pragma once

#include "bilibili/util/json.hpp"
#include "user_result.h"
#include "home_result.h"
#include "dynamic_article.h"

namespace bilibili {

class DynamicVideoResult {
public:
    uint64_t aid = 0;
    std::string bvid;
    std::string pic;
    std::string title;
    int duration = 0;
    int pubdate  = 0;
    UserSimpleResult owner;
    VideoSimpleStateResult stat;
};
inline void to_json(nlohmann::json& nlohmann_json_j, const DynamicVideoResult& nlohmann_json_t) {
    NLOHMANN_JSON_EXPAND(NLOHMANN_JSON_PASTE(NLOHMANN_JSON_TO, aid, bvid, pic, title, duration, pubdate, stat));
}
inline void from_json(const nlohmann::json& nlohmann_json_j, DynamicVideoResult& nlohmann_json_t) {
    if (nlohmann_json_j.contains("owner")) {
        nlohmann_json_j.at("owner").get_to(nlohmann_json_t.owner);
    } else if (nlohmann_json_j.contains("author")) {
        nlohmann_json_j.at("author").get_to(nlohmann_json_t.owner);
    }
    if (nlohmann_json_j.at("duration").is_number()) {
        nlohmann_json_j.at("duration").get_to(nlohmann_json_t.duration);
    }
    if (nlohmann_json_j.at("pubdate").is_number()) {
        nlohmann_json_j.at("pubdate").get_to(nlohmann_json_t.pubdate);
    }
    NLOHMANN_JSON_EXPAND(NLOHMANN_JSON_PASTE(NLOHMANN_JSON_FROM, aid, bvid, pic, title, stat));
}

typedef std::vector<DynamicVideoResult> DynamicVideoListResult;
typedef std::vector<DynamicArticleResult> DynamicArticleListResult;

template <typename Item>
class DynamicListResultWrapper {
public:
    Item items;
    bool has_more{};
    std::string offset;
    std::string update_baseline;
    unsigned int update_num{};
    unsigned int page{};
};
template <typename Item>
inline void from_json(const nlohmann::json& nlohmann_json_j, DynamicListResultWrapper<Item>& nlohmann_json_t) {
    if (nlohmann_json_j.contains("items") && nlohmann_json_j.at("items").is_array()) {
        nlohmann_json_j.at("items").get_to(nlohmann_json_t.items);
    }
    NLOHMANN_JSON_EXPAND(NLOHMANN_JSON_PASTE(NLOHMANN_JSON_FROM, has_more, offset, update_baseline, update_num));
}

class DynamicUpResult {
public:
    bool has_update = false;
    std::string face;
    std::string uname;
    uint64_t mid = 0;
};
inline void from_json(const nlohmann::json& nlohmann_json_j, DynamicUpResult& nlohmann_json_t) {
    // portal / uplist 返回的字段可能缺省，这里宽松解析
    if (nlohmann_json_j.contains("has_update")) {
        const auto& v = nlohmann_json_j.at("has_update");
        if (v.is_boolean()) {
            nlohmann_json_t.has_update = v.get<bool>();
        } else if (v.is_number()) {
            nlohmann_json_t.has_update = v.get<int>() != 0;
        }
    }
    if (nlohmann_json_j.contains("face") && nlohmann_json_j.at("face").is_string()) {
        nlohmann_json_t.face = nlohmann_json_j.at("face").get<std::string>();
    }
    if (nlohmann_json_j.contains("uname") && nlohmann_json_j.at("uname").is_string()) {
        nlohmann_json_t.uname = nlohmann_json_j.at("uname").get<std::string>();
    }
    if (nlohmann_json_j.contains("mid")) {
        const auto& v = nlohmann_json_j.at("mid");
        if (v.is_number_unsigned()) {
            nlohmann_json_t.mid = v.get<uint64_t>();
        } else if (v.is_number_integer()) {
            nlohmann_json_t.mid = static_cast<uint64_t>(v.get<int64_t>());
        } else if (v.is_string()) {
            nlohmann_json_t.mid = std::strtoull(v.get<std::string>().c_str(), nullptr, 10);
        }
    }
}

typedef std::vector<DynamicUpResult> DynamicUpListResult;

class DynamicUpListResultWrapper {
public:
    DynamicUpListResult items;
};
inline void from_json(const nlohmann::json& nlohmann_json_j, DynamicUpListResultWrapper& nlohmann_json_t) {
    // 该接口的返回结构变动过多次，按以下顺序兼容：
    //   data.up_list.items[]   （portal / 新版 uplist）
    //   data.up_list[]         （另一种写法）
    //   data.items[]           （旧版）
    auto pickItems = [&nlohmann_json_t](const nlohmann::json& arr) {
        if (arr.is_array()) arr.get_to(nlohmann_json_t.items);
    };
    if (nlohmann_json_j.contains("up_list")) {
        const auto& up = nlohmann_json_j.at("up_list");
        if (up.is_object() && up.contains("items")) {
            pickItems(up.at("items"));
        } else {
            pickItems(up);
        }
    } else if (nlohmann_json_j.contains("items")) {
        pickItems(nlohmann_json_j.at("items"));
    }
}
};  // namespace bilibili