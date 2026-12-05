//
// Created by fang on 2024/12/21.
//

#include <borealis/core/application.hpp>
#include <borealis/core/thread.hpp>
#include <borealis/views/dialog.hpp>

#include "activity/user_space_activity.hpp"
#include "bilibili.h"
#include "bilibili/result/inbox_result.h"
#include "bilibili/result/mine_result.h"
#include "bilibili/result/video_detail_result.h"
#include "utils/activity_helper.hpp"
#include "utils/config_helper.hpp"
#include "utils/dialog_helper.hpp"
#include "utils/image_helper.hpp"
#include "utils/number_helper.hpp"
#include "view/svg_image.hpp"
#include "view/video_card.hpp"

using namespace brls::literals;

class DataSourceUserSpaceVideoList : public RecyclingGridDataSource {
public:
    DataSourceUserSpaceVideoList(
        bilibili::UserUploadedVideoListResult result, uint64_t mid)
        : list(std::move(result)), userMid(mid) {}

    RecyclingGridItem* cellForRow(
        RecyclingGrid* recycler, size_t index) override {
        auto* item = static_cast<RecyclingGridItemRelatedVideoCard*>(
            recycler->dequeueReusableCell("Cell"));
        auto& r = list[index];
        item->setCard(
            r.pic + ImageHelper::h_ext, r.title,
            r.author + " · " + wiliwili::sec2TimeDate(r.created),
            r.play == -1 ? "-" : wiliwili::num2w(r.play),
            wiliwili::num2w(r.video_review), r.length);
        item->setCharging(r.is_charging_arc);
        return item;
    }

    size_t getItemCount() override { return list.size(); }

    void onItemSelected(RecyclingGrid*, size_t index) override {
        Intent::openBV(list[index].bvid);
    }

    void appendData(const bilibili::UserUploadedVideoListResult& data) {
        list.insert(list.end(), data.begin(), data.end());
    }

    void clearData() override { list.clear(); }

private:
    bilibili::UserUploadedVideoListResult list;
    uint64_t userMid;
};

UserSpaceActivity::UserSpaceActivity(uint64_t mid) : user_mid(mid) {}

UserSpaceActivity::~UserSpaceActivity() { *aliveToken = false; }

void UserSpaceActivity::onContentAvailable() {
    brls::Logger::debug(
        "UserSpaceActivity::onContentAvailable mid: {}", user_mid);

    recyclingGrid->estimatedRowHeight = 200;
    recyclingGrid->registerCell(
        "Cell", []() { return RecyclingGridItemRelatedVideoCard::create(); });
    recyclingGrid->onNextPage([this]() { requestUploads(false); });
    // 从关注列表等弹窗/列表进入时显式接管焦点，避免高亮框停留在上一页
    brls::Application::giveFocus(this->recyclingGrid);

    btnFollowBox->registerClickAction([this](brls::View*) {
        if (!DialogHelper::checkLogin()) return true;
        if (followRequestInFlight) return true;

        const bool target = !isFollowing;
        auto changeFollow = [this](bool follow) {
            followRequestInFlight = true;
            isFollowing = follow;
            updateFollowButton();
            auto alive = aliveToken;
            BILI::follow_up(
                ProgramConfig::instance().getCSRF(),
                std::to_string(user_mid), follow,
                [this, alive, follow]() {
                    brls::sync([this, alive, follow]() {
                        if (!*alive) return;
                        followRequestInFlight = false;
                        isFollowing = follow;
                        updateFollowButton();
                    });
                },
                [this, alive](BILI_ERR) {
                    brls::sync([this, alive, error]() {
                        if (!*alive) return;
                        followRequestInFlight = false;
                        isFollowing = !isFollowing;
                        updateFollowButton();
                        brls::Application::notify(error);
                    });
                });
        };

        if (!target) {
            auto* dialog =
                new brls::Dialog("wiliwili/player/not_follow"_i18n);
            dialog->addButton("hints/cancel"_i18n, []() {});
            dialog->addButton(
                "hints/ok"_i18n, [changeFollow]() { changeFollow(false); });
            dialog->open();
        } else {
            changeFollow(true);
        }
        return true;
    });

    updateFollowButton();
    requestUserInfo();
    requestUploads(true);
}

void UserSpaceActivity::requestUserInfo() {
    const auto mid = std::to_string(user_mid);
    auto alive = aliveToken;

    BILI::get_user_cards(
        {mid},
        [this, alive](const bilibili::UserCardListResult& users) {
            brls::sync([this, alive, users]() {
                if (!*alive || users.empty()) return;
                const auto& user = users.front();
                ImageHelper::with(userAvatar)
                    ->load(user.face + ImageHelper::face_ext);
                userName->setText(user.name);
                userSign->setText("wiliwili/user_space/no_sign"_i18n);
            });
        },
        [alive](BILI_ERR) {
            brls::Logger::error("UserSpace user card: {}", error);
        });

    BILI::get_user_relation(
        mid,
        [this, alive](const bilibili::UserRelationStat& stat) {
            brls::sync([this, alive, stat]() {
                if (!*alive) return;
                userFollowing->setText(wiliwili::num2w(stat.following));
                userFollower->setText(wiliwili::num2w(stat.follower));
            });
        },
        [alive](BILI_ERR) {
            brls::Logger::error("UserSpace relation stat: {}", error);
        });

    // This endpoint fails for logged-out users. The profile remains usable.
    BILI::get_user_relation_detail(
        mid,
        [this, alive](const bilibili::UserRelationDetail& relation) {
            brls::sync([this, alive, relation]() {
                if (!*alive) return;
                isFollowing = relation.attribute == 2 ||
                              relation.attribute == 6;
                updateFollowButton();
            });
        },
        [alive](BILI_ERR) {
            brls::Logger::debug(
                "UserSpace relation detail unavailable: {}", error);
        });
}

void UserSpaceActivity::requestUploads(bool reset) {
    if (uploadLoading || (!reset && !hasMoreUploads)) return;
    if (reset) {
        uploadPage = 1;
        hasMoreUploads = true;
    }

    uploadLoading = true;
    const unsigned int page = uploadPage;
    auto alive = aliveToken;
    BILI::get_user_videos(
        user_mid, page, 20,
        [this, alive, page](
            const bilibili::UserUploadedVideoResultWrapper& result) {
            brls::sync([this, alive, page, result]() {
                if (!*alive) return;
                uploadLoading = false;
                auto* source = dynamic_cast<DataSourceUserSpaceVideoList*>(
                    recyclingGrid->getDataSource());
                if (source && page > 1) {
                    source->appendData(result.list);
                    recyclingGrid->notifyDataChanged();
                } else {
                    recyclingGrid->setDataSource(
                        new DataSourceUserSpaceVideoList(
                            result.list, user_mid));
                }
                const uint64_t shown =
                    static_cast<uint64_t>(result.page.pn) * result.page.ps;
                hasMoreUploads = shown < result.page.count;
                uploadPage = result.page.pn + 1;
            });
        },
        [this, alive](BILI_ERR) {
            brls::sync([this, alive, error]() {
                if (!*alive) return;
                uploadLoading = false;
                recyclingGrid->setError(error);
            });
        });
}

void UserSpaceActivity::updateFollowButton() {
    auto theme = brls::Application::getTheme();
    if (isFollowing) {
        btnFollowBox->setBackgroundColor(theme.getColor("color/grey_1"));
        btnFollowLabel->setText(
            "wiliwili/user_space/following"_i18n);
        btnFollowLabel->setTextColor(theme.getColor("brls/text"));
        btnFollowIcon->setImageFromSVGRes(
            "svg/bpx-svg-sprite-sort.svg");
    } else {
        btnFollowBox->setBackgroundColor(theme.getColor("color/bilibili"));
        btnFollowLabel->setText("wiliwili/user_space/follow"_i18n);
        btnFollowLabel->setTextColor(theme.getColor("color/white"));
        btnFollowIcon->setImageFromSVGRes(
            "svg/bpx-svg-sprite-add.svg");
    }
}

brls::View* UserSpaceActivity::createContentView() {
    return brls::View::createFromXMLResource(
        "xml/activity/user_space_activity.xml");
}
