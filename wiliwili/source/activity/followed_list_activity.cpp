#include <algorithm>

#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>

#include "activity/followed_list_activity.hpp"
#include "bilibili.h"
#include "bilibili/result/follow_result.h"
#include "utils/activity_helper.hpp"
#include "utils/image_helper.hpp"
#include "view/recycling_grid.hpp"

using namespace brls::literals;

class FollowedUserCell : public RecyclingGridItem {
public:
    FollowedUserCell() { this->inflateFromXMLRes("xml/views/follow_user.xml"); }

    void setUser(const bilibili::FollowedUserResult& user) {
        auto theme = brls::Application::getTheme();
        name->setTextColor(theme.getColor("brls/text"));
        if (user.face.empty()) {
            avatar->setImageFromRes("pictures/default_avatar.png");
        } else {
            ImageHelper::with(avatar)->load(user.face + ImageHelper::face_ext);
        }
        name->setText(user.uname);
        sign->setText(user.sign.empty()
                          ? "wiliwili/user_space/no_sign"_i18n
                          : user.sign);
    }

    void setLive(const bilibili::FollowedLiveUserResult& user) {
        auto theme = brls::Application::getTheme();
        name->setTextColor(theme.getColor("color/tip/red"));
        const std::string image =
            user.room_cover.empty() ? user.face : user.room_cover;
        if (image.empty()) {
            avatar->setImageFromRes("pictures/default_avatar.png");
        } else {
            ImageHelper::with(avatar)->load(image);
        }
        name->setText(user.uname);
        sign->setText(
            user.title.empty()
                ? "wiliwili/followed/live_now"_i18n
                : fmt::format("{} · {}",
                              "wiliwili/followed/live_now"_i18n,
                              user.title));
    }

    void prepareForReuse() override {}
    void cacheForReuse() override { ImageHelper::clear(avatar); }

    static RecyclingGridItem* create() { return new FollowedUserCell(); }

private:
    BRLS_BIND(brls::Image, avatar, "follow/user/avatar");
    BRLS_BIND(brls::Label, name, "follow/user/name");
    BRLS_BIND(brls::Label, sign, "follow/user/sign");
};

class DataSourceFollowedUsers : public RecyclingGridDataSource {
public:
    explicit DataSourceFollowedUsers(
        bilibili::FollowedUserListResult result,
        std::vector<bilibili::FollowedLiveUserResult> liveUsers)
        : list(std::move(result.list)),
          liveUsers(std::move(liveUsers)) {
        rebuildRows();
    }

    RecyclingGridItem* cellForRow(
        RecyclingGrid* recycler, size_t index) override {
        if (index >= rows.size()) return nullptr;
        auto* cell = static_cast<FollowedUserCell*>(
            recycler->dequeueReusableCell("Cell"));
        const auto& row = rows[index];
        if (row.live)
            cell->setLive(liveUsers[row.index]);
        else
            cell->setUser(list[row.index]);
        return cell;
    }

    size_t getItemCount() override { return rows.size(); }

    void onItemSelected(RecyclingGrid*, size_t index) override {
        if (index >= rows.size()) return;
        const auto& row = rows[index];
        if (row.live) {
            const auto& live = liveUsers[row.index];
            brls::sync([live]() {
                Intent::openLive(
                    static_cast<int>(live.roomid), live.title,
                    live.text_small);
            });
        } else {
            const uint64_t mid = list[row.index].mid;
            brls::sync([mid]() { Intent::openUserSpace(mid); });
        }
    }

    void appendData(
        const std::vector<bilibili::FollowedUserResult>& data) {
        list.insert(list.end(), data.begin(), data.end());
        rebuildRows();
    }

    void setLiveUsers(
        std::vector<bilibili::FollowedLiveUserResult> data) {
        liveUsers = std::move(data);
        rebuildRows();
    }

    void clearData() override {
        list.clear();
        liveUsers.clear();
        rows.clear();
    }

private:
    struct Row {
        bool live;
        size_t index;
    };

    void rebuildRows() {
        rows.clear();
        rows.reserve(liveUsers.size() + list.size());
        for (size_t i = 0; i < liveUsers.size(); ++i)
            rows.push_back({true, i});
        for (size_t i = 0; i < list.size(); ++i)
            rows.push_back({false, i});
    }

    std::vector<bilibili::FollowedUserResult> list;
    std::vector<bilibili::FollowedLiveUserResult> liveUsers;
    std::vector<Row> rows;
};

FollowedListActivity::FollowedListActivity(uint64_t mid)
    : userMid(mid) {}

FollowedListActivity::~FollowedListActivity() { *alive = false; }

void FollowedListActivity::onContentAvailable() {
    recyclingGrid->registerCell(
        "Cell", []() { return FollowedUserCell::create(); });
    recyclingGrid->onNextPage([this]() { requestPage(false); });
    recyclingGrid->setRefreshAction([this]() { requestPage(true); });
    // 该页面多从弹窗菜单里进入，旧焦点会残留在上一个页面的 View 上，
    // 导致首次进入时高亮框位置错误，这里显式接管焦点。
    brls::Application::giveFocus(this->recyclingGrid);
    requestPage(true);
}

void FollowedListActivity::requestPage(bool reset) {
    if (userMid == 0 || loading) return;
    if (!reset && !hasMore) return;
    if (reset) {
        page = 1;
        total = 0;
        hasMore = true;
        liveUsers.clear();
        liveLoading = false;
        ++generation;
        recyclingGrid->showSkeleton();
        requestLivePage(true);
    }

    loading = true;
    const int requestPage = page;
    const uint64_t requestGeneration = generation;
    auto token = alive;
    BILI::get_user_followings(
        userMid, requestPage, 50,
        [this, token, requestPage, requestGeneration](
            const bilibili::FollowedUserListResult& result) {
            brls::sync([this, token, requestPage, requestGeneration,
                        result]() {
                if (!*token || generation != requestGeneration) return;
                loading = false;
                total = result.total;
                auto* source = dynamic_cast<DataSourceFollowedUsers*>(
                    recyclingGrid->getDataSource());
                if (source && requestPage > 1) {
                    source->appendData(result.list);
                    recyclingGrid->notifyDataChanged();
                } else {
                    recyclingGrid->setDataSource(
                        new DataSourceFollowedUsers(result, liveUsers));
                    // 数据到位后再确认一次焦点仍在本页面内，防止被上一页抢走
                    auto* focus = brls::Application::getCurrentFocus();
                    if (!focus || focus->getParentActivity() != this)
                        brls::Application::giveFocus(recyclingGrid);
                }
                const int itemCount = static_cast<int>(result.list.size());
                const int shown = (requestPage - 1) * 50 + itemCount;
                hasMore = itemCount > 0 &&
                          (total <= 0 || shown < total);
                page = requestPage + 1;
            });
        },
        [this, token, requestGeneration](BILI_ERR) {
            brls::sync([this, token, requestGeneration, error]() {
                if (!*token || generation != requestGeneration) return;
                loading = false;
                recyclingGrid->setError(error);
            });
        });
}

void FollowedListActivity::requestLivePage(bool reset) {
    if (userMid == 0 || liveLoading) return;
    if (reset) {
        livePage = 1;
        liveTotalPages = 1;
    }

    liveLoading = true;
    const int requestPage = livePage;
    const uint64_t requestGeneration = generation;
    auto token = alive;
    BILI::get_live_followings(
        requestPage, 20,
        [this, token, requestPage, requestGeneration](
            const bilibili::FollowedLiveListResult& result) {
            brls::sync([this, token, requestPage, requestGeneration,
                        result]() {
                if (!*token || generation != requestGeneration) return;
                liveLoading = false;
                liveUsers.insert(
                    liveUsers.end(), result.list.begin(), result.list.end());
                liveTotalPages = std::max(result.total_page, requestPage);
                livePage = requestPage + 1;

                auto* source = dynamic_cast<DataSourceFollowedUsers*>(
                    recyclingGrid->getDataSource());
                if (source) {
                    source->setLiveUsers(liveUsers);
                    recyclingGrid->notifyDataChanged();
                }
                if (requestPage < liveTotalPages)
                    requestLivePage(false);
            });
        },
        [this, token, requestGeneration](BILI_ERR) {
            brls::sync([this, token, requestGeneration, error]() {
                if (!*token || generation != requestGeneration) return;
                liveLoading = false;
                brls::Logger::debug(
                    "Followed live list unavailable: {}", error);
            });
        });
}
