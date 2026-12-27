#include "layout.h"

#include <algorithm>
#include <map>
#include <set>

namespace core
{
double state_width(const std::string & name)
{
    return std::max(2 * STATE_RADIUS, 8.5 * code_points(name).size() + 26);
}

void auto_layout(Machine & m)
{
    if (m.states.empty()) return;

    std::map< int, std::set< int > > out, adjacent;
    for (const Edge & e : m.edges)
    {
        if (e.from == e.to) continue;
        out[e.from].insert(e.to);
        adjacent[e.from].insert(e.to);
        adjacent[e.to].insert(e.from);
    }

    // breadth-first layers; parts that cannot be reached follow on the right
    std::vector< std::vector< int > > layers;
    std::set< int > seen;
    std::vector< int > roots;
    if (m.state(m.start)) roots.push_back(m.start);
    for (const State & s : m.states) roots.push_back(s.id);
    for (int root : roots)
    {
        if (!seen.insert(root).second) continue;
        std::vector< int > layer{root};
        while (!layer.empty())
        {
            layers.push_back(layer);
            std::vector< int > next;
            for (int q : layer)
                for (int p : out[q])
                    if (seen.insert(p).second) next.push_back(p);
            layer = next;
        }
    }

    // order every layer by the average height of its neighbours
    std::map< int, double > y;
    auto place = [&](const std::vector< int > & layer)
    {
        for (std::size_t i = 0; i < layer.size(); ++i)
            y[layer[i]] = (double(i) - (double(layer.size()) - 1) / 2) * 120;
    };
    for (const auto & layer : layers) place(layer);
    for (int sweep = 0; sweep < 12; ++sweep)
        for (std::size_t t = 0; t < layers.size(); ++t)
        {
            auto & layer = layers[sweep % 2 ? layers.size() - 1 - t : t];
            std::map< int, double > key;
            for (int q : layer)
            {
                double sum = 0;
                for (int p : adjacent[q]) sum += y[p];
                key[q] = adjacent[q].empty() ? y[q] : sum / double(adjacent[q].size());
            }
            std::stable_sort(layer.begin(), layer.end(),
                             [&](int a, int b) { return key[a] < key[b]; });
            place(layer);
        }

    // Leave room for the edge labels between columns.  The symbols of a DFA or
    // NFA share lines, so there the labels from one column to the next count.
    const bool lists = m.kind == Kind::DFA || m.kind == Kind::NFA;
    std::map< int, int > column;
    for (std::size_t t = 0; t < layers.size(); ++t) for (int q : layers[t]) column[q] = int(t);
    std::vector< std::size_t > longest(layers.size(), 1);
    for (const Edge & e : m.edges)
    {
        if (e.from == e.to) continue;
        std::size_t length = 0;
        if (lists) for (const LabelPart & p : label_parts(e.rules)) length += code_points(p.text).size() + 2;
        else for (const Rule & r : e.rules) length = std::max(length, code_points(rule_text(m.kind, r)).size());
        const int left = std::min(column[e.from], column[e.to]), right = std::max(column[e.from], column[e.to]);
        for (int t = 0; t < int(layers.size()); ++t)
            if (!lists || (t == left && right == left + 1)) longest[t] = std::max(longest[t], length - (lists ? 2 : 0));
    }

    double x = 0;
    for (std::size_t t = 0; t < layers.size(); ++t)
    {
        const auto & layer = layers[t];
        double w = 0;
        for (int q : layer) w = std::max(w, state_width(m.state(q)->name));
        for (int q : layer)
        {
            m.state(q)->x = x + w / 2;
            m.state(q)->y = y[q];
        }
        x += w + std::min(80 + 7.0 * double(longest[t]), 200.0);
    }
}
}
