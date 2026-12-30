#include "Inspector.h"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

#include "Log.h"
#include "kxui/Builders.h"
#include "kxui/Context.h"

namespace kxui::details
{
    // Widgets are only compared by address, because the tree can still show one that is gone.
    uint64_t get_node_id(const Widget& widget)
    {
        return reinterpret_cast<uintptr_t>(&widget);
    }

    const Widget* find_widget(const Widget& widget, uint64_t id)
    {
        if (get_node_id(widget) == id)
            return &widget;
        for (const auto& child : widget.GetChildren())
            if (const auto* found{find_widget(*child, id)})
                return found;
        return nullptr;
    }

    // The text of a widget can be long and have several lines, but a row has only one.
    std::string shorten(std::string text)
    {
        constexpr size_t kMaxLength{60};

        std::ranges::replace(text, '\n', ' ');
        if (text.size() <= kMaxLength)
            return text;

        size_t end{kMaxLength};
        // Does not cut through a UTF-8 sequence.
        while (end > 0 && (static_cast<uint8_t>(text[end]) & 0xC0) == 0x80)
            --end;
        text.resize(end);
        return text + "...";
    }

    TreeNode make_node(const Widget& widget, const WidgetInteraction& interaction)
    {
        TreeNode node{.id = get_node_id(widget), .text = shorten(describe_widget(&widget)), .expanded = true};
        if (const auto states{describe_states(widget, interaction)}; !states.empty())
            node.text += std::format(" [{}]", states);
        for (const auto& child : widget.GetChildren())
            node.children.push_back(make_node(*child, interaction));
        return node;
    }

    // Ignores which nodes are expanded.
    bool shows_same(const std::vector<TreeNode>& left, const std::vector<TreeNode>& right)
    {
        return std::ranges::equal(left, right, [](const TreeNode& a, const TreeNode& b)
        {
            return a.id == b.id && a.text == b.text && shows_same(a.children, b.children);
        });
    }

    void collect_expanded(const std::vector<TreeNode>& nodes, std::unordered_map<uint64_t, bool>& result)
    {
        for (const auto& node : nodes)
        {
            result.emplace(node.id, node.expanded);
            collect_expanded(node.children, result);
        }
    }

    void restore_expanded(std::vector<TreeNode>& nodes, const std::unordered_map<uint64_t, bool>& expanded)
    {
        for (auto& node : nodes)
        {
            if (const auto known{expanded.find(node.id)}; known != expanded.end())
                node.expanded = known->second;
            restore_expanded(node.children, expanded);
        }
    }

    class Inspector : public DockArea
    {
    public:
        explicit Inspector(Context& context);

        void Refresh();

    private:
        std::vector<TreeNode> MakeNodes() const;
        void                  Inspect(uint64_t id);
        void                  ShowDetails(const Widget* widget);

        Context&  mInspectedContext;
        Button*   mPick{};
        TreeView* mTree{};
        Label*    mName{};
        Grid*     mDetails{};
        Label*    mPosition{};
        Label*    mSize{};
        Label*    mDesiredSize{};
        Label*    mGrow{};
        Label*    mOpacity{};
        Label*    mStates{};
        Label*    mTooltip{};
    };

    Inspector::Inspector(Context& context) : mInspectedContext(context)
    {
        constexpr float kWidth{380.f};
        constexpr float kMargin{16.f};
        constexpr float kMinHeight{240.f};

        // Looks the same in every application, whatever its theme is.
        SetStyle([](Theme& theme)
        {
            theme = {};
            theme.fontSize = 13.f;
            theme.buttonPadding = Edges::symmetric(12.f, 6.f);
        });
        SetWindowsOnly(true);
        SetOnClose([&context](const std::string&) { context.SetInspectorVisible(false); });

        auto details{grid({0.f, 1.f}).Bind(mDetails).Spacing(6.f)};
        for (const auto& [title, value] : {
                 std::pair<std::string_view, Label**>{"Position", &mPosition},
                 {"Size", &mSize},
                 {"Desired size", &mDesiredSize},
                 {"Grow", &mGrow},
                 {"Opacity", &mOpacity},
                 {"State", &mStates},
                 {"Tooltip", &mTooltip}
             })
            details.Child(label(std::string{title}).TextColor(Theme{}.placeholder)).Child(label("").Bind(*value));

        auto content{
            column()
            .Spacing(8.f)
            .AlignItems(Align::Stretch)
            .Child(button("").Bind(mPick).OnClick([&context]
            {
                context.mPicking = !context.mPicking;
                context.mPaintDirty = true;
            }))
            .Child(split_column(
                scroll_view(tree_view({}).Bind(mTree).OnSelect([this](uint64_t id) { Inspect(id); })).Horizontal(),
                scroll_view(column()
                    .Padding(4.f)
                    .Spacing(8.f)
                    .AlignItems(Align::Stretch)
                    .Child(label("").Bind(mName))
                    .Child(std::move(details)))).Ratio(0.7f).Grow())
        };

        const Vec2 display{context.GetDrawData().displaySize};
        AddPanel("Inspector", content.Build(), {
            .floating = Rect{
                std::max(0.f, display.x - kWidth - kMargin), kMargin, kWidth, std::max(kMinHeight, display.y - 2.f * kMargin)
            }
        });
    }

    void Inspector::Refresh()
    {
        const auto* widget{mInspectedContext.mInspected};
        mPick->SetText(mInspectedContext.mPicking ? "Click a widget, or press Escape" : "Pick a widget");

        if (auto nodes{MakeNodes()}; !shows_same(nodes, mTree->GetNodes()))
        {
            std::unordered_map<uint64_t, bool> expanded;
            collect_expanded(mTree->GetNodes(), expanded);
            restore_expanded(nodes, expanded);
            mTree->SetNodes(std::move(nodes));
        }

        const auto selected{widget ? std::optional{get_node_id(*widget)} : std::nullopt};
        if (selected != mTree->GetSelected())
        {
            mTree->SetSelected(selected);
            if (selected)
                mTree->ScrollToNode(*selected);
        }
        ShowDetails(widget);
    }

    std::vector<TreeNode> Inspector::MakeNodes() const
    {
        const auto&             context{mInspectedContext};
        const WidgetInteraction interaction{context.mFocused, context.mHovered, context.mPressed};

        std::vector<TreeNode> nodes;
        if (context.mRoot)
            nodes.push_back(make_node(*context.mRoot, interaction));
        for (const auto& popup : context.mPopups)
        {
            auto& node{nodes.emplace_back(make_node(*popup.widget, interaction))};
            node.text.insert(0, popup.modal ? "Dialog: " : "Popup: ");
        }
        return nodes;
    }

    void Inspector::Inspect(uint64_t id)
    {
        auto&       context{mInspectedContext};
        const auto* found{context.mRoot ? find_widget(*context.mRoot, id) : nullptr};
        for (const auto& popup : context.mPopups)
            if (!found)
                found = find_widget(*popup.widget, id);
        context.mInspected = found;
        context.mPicking = false;
        InvalidatePaint();
    }

    void Inspector::ShowDetails(const Widget* widget)
    {
        mDetails->SetVisible(widget);
        if (!widget)
        {
            mName->SetText("Select a widget above, or pick it in the application.");
            return;
        }

        const auto&             context{mInspectedContext};
        const WidgetInteraction interaction{context.mFocused, context.mHovered, context.mPressed};
        const auto&             bounds{widget->GetBounds()};
        const auto              states{describe_states(*widget, interaction)};
        const Vec2              desired{widget->GetDesiredSize()};
        mName->SetText(describe_widget(widget));
        mPosition->SetText(std::format("{:.1f}, {:.1f}", bounds.x, bounds.y));
        mSize->SetText(std::format("{:.1f} x {:.1f}", bounds.width, bounds.height));
        mDesiredSize->SetText(std::format("{:.1f} x {:.1f}", desired.x, desired.y));
        mGrow->SetText(std::format("{}", widget->GetGrow()));
        mOpacity->SetText(std::format("{:.2f}", widget->GetOpacity()));
        mStates->SetText(states.empty() ? "-" : states);
        mTooltip->SetText(widget->GetTooltip().empty() ? "-" : widget->GetTooltip());
    }

    std::unique_ptr<Widget> make_inspector(Context& context)
    {
        return std::make_unique<Inspector>(context);
    }

    void refresh_inspector(Widget& inspector)
    {
        static_cast<Inspector&>(inspector).Refresh();
    }
}
