#pragma once

// Column plan: the only place that assigns section y positions and heights.
// The rules are the ones from DESIGN-SYSTEM.md §2/§5:
//   - stack from top with one gap
//   - natural height from content
//   - exactly one flex owner per column (or equal distribution)
//   - shared bottom
//
// JSON never provides frame heights; the plan does.

#include "UiSectionBuilder.h"

#include "../DesignTokens.h"

#include <algorithm>
#include <numeric>
#include <vector>

namespace polyui
{

struct ColumnSection
{
    enum class Kind
    {
        Content,
        Canvas,
        Fixed
    };

    UiSectionBuilder* section = nullptr;
    Kind kind = Kind::Content;
    int contentTop = designtokens::contentTop;
    int contentBottom = designtokens::contentBottom;
    int fixedHeight = 0;
    int minHeight = 0;
    int flex = 0;

    int naturalHeight() const
    {
        switch (kind)
        {
        case Kind::Fixed:
            return fixedHeight;
        case Kind::Canvas:
            return minHeight;
        case Kind::Content:
        default:
            return section != nullptr
                       ? section->naturalHeight(contentTop, contentBottom)
                       : 0;
        }
    }
};

struct ColumnPlan
{
    int x = 0;
    int top = designtokens::headerHeight;
    int bottom = designtokens::columnBottom;
    int gap = designtokens::sectionGap;
    std::vector<ColumnSection> sections;
    int width = designtokens::columnWidth;
};

inline std::vector<int> distributeSlack(int total, const std::vector<int>& weights)
{
    std::vector<int> positive;
    positive.reserve(weights.size());
    for (int weight : weights)
        positive.push_back(std::max(0, weight));

    int weightSum = std::accumulate(positive.begin(), positive.end(), 0);

    if (weightSum == 0)
    {
        positive.assign(weights.size(), 1);
        weightSum = (int) positive.size();
    }

    std::vector<int> shares(weights.size(), 0);
    for (size_t i = 0; i < weights.size(); ++i)
        shares[i] = total * positive[i] / weightSum;

    int remainder = total - std::accumulate(shares.begin(), shares.end(), 0);

    std::vector<int> order(weights.size());
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b)
    {
        return positive[a] > positive[b];
    });

    for (size_t i = 0; i < order.size() && remainder != 0; ++i)
    {
        shares[(size_t) order[i]] += remainder > 0 ? 1 : -1;
        remainder += remainder > 0 ? -1 : 1;
    }

    return shares;
}

inline void layoutColumn(const ColumnPlan& plan)
{
    if (plan.sections.empty())
        return;

    const int count = (int) plan.sections.size();
    const int available =
        plan.bottom - plan.top - plan.gap * (count - 1);

    std::vector<int> naturals;
    std::vector<int> weights;
    naturals.reserve(count);
    weights.reserve(count);

    int naturalSum = 0;

    for (const auto& slot : plan.sections)
    {
        naturals.push_back(slot.naturalHeight());
        weights.push_back(slot.flex);
        naturalSum += naturals.back();
    }

    const auto shares = distributeSlack(available - naturalSum, weights);

    int y = plan.top;

    for (int i = 0; i < count; ++i)
    {
        const auto& slot = plan.sections[(size_t) i];
        const int height = naturals[(size_t) i] + shares[(size_t) i];

        if (slot.section != nullptr)
            slot.section->layout({ plan.x, y, plan.width, height },
                                 slot.contentTop);

        y += height + plan.gap;
    }

    jassert(y - plan.gap == plan.bottom);
}

} // namespace polyui
