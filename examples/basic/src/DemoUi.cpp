#include "DemoUi.h"

#include <algorithm>
#include <format>
#include <string_view>
#include <utility>
#include <vector>

namespace basic
{
    namespace details
    {
        constexpr kxui::Color kAccent{92, 140, 245};
        constexpr kxui::Color kMuted{128, 136, 156};
        constexpr kxui::Color kSuccess{58, 166, 104};
        constexpr kxui::Color kDanger{222, 88, 88};
        constexpr size_t      kMaxDynamicItems{7};

        struct PanelColors
        {
            kxui::Color shell;
            kxui::Color sidebar;
            kxui::Color page;
        };

        constexpr PanelColors kDarkPanels{{18, 19, 24}, {26, 28, 37}, {32, 35, 46}};
        constexpr PanelColors kLightPanels{{214, 218, 228}, {232, 235, 242}, {248, 249, 252}};

        kxui::Theme make_light_theme()
        {
            kxui::Theme theme;
            theme.text = {34, 38, 50};
            theme.button = {208, 214, 228};
            theme.buttonHovered = {190, 199, 220};
            theme.buttonPressed = {172, 182, 208};
            theme.focusRing = kAccent;
            return theme;
        }

        std::string_view to_string(kxui::Align align)
        {
            switch (align)
            {
                case kxui::Align::Start: return "Start";
                case kxui::Align::Center: return "Center";
                case kxui::Align::End: return "End";
                case kxui::Align::Stretch: return "Stretch";
            }
            return "Unknown";
        }

        std::string_view to_string(kxui::Justify justify)
        {
            switch (justify)
            {
                case kxui::Justify::Start: return "Start";
                case kxui::Justify::Center: return "Center";
                case kxui::Justify::End: return "End";
            }
            return "Unknown";
        }

        std::string describe_clicks(int count)
        {
            return std::format("Clicked {} {}", count, count == 1 ? "time" : "times");
        }

        kxui::LabelBuilder heading(std::string text)
        {
            return kxui::label(std::move(text)).FontSize(18.f).TextColor(kAccent);
        }

        kxui::LabelBuilder hint(std::string text)
        {
            return kxui::label(std::move(text)).FontSize(14.f).TextColor(kMuted);
        }

        // Steps through a fixed range and starts over after the maximum.
        float cycle(float value, float step, float min, float max)
        {
            return value + step > max ? min : value + step;
        }
    }

    DemoUi::DemoUi(kxui::Context& context) : mContext(context)
    {
        BuildShell();
        ApplyPanelColors();
        ShowPage("Text", &DemoUi::BuildTextPage);
    }

    void DemoUi::BuildShell()
    {
        const std::pair<const char*, PageBuilder> pages[]{
            {"Text", &DemoUi::BuildTextPage},
            {"Buttons", &DemoUi::BuildButtonsPage},
            {"Layout", &DemoUi::BuildLayoutPage},
            {"Dynamic widgets", &DemoUi::BuildDynamicPage},
            {"Animation", &DemoUi::BuildAnimationPage},
            {"Theme", &DemoUi::BuildThemePage},
            {"Stats", &DemoUi::BuildStatsPage}
        };

        auto sidebar{
            kxui::column()
            .Bind(mSidebar)
            .Padding(16.f)
            .Spacing(8.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(kxui::label("kxui demo").FontSize(22.f))
            .Child(details::hint("Tab, Enter and Space work too"))
        };
        for (const auto& [title, builder] : pages)
            sidebar.Child(kxui::button(title).OnClick([this, title, builder] { ShowPage(title, builder); }));

        mContext.SetRoot(kxui::row()
            .Bind(mShell)
            .Padding(12.f)
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(std::move(sidebar))
            .Child(kxui::column()
                .Bind(mPage)
                .Grow()
                .Padding(24.f)
                .Spacing(16.f)
                .AlignItems(kxui::Align::Stretch)
                .Child(kxui::label("").Bind(mPageTitle).FontSize(28.f))
                .Child(kxui::column().Bind(mPageContent).Grow().AlignItems(kxui::Align::Stretch)))
            .Build());
    }

    void DemoUi::ShowPage(std::string title, PageBuilder builder)
    {
        mPageTitle->SetText(std::move(title));
        mPageContent->Clear();
        auto page{(this->*builder)()};
        page->SetGrow(1.f);
        page->FadeIn();
        page->SlideIn({24.f, 0.f});
        mPageContent->AddChild(std::move(page));
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildTextPage()
    {
        kxui::Label* editable{};
        auto         page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Sizes"))
            .Child(kxui::row()
                .Spacing(16.f)
                .AlignItems(kxui::Align::End)
                .Child(kxui::label("12 px").FontSize(12.f))
                .Child(kxui::label("16 px").FontSize(16.f))
                .Child(kxui::label("24 px").FontSize(24.f))
                .Child(kxui::label("40 px").FontSize(40.f)))
            .Child(details::heading("Colors"))
            .Child(kxui::row()
                .Spacing(16.f)
                .Child(kxui::label("Theme color"))
                .Child(kxui::label("Accent").TextColor(details::kAccent))
                .Child(kxui::label("Success").TextColor(details::kSuccess))
                .Child(kxui::label("Danger").TextColor(details::kDanger)))
            .Child(details::heading("UTF-8 and line breaks"))
            .Child(kxui::label("Română: ăâîșț ĂÂÎȘȚ\nΕλληνικά, Кириллица, 12 € ± 5 %"))
            .Child(details::heading("Changing text"))
            .Child(kxui::label("This label can change").Bind(editable))
        };

        page.Child(kxui::row()
            .Spacing(8.f)
            .Child(kxui::button("Short").OnClick([editable] { editable->SetText("Short"); }))
            .Child(kxui::button("Long").OnClick([editable]
            {
                editable->SetText("A longer text, and the layout follows");
            })));
        return page.Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildButtonsPage()
    {
        kxui::Label*  counter{};
        kxui::Button* renamed{};
        kxui::Button* oneShot{};

        auto page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::heading("OnClick"))
            .Child(kxui::label(details::describe_clicks(mClickCount)).Bind(counter))
        };

        const auto setCount{[this, counter](int count)
        {
            mClickCount = count;
            counter->SetText(details::describe_clicks(count));
        }};

        page.Child(kxui::row()
            .Spacing(8.f)
            .Child(kxui::button("Click me").OnClick([this, setCount] { setCount(mClickCount + 1); }))
            .Child(kxui::button("Reset").OnClick([setCount] { setCount(0); })));

        auto rename{kxui::button("Rename me").Bind(renamed)};
        rename.OnClick([renamed] { renamed->SetText("Renamed, and resized to fit"); });

        auto once{kxui::button("Works once").Bind(oneShot)};
        once.OnClick([oneShot]
        {
            oneShot->SetText("Handler removed");
            oneShot->SetOnClick({});
        });

        return page
            .Child(details::heading("Changing a button from its own handler"))
            .Child(kxui::row().Spacing(8.f).Child(std::move(rename)).Child(std::move(once)))
            .Child(details::heading("States"))
            .Child(details::hint("Hover and press a button to see its colors.\n"
                                 "Release outside of it to cancel the click.\n"
                                 "Press Tab or Shift+Tab to move the focus ring, then Enter or Space to click."))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildLayoutPage()
    {
        auto& options{mLayoutOptions};

        auto page{
            kxui::column()
            .Spacing(12.f)
            .AlignItems(kxui::Align::Stretch)
            .Child(details::hint("Click an option to step through its values."))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(BuildLayoutOption([&options] { return options.vertical ? "Column" : "Row"; },
                                         [this, &options]
                                         {
                                             options.vertical = !options.vertical;
                                             BuildLayoutPreview();
                                         }))
                .Child(BuildLayoutOption([&options] { return std::format("Align: {}", details::to_string(options.align)); },
                                         [&options]
                                         {
                                             options.align = static_cast<kxui::Align>((std::to_underlying(options.align) + 1) % 4);
                                         }))
                .Child(BuildLayoutOption([&options] { return std::format("Justify: {}", details::to_string(options.justify)); },
                                         [&options]
                                         {
                                             options.justify = static_cast<kxui::Justify>((std::to_underlying(options.justify) + 1) % 3);
                                         })))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(BuildLayoutOption([&options] { return std::format("Spacing: {}", options.spacing); },
                                         [&options] { options.spacing = details::cycle(options.spacing, 8.f, 0.f, 32.f); }))
                .Child(BuildLayoutOption([&options] { return std::format("Padding: {}", options.padding); },
                                         [&options] { options.padding = details::cycle(options.padding, 12.f, 0.f, 36.f); }))
                .Child(BuildLayoutOption([&options] { return std::format("Middle grows: {}", options.grow ? "yes" : "no"); },
                                         [&options] { options.grow = !options.grow; })))
            .Child(kxui::column().Bind(mLayoutPreview).Grow().AlignItems(kxui::Align::Stretch))
        };

        BuildLayoutPreview();
        return page.Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildLayoutOption(std::function<std::string()> describe,
                                                            std::function<void()> change)
    {
        kxui::Button* option{};
        auto          builder{kxui::button(describe()).Bind(option)};
        builder.OnClick([this, option, describe = std::move(describe), change = std::move(change)]
        {
            change();
            option->SetText(describe());
            ApplyLayoutOptions();
        });
        return builder.Build();
    }

    void DemoUi::BuildLayoutPreview()
    {
        const auto fill{[this](auto layout)
        {
            auto preview{
                layout
                .Grow()
                .LayoutTransition({.duration = 0.3f, .easing = kxui::Easing::EaseInOut})
                .Background({details::kAccent.r, details::kAccent.g, details::kAccent.b, 48}, 8.f)
                .Child(kxui::button("One"))
                .Child(kxui::button("Two").Bind(mPreviewMiddle))
                .Child(kxui::label("Three").FontSize(28.f))
                .Build()
            };
            mPreviewContent = preview.get();
            return preview;
        }};

        mLayoutPreview->Clear();
        if (mLayoutOptions.vertical)
            mLayoutPreview->AddChild(fill(kxui::column()));
        else
            mLayoutPreview->AddChild(fill(kxui::row()));
        ApplyLayoutOptions();
    }

    void DemoUi::ApplyLayoutOptions()
    {
        mPreviewContent->SetPadding(kxui::Edges::all(mLayoutOptions.padding));
        mPreviewContent->SetSpacing(mLayoutOptions.spacing);
        mPreviewContent->SetAlign(mLayoutOptions.align);
        mPreviewContent->SetJustify(mLayoutOptions.justify);
        mPreviewMiddle->SetGrow(mLayoutOptions.grow ? 1.f : 0.f);
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildDynamicPage()
    {
        auto page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::hint("Widgets can be added and removed at any time, even from their own handler."))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Add").OnClick([this] { AddDynamicItem(); }))
                .Child(kxui::button("Remove last").OnClick([this]
                {
                    if (const auto items{mDynamicItems->GetChildren()}; !items.empty())
                        mDynamicItems->RemoveChild(*items.back());
                    RefreshDynamicCount();
                }))
                .Child(kxui::button("Clear").OnClick([this]
                {
                    mDynamicItems->Clear();
                    RefreshDynamicCount();
                })))
            .Child(kxui::label("").Bind(mDynamicCount))
            .Child(kxui::row().Bind(mDynamicItems).Spacing(8.f).LayoutTransition())
            .Child(details::hint("Click a numbered item to make it remove itself."))
        };

        mNextItem = 1;
        for (int i{}; i < 3; ++i)
            AddDynamicItem();
        return page.Build();
    }

    void DemoUi::AddDynamicItem()
    {
        if (mDynamicItems->GetChildren().size() >= details::kMaxDynamicItems)
            return;

        kxui::Button* item{};
        auto          builder{kxui::button(std::format("#{}", mNextItem++)).Bind(item).FadeIn().SlideIn({0.f, 16.f})};
        builder.OnClick([this, item]
        {
            mDynamicItems->RemoveChild(*item);
            RefreshDynamicCount();
        });
        mDynamicItems->AddChild(builder.Build());
        RefreshDynamicCount();
    }

    void DemoUi::RefreshDynamicCount()
    {
        mDynamicCount->SetText(std::format("{} of {} items", mDynamicItems->GetChildren().size(),
                                           details::kMaxDynamicItems));
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildAnimationPage()
    {
        constexpr std::pair<const char*, kxui::Easing> easings[]{
            {"Linear", kxui::Easing::Linear},
            {"EaseIn", kxui::Easing::EaseIn},
            {"EaseOut", kxui::Easing::EaseOut},
            {"EaseInOut", kxui::Easing::EaseInOut}
        };
        std::vector<std::pair<kxui::Label*, kxui::Easing>> runners;
        std::vector<kxui::Label*>                          words;
        kxui::Label*                                       ghost{};

        auto track{kxui::column().Spacing(4.f)};
        for (const auto& [name, easing] : easings)
            track.Child(kxui::label(name).Bind(runners.emplace_back(nullptr, easing).first));

        auto sentence{kxui::row().Spacing(8.f)};
        for (const auto* word : {"Every", "word", "has", "its", "own", "delay"})
            sentence.Child(kxui::label(word).FontSize(20.f).Bind(words.emplace_back()));

        const auto race{[runners](float distance)
        {
            return [runners, distance]
            {
                for (const auto& [label, easing] : runners)
                    label->SetOffset({distance, 0.f}, {.duration = 1.f, .easing = easing});
            };
        }};
        const auto fade{[&ghost](float opacity)
        {
            return [label = ghost, opacity] { label->SetOpacity(opacity, {.duration = 0.5f}); };
        }};
        const auto play{[words]
        {
            for (float delay{}; auto* word : words)
            {
                word->FadeIn({.duration = 0.4f, .delay = delay});
                word->SlideIn({0.f, 20.f}, {.duration = 0.4f, .delay = delay});
                delay += 0.08f;
            }
        }};
        play();

        auto faded{kxui::label("Now you see me").Bind(ghost)};
        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Easing"))
            .Child(std::move(track))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Go right").OnClick(race(400.f)))
                .Child(kxui::button("Go back").OnClick(race(0.f))))
            .Child(details::heading("Opacity"))
            .Child(std::move(faded))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Fade out").OnClick(fade(0.f)))
                .Child(kxui::button("Fade in").OnClick(fade(1.f))))
            .Child(details::heading("Delay"))
            .Child(std::move(sentence))
            .Child(kxui::button("Replay").OnClick(play))
            .Build();
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildThemePage()
    {
        const auto edit{[this](auto change)
        {
            return [this, change]
            {
                auto theme{mContext.GetTheme()};
                change(theme);
                ApplyTheme(theme);
            };
        }};
        const auto usePreset{[this](bool light)
        {
            return [this, light]
            {
                mLightTheme = light;
                ApplyTheme(light ? details::make_light_theme() : kxui::Theme{});
            };
        }};

        return kxui::column()
            .Spacing(12.f)
            .Child(details::heading("Presets"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Dark").OnClick(usePreset(false)))
                .Child(kxui::button("Light").OnClick(usePreset(true))))
            .Child(details::heading("Font size"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Smaller").OnClick(edit([](kxui::Theme& theme)
                {
                    theme.fontSize = std::max(12.f, theme.fontSize - 1.f);
                })))
                .Child(kxui::button("Larger").OnClick(edit([](kxui::Theme& theme)
                {
                    theme.fontSize = std::min(20.f, theme.fontSize + 1.f);
                }))))
            .Child(details::heading("Button shape"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Square").OnClick(edit([](kxui::Theme& theme) { theme.buttonRadius = 0.f; })))
                .Child(kxui::button("Rounded").OnClick(edit([](kxui::Theme& theme) { theme.buttonRadius = 6.f; })))
                .Child(kxui::button("Pill").OnClick(edit([](kxui::Theme& theme) { theme.buttonRadius = 100.f; }))))
            .Child(details::heading("Focus ring"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Thin").OnClick(edit([](kxui::Theme& theme) { theme.focusRingWidth = 1.f; })))
                .Child(kxui::button("Thick").OnClick(edit([](kxui::Theme& theme) { theme.focusRingWidth = 4.f; }))))
            .Child(details::heading("Button animation"))
            .Child(kxui::row()
                .Spacing(8.f)
                .Child(kxui::button("Off").OnClick(edit([](kxui::Theme& theme) { theme.interactionDuration = 0.f; })))
                .Child(kxui::button("Normal").OnClick(edit([](kxui::Theme& theme) { theme.interactionDuration = 0.12f; })))
                .Child(kxui::button("Slow").OnClick(edit([](kxui::Theme& theme) { theme.interactionDuration = 0.6f; }))))
            .Build();
    }

    void DemoUi::ApplyTheme(const kxui::Theme& theme)
    {
        mContext.SetTheme(theme);
        ApplyPanelColors();
    }

    void DemoUi::ApplyPanelColors()
    {
        const auto& panels{mLightTheme ? details::kLightPanels : details::kDarkPanels};
        mShell->SetBackground(panels.shell);
        mSidebar->SetBackground(panels.sidebar, 10.f);
        mPage->SetBackground(panels.page, 10.f);
    }

    std::unique_ptr<kxui::Widget> DemoUi::BuildStatsPage()
    {
        auto page{
            kxui::column()
            .Spacing(12.f)
            .Child(details::hint("Values of the last painted frame. Nothing is repainted while the UI is idle."))
            .Child(kxui::label("").Bind(mStats))
            .Child(kxui::button("Refresh").OnClick([this] { RefreshStats(); }))
        };
        RefreshStats();
        return page.Build();
    }

    void DemoUi::RefreshStats()
    {
        const auto& drawData{mContext.GetDrawData()};
        const auto& font{drawData.fontTexture};
        mStats->SetText(std::format("Painted frames: {}\nVertices: {}\nIndices: {}\nDraw commands: {}\n"
                                    "Font atlas: {} x {}\nDisplay size: {:.0f} x {:.0f}\nScale: {:.2f}",
                                    drawData.version, drawData.vertices.size(), drawData.indices.size(),
                                    drawData.commands.size(), font.width, font.height,
                                    drawData.displaySize.x, drawData.displaySize.y, drawData.scale));
    }
}
