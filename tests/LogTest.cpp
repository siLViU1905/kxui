#include <algorithm>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <kxui/kxui.h>

#include "Log.h"

class LogTest : public testing::Test
{
protected:
    void SetUp() override
    {
        kxui::set_log_handler([this](const kxui::LogMessage& message)
        {
            mMessages.emplace_back(message.level, std::string{message.text});
        });
        auto context{kxui::Context::create({.fontPath = KXUI_TEST_FONT})};
        ASSERT_TRUE(context) << context.error().message;
        mContext = std::move(*context);
        mContext->SetDisplay({400.f, 300.f}, 1.f);
        mContext->SetRoot(kxui::column().Child(kxui::button("Save")).Child(kxui::text_input()).Build());
        mContext->Update();
    }

    void TearDown() override
    {
        kxui::set_log_handler({});
        kxui::set_log_level(kxui::LogLevel::Info);
    }

    bool HasMessage(std::string_view text) const
    {
        return std::ranges::any_of(mMessages, [text](const auto& message) { return message.second.contains(text); });
    }

    std::vector<std::pair<kxui::LogLevel, std::string>> mMessages;
    std::unique_ptr<kxui::Context>                      mContext;
};

TEST_F(LogTest, OnlyLogsInDebugBuilds)
{
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Tab});
    mContext->PushEvent(kxui::KeyPressed{kxui::Key::Enter});
    mContext->Update();
    mContext->LogWidgets();

    EXPECT_EQ(HasMessage("Activated Button \"Save\""), kxui::details::kLogEnabled);
    EXPECT_EQ(HasMessage("\n    Button \"Save\" at 0,0"), kxui::details::kLogEnabled);
    EXPECT_EQ(HasMessage("[focused]"), kxui::details::kLogEnabled);
    EXPECT_EQ(mMessages.empty(), !kxui::details::kLogEnabled);
}

TEST_F(LogTest, LeavesOutLowerLevels)
{
    EXPECT_FALSE(HasMessage("Layout"));

    mMessages.clear();
    kxui::set_log_level(kxui::LogLevel::Warning);
    mContext->SetRoot(kxui::label("\U0010FFFD").Build());
    mContext->Update();
    EXPECT_EQ(HasMessage("U+10FFFD"), kxui::details::kLogEnabled);
    EXPECT_TRUE(std::ranges::all_of(mMessages, [](const auto& message) { return message.first == kxui::LogLevel::Warning; }));

    kxui::set_log_level(kxui::LogLevel::Debug);
    mContext->SetDisplay({500.f, 300.f}, 1.f);
    mContext->Update();
    EXPECT_EQ(HasMessage("Layout"), kxui::details::kLogEnabled);
}
