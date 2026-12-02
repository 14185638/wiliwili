#pragma once

#include <memory>
#include <vector>

#include <borealis/core/activity.hpp>
#include <borealis/core/bind.hpp>

#include "bilibili/result/follow_result.h"

class RecyclingGrid;

class FollowedListActivity : public brls::Activity {
public:
    CONTENT_FROM_XML_RES("activity/followed_list_activity.xml");

    explicit FollowedListActivity(uint64_t mid);
    ~FollowedListActivity() override;

    void onContentAvailable() override;

private:
    uint64_t userMid;
    int page = 1;
    int total = 0;
    bool loading = false;
    bool hasMore = true;
    int livePage = 1;
    bool liveLoading = false;
    int liveTotalPages = 1;
    std::vector<bilibili::FollowedLiveUserResult> liveUsers;
    uint64_t generation = 0;
    std::shared_ptr<bool> alive = std::make_shared<bool>(true);

    BRLS_BIND(RecyclingGrid, recyclingGrid, "followed/list");

    void requestPage(bool reset);
    void requestLivePage(bool reset);
};
